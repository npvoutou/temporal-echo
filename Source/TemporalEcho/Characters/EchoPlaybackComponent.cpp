#include "Characters/EchoPlaybackComponent.h"

#include "EchoCharacter.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UEchoPlaybackComponent::UEchoPlaybackComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void UEchoPlaybackComponent::InitializePlayback(const FRecordedLoop& Loop)
{
    LoopData = Loop;
    PlaybackTime = 0.f;
    FrameIndex = 0;
    bIsPlaying = (Loop.Frames.Num() > 0);
    bPrevJump = false;
    bPrevGrab = false;
    
    if (!bIsPlaying) return;

    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (!OwnerChar) return;

    // Snap to the exact start position using TeleportPhysics.
    // TeleportPhysics moves the actor without resetting the velocity state,
    // so the movement component and animation system stay coherent.
    OwnerChar->SetActorLocationAndRotation(
        Loop.Frames[0].Position,
        Loop.Frames[0].Rotation,
        false, nullptr,
        ETeleportType::TeleportPhysics);
    
    // Zero out any inherited velocity from spawn
    OwnerChar->GetCharacterMovement()->StopMovementImmediately();
}

float UEchoPlaybackComponent::GetPlaybackProgress() const
{
    if (LoopData.LoopDuration <= 0.f) return 0.f;
    return FMath::Clamp(PlaybackTime / LoopData.LoopDuration, 0.f, 1.f);
}

// ============================================================
// Tick
// ============================================================

void UEchoPlaybackComponent::TickComponent(
    float DeltaTime,
    ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!bIsPlaying) return;

    PlaybackTime += DeltaTime;

    // Process all frames whose timestamp has been reached this tick.
    // Handles variable frame rates — if a frame is skipped due to a
    // hitch, we still process it before moving on.
    while (FrameIndex < LoopData.Frames.Num() &&
           LoopData.Frames[FrameIndex].Timestamp <= PlaybackTime)
    {
        ApplyFrame(LoopData.Frames[FrameIndex]);
        FrameIndex++;
    }

    // End of recording
    if (FrameIndex >= LoopData.Frames.Num())
    {
        bIsPlaying = false;
        OnPlaybackFinished.Broadcast();
        
        UE_LOG(LogTemp, Log, TEXT("[EchoPlayback] Loop %d finished. Final drift: %.1fcm"),
            LoopData.LoopIndex,
            LoopData.Frames.Num() > 0
                ? FVector::Dist(GetOwner()->GetActorLocation(),
                                LoopData.Frames.Last().Position)
                : 0.f);
    }
}

// ============================================================
// ApplyFrame — position + velocity hybrid
//
// Every frame:
//   1. TeleportPhysics to exact recorded position → perfect path fidelity
//   2. Set Velocity on CharacterMovementComponent → correct animations + physics contact
// ============================================================

void UEchoPlaybackComponent::ApplyFrame(const FTemporalFrame& Frame)
{
    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (!OwnerChar) return;

    UCharacterMovementComponent* MoveComp = OwnerChar->GetCharacterMovement();
    if (!MoveComp) return;
    
    // ----------------------------------------------------------
    // 1. POSITION + ROTATION — teleport to exact recorded values.
    //
    //    ETeleportType::TeleportPhysics is critical here:
    //    - Moves the actor to the exact recorded position (perfect path)
    //    - Does NOT reset velocity or physics state (animations work)
    //    - Does NOT trigger overlap events incorrectly
    //
    //    This is why the echo follows the identical path — same corner,
    //    same ramp, same timing — regardless of physics variance.
    // ----------------------------------------------------------
    OwnerChar->SetActorLocationAndRotation(
        Frame.Position,
        Frame.Rotation,
        false, nullptr,
        ETeleportType::TeleportPhysics);
    
    // ----------------------------------------------------------
    // 2. VELOCITY — set directly on the CharacterMovementComponent.
    //
    //    Even though position is teleported, we still set velocity so:
    //    - The animation system reads RecordedVelocity from EchoCharacter
    //      and drives walk/run/idle blend correctly (see modified ABP_Manny)
    //    - The character has real momentum for box pushing contact forces
    //    - IsFalling() returns the correct value for jump animation
    //
    //    This is crucial. We recorded the real CMC velocity from
    //    the player every frame. Setting it directly here:
    //      - Requires NO controller
    //      - Drives the animation blend tree correctly (walk/run/idle)
    //      - Gives the character real physical momentum for
    //        box pushing and collision response
    //      - Works identically to how the player moved
    // ----------------------------------------------------------
    MoveComp->Velocity = Frame.Velocity;
    
    // ----------------------------------------------------------
    // 2b. RECORDED ANIMATION VARIABLES — set directly on EchoCharacter.
    //
    //    The movement component modifies Velocity during PerformMovement
    //    (clamping, braking, friction) before the ABP reads it. This
    //    causes the ABP to see a lower speed than the player had, making
    //    the echo appear to be walking when the player was running.
    //
    //    We store the RAW recorded values directly on the echo so the
    //    ABP can read them unmodified. In your modified ABP_Manny, use
    //    Cast<AEchoCharacter>(TryGetPawnOwner()) and if valid, read
    //    RecordedVelocity instead of GetVelocity() of movement component.
    // ----------------------------------------------------------
    if (AEchoCharacter* Echo = Cast<AEchoCharacter>(OwnerChar))
    {
        Echo->RecordedVelocity = Frame.Velocity;
        // bJump = IsFalling() recorded from player — true the whole
        // time the player was airborne, so the fall animation plays
        // for the correct full duration on the echo.
        Echo->bRecordedIsInAir = Frame.bJump;
    }

    // ----------------------------------------------------------
    // 3. JUMP — trigger the upward impulse using bJumpPressed.
    //
    //    bJumpPressed is true only on the single frame the button
    //    was pressed — we use this to call Jump() at the right moment.
    //
    //    We do NOT use bJump (IsFalling) for edge detection here —
    //    bJump is true the whole airborne duration and would wrongly
    //    re-trigger Jump() every frame.
    //
    //    Position teleport already handles the arc, so Jump() is
    //    mainly needed to trigger the animation state transition.
    //    StopJumping() is called on the falling edge of bJumpPressed
    //    to correctly handle variable-height jumps (tap vs hold).
    // ----------------------------------------------------------
    if (Frame.bJumpPressed && !bPrevJump)
    {
        OwnerChar->Jump();
    }
    else if (!Frame.bJumpPressed && bPrevJump)
    {
        OwnerChar->StopJumping();
    }
    
    // ----------------------------------------------------------
    // 4. GRAB / INTERACT — broadcast to EchoCharacter
    //
    //    We broadcast on bGrab (sustained hold) OR bGrabPressed (edge).
    //    EchoCharacter::OnInteractFrame uses bGrabPressed to trigger
    //    PerformEchoGrab(), and bGrab (sustained) to keep the grab
    //    active and update the PhysicsHandle target position each frame.
    // ----------------------------------------------------------
    if (Frame.bGrab || Frame.bGrabPressed || Frame.bInteract)
    {
        OnInteractFrame.Broadcast(Frame.bGrab, Frame.bGrabPressed, Frame.bInteract);
    }

    // ----------------------------------------------------------
    // 5. THROW — broadcast on the exact frame it was recorded
    // ----------------------------------------------------------
    if (Frame.bThrow && Frame.ThrowImpulse.SizeSquared() > 0.f)
    {
        OnThrowFrame.Broadcast(Frame.ThrowImpulse);
    }

    // Store for next frame edge detection
    bPrevJump = Frame.bJumpPressed;  // track button press edge, not airborne state
    bPrevGrab = Frame.bGrabPressed;  // track press edge, not hold state
}
