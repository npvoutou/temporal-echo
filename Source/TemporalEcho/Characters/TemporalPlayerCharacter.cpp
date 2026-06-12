#include "Characters/TemporalPlayerCharacter.h"
#include "Core/InputRecorderComponent.h"
#include "Core/TimelineManagerSubsystem.h"
#include "Core/TemporalObjectInterface.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Components/CapsuleComponent.h"

// ============================================================
// Construction
// ============================================================

ATemporalPlayerCharacter::ATemporalPlayerCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    
    // Set size for collision capsule
    GetCapsuleComponent()->InitCapsuleSize(35.f, 90.0f);
    
    // Create a camera boom (pulls in towards the player if there is a collision)
    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength = 400.f;
    CameraBoom->bUsePawnControlRotation = true;
    CameraBoom->ProbeChannel = ECollisionChannel::ECC_Visibility;
    
    // Create a follow camera
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;

    InputRecorder = CreateDefaultSubobject<UInputRecorderComponent>(TEXT("InputRecorder"));
    GrabHandle = CreateDefaultSubobject<UPhysicsHandleComponent>(TEXT("GrabHandle"));
    
    // Don't rotate when the controller rotates. Let that just affect the camera.
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;
    
    // Configure character movement. 
    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    MoveComp->bOrientRotationToMovement = true;
    MoveComp->RotationRate = FRotator(0.f, 500.f, 0.f);
    
    // Remember to use these same settings for EchoCharacter
    MoveComp->JumpZVelocity = 700.f;
    MoveComp->AirControl = 0.35f;
    MoveComp->MaxWalkSpeed = 500.f;
    MoveComp->MinAnalogWalkSpeed = 20.f;
    MoveComp->BrakingDecelerationWalking = 2000.f;
    MoveComp->BrakingDecelerationFalling = 1500.0f;
    MoveComp->GravityScale = 1.f;
}

// ============================================================
// BeginPlay
// ============================================================

void ATemporalPlayerCharacter::BeginPlay()
{
    Super::BeginPlay();

    // Add Enhanced Input mapping context
    if (APlayerController* PC = Cast<APlayerController>(Controller))
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
        {
            Subsystem->AddMappingContext(DefaultMappingContext, 0);
        }
    }
    
    // Cache the subsystem
    TimelineManager = GetGameInstance()->GetSubsystem<UTimelineManagerSubsystem>();
    check(TimelineManager != nullptr);
    
    // NOTE: Level start is registered by ATemporalLevelStart actor in BeginPlay.
    // Do NOT register the player spawn position here — the player may spawn
    // at a different location from the intended puzzle loop start.
    // Place a BP_TemporalLevelStart actor in the level instead.
    // As a fallback only (no TemporalLevelStart in level), uncomment:
    // TimelineManager->RegisterLevelStart(GetActorTransform()); // Register the player's spawn as the level start
    
    // Start recording immediately
    InputRecorder->StartRecording();
    
    UE_LOG(LogTemp, Log, TEXT("[TemporalPlayer] BeginPlay — recording started."));
}

// ============================================================
// Tick
// ============================================================

void ATemporalPlayerCharacter::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    
    // Record velocity from the movement component — this is what drives
    // echo animation and physics contact on playback, not axis inputs.
    // 
    // IMPORTANT: record AFTER Super::Tick() so we capture the velocity
    // that CharacterMovementComponent just finished computing for this
    // frame — not last frame's velocity. Super::Tick() runs the movement
    // component update, so by the time we reach this line the velocity
    // is current. This prevents the subtle speed inconsistency where the
    // echo speeds up and slows down slightly on constant-speed movement.
    InputRecorder->RecordFrame(
        GetActorLocation(),
        GetActorRotation(),
        GetCharacterMovement()->Velocity,
        CurrentMoveForward,
        CurrentMoveRight,
        // bJump = IsFalling(): true for the FULL airborne duration.
        // The Echo reads this as bRecordedIsInAir for its jump animation.
        GetCharacterMovement()->IsFalling(),
        // bJumpPressed = button press edge: true for ONE frame only.
        // The Echo uses this to call Jump() and get the upward impulse.
        bJumpThisFrame,
        // bGrab = bIsGrabbing: true the FULL hold duration.
        // Echo uses this to keep its grab active each frame.
        bIsGrabbing,
        // bGrabPressed = button press edge: true ONE frame only.
        // Echo uses this to call PerformEchoGrab() at the right moment.
        bGrabThisFrame,
        bInteractThisFrame,
        false, // throw is recorded as a one-shot, not every frame
        GrabbedActor,
        FVector::ZeroVector // only non-zero on throw frame
    );
    
    // Reset per-frame flags
    bJumpThisFrame = false;
    bGrabThisFrame = false;
    bInteractThisFrame = false;
    
    // Keep the grabbed object near the player
    if (bIsGrabbing) UpdateGrabHold();
}

// ============================================================
// Input Binding
// ============================================================

void ATemporalPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    // Set up action bindings
    if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
    {
        EIC->BindAction(MoveAction,        ETriggerEvent::Triggered, this, &ATemporalPlayerCharacter::HandleMove);
        EIC->BindAction(LookAction,        ETriggerEvent::Triggered, this, &ATemporalPlayerCharacter::HandleLook);
        EIC->BindAction(JumpAction,        ETriggerEvent::Started,   this, &ATemporalPlayerCharacter::HandleJump);
        EIC->BindAction(JumpAction,        ETriggerEvent::Completed, this, &ATemporalPlayerCharacter::HandleJumpStop);
        EIC->BindAction(RewindAction,      ETriggerEvent::Started,   this, &ATemporalPlayerCharacter::HandleRewind);
        EIC->BindAction(ResetLevelAction,  ETriggerEvent::Started,   this, &ATemporalPlayerCharacter::HandleResetLevel);
        EIC->BindAction(GrabAction,        ETriggerEvent::Started,   this, &ATemporalPlayerCharacter::HandleGrab);
        EIC->BindAction(GrabAction,        ETriggerEvent::Completed, this, &ATemporalPlayerCharacter::HandleGrabStop);
        EIC->BindAction(InteractAction,    ETriggerEvent::Started,   this, &ATemporalPlayerCharacter::HandleInteract);
    }
}

// ============================================================
// Enhanced Input Handlers
// ============================================================

void ATemporalPlayerCharacter::HandleMove(const FInputActionValue& Value)
{
    // input is a Vector2D
    FVector2D MovementVector = Value.Get<FVector2D>();
    CurrentMoveForward = MovementVector.Y;
    CurrentMoveRight   = MovementVector.X;

    if (GetController() != nullptr)
    {
        const FRotator YawRot(0.f, GetController()->GetControlRotation().Yaw, 0.f);
        AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::X), MovementVector.Y);
        AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y), MovementVector.X);
    }
}

void ATemporalPlayerCharacter::HandleLook(const FInputActionValue& Value)
{
    // input is a Vector2D
    FVector2D LookVector = Value.Get<FVector2D>();
    
    if (GetController() != nullptr)
    {
        // add yaw and pitch input to controller
        AddControllerYawInput(LookVector.X);
        AddControllerPitchInput(LookVector.Y);
    }
}

void ATemporalPlayerCharacter::HandleJump(const FInputActionValue& Value)
{
    bJumpThisFrame = true;
    Jump();
}

void ATemporalPlayerCharacter::HandleJumpStop(const FInputActionValue& Value)
{
    StopJumping();
}

void ATemporalPlayerCharacter::HandleRewind(const FInputActionValue& Value)
{
    ExecuteRewind();
}

void ATemporalPlayerCharacter::HandleResetLevel(const FInputActionValue& Value)
{
    UE_LOG(LogTemp, Log, TEXT("[TemporalPlayer] Full level reset."));
    
    if (bIsGrabbing) ReleaseGrab();
    
    InputRecorder->StopAndGetLoop(); // Discard the current recording
    TimelineManager->ResetLevel(this);
    InputRecorder->StartRecording();
}

void ATemporalPlayerCharacter::HandleGrab(const FInputActionValue& Value)
{
    bGrabThisFrame = true;
    
    if (bIsGrabbing)
    {
        ThrowGrabbedObject(); // Second press while grabbing = throw
    }
    else
    {
        AttemptGrab();
    }
}

void ATemporalPlayerCharacter::HandleGrabStop(const FInputActionValue& Value)
{
    // Key released — clear the single-frame grab press flag.
    // bIsGrabbing (the sustained hold) is only cleared by ReleaseGrab()
    // or ThrowGrabbedObject(), not by releasing the key.
    bGrabThisFrame = false;
}

void ATemporalPlayerCharacter::HandleInteract(const FInputActionValue& Value)
{
    bInteractThisFrame = true;
    PerformInteract();
}

// ============================================================
// Rewind Logic
// ============================================================

void ATemporalPlayerCharacter::ExecuteRewind()
{
    if (!CanRewindNow())
    {
        UE_LOG(LogTemp, Log, TEXT("[TemporalPlayer] Rewind blocked — echo limit reached."));
        // TODO: Play "blocked" sound / screen flash here
        return;
    }
    
    UE_LOG(LogTemp, Log, TEXT("[TemporalPlayer] Rewinding..."));
    
    // Release anything currently grabbed
    if (bIsGrabbing) ReleaseGrab();
    
    // Stop recording — get the completed loop
    FRecordedLoop CompletedLoop = InputRecorder->StopAndGetLoop();

    // Hand the loop to the timeline manager → spawns echo, resets world
    TimelineManager->CommitLoopAndRewind(CompletedLoop, this);
    
    // Start fresh recording for the new loop
    InputRecorder->StartRecording();

    UE_LOG(LogTemp, Log, TEXT("[TemporalPlayer] Rewound. Active echoes: %d"),
        TimelineManager->GetActiveEchoCount());
}

// ============================================================
// Grab / Throw
// ============================================================

void ATemporalPlayerCharacter::AttemptGrab()
{
    FVector Start = GetActorLocation() + FVector(0.f, 0.f, 30.f);
    FVector End = Start + GetActorForwardVector() * GrabRange;

    TArray<FHitResult> Hits;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);

    GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity,
        ECC_PhysicsBody, FCollisionShape::MakeSphere(50.f), Params);

    for (const FHitResult& Hit : Hits)
    {
        UPrimitiveComponent* HitComp = Hit.GetComponent();
        if (!HitComp || !HitComp->IsSimulatingPhysics()) continue;

        GrabHandle->GrabComponentAtLocationWithRotation(
            HitComp, NAME_None, Hit.ImpactPoint, HitComp->GetComponentRotation());

        GrabbedActor = Hit.GetActor();
        bIsGrabbing = true;
        
        UE_LOG(LogTemp, Log, TEXT("[TemporalPlayer] Grabbed: %s"), *GrabbedActor->GetName());
        break;
    }
}

void ATemporalPlayerCharacter::UpdateGrabHold()
{
    // Keep the object floating in front of the player
    FVector HoldPos = GetActorLocation()
        + GetActorForwardVector() * GrabHoldDistance
        + FVector(0, 0, GrabHoldHeight);
    
    GrabHandle->SetTargetLocationAndRotation(HoldPos, GetActorRotation());
}

void ATemporalPlayerCharacter::ReleaseGrab()
{
    GrabHandle->ReleaseComponent();
    GrabbedActor = nullptr;
    bIsGrabbing = false;
    UE_LOG(LogTemp, Verbose, TEXT("[TemporalPlayer] Grab released."));
}

void ATemporalPlayerCharacter::ThrowGrabbedObject()
{
    if (!GrabbedActor) return;

    UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(GrabbedActor->GetRootComponent());
    if (Root)
    {
        GrabHandle->ReleaseComponent();
        
        // Throw in the direction the camera is facing
        const FVector ThrowDir = FollowCamera->GetForwardVector();
        const FVector Impulse = ThrowDir * ThrowStrength;
        //Root->AddImpulse(Impulse, NAME_None, true); // TODO: add a bool for throwing or just releasing..
        
        // Stamp the throw impulse onto the last recorded frame so the
        // echo replays the exact same throw direction and strength.
        InputRecorder->StampThrowOnLastFrame(Impulse);
        
        // Clear bGrabThisFrame so Tick does NOT record bGrabPressed=true
        // on this frame. Without this, the echo would re-grab the box on the very
        // next frame after throwing, immediately cancelling the throw effect.
        bGrabThisFrame = false;
    }

    GrabbedActor = nullptr;
    bIsGrabbing = false;
}

void ATemporalPlayerCharacter::PerformInteract()
{
    // Sphere cast for interactive objects in front of the player
    FVector Start = GetActorLocation();
    FVector End = Start + GetActorForwardVector() * 150.f;

    FHitResult Hit;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    
    if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity,
        ECC_WorldDynamic, FCollisionShape::MakeSphere(60.f), Params))
    {
        AActor* HitActor = Hit.GetActor();
        if (!HitActor) return;

        // ITemporalObjectInterface actors' activation/deactivation by the player.
        // LoopIndex = -1 identifies the caller as the player (not an echo)
        // The same interface is used by echoes (with their loop index).
        if (HitActor->GetClass()->ImplementsInterface(UTemporalObjectInterface::StaticClass()))
        {
            // Toggle: check whether the object is currently active.
            // If active    → call OnDeactivated (player turns it off)
            // If inactive  → call OnActivated (player turns it on)
            //
            // This works for TemporalButton, TemporalSwitch, any future lever,
            // or any other ITemporalObjectInterface actor that supports toggling.
            if (ITemporalObjectInterface::Execute_IsActive(HitActor))
            {
                ITemporalObjectInterface::Execute_OnDeactivated(HitActor, this, -1);
                UE_LOG(LogTemp, Log, TEXT("[TemporalPlayer] Interact with: %s - Deactivated it"), *HitActor->GetName());
            }
            else
            {
                ITemporalObjectInterface::Execute_OnActivated(HitActor, this, -1);
                UE_LOG(LogTemp, Log, TEXT("[TemporalPlayer] Interact with: %s - Activated it"), *HitActor->GetName());
            }
        }
    }    
}

// ============================================================
// Query
// ============================================================

float ATemporalPlayerCharacter::GetCurrentLoopTime() const
{
    return InputRecorder ? InputRecorder->GetElapsedLoopTime() : 0.f;
}

int32 ATemporalPlayerCharacter::GetActiveEchoCount() const
{
    return TimelineManager ? TimelineManager->GetActiveEchoCount() : 0;
}

bool ATemporalPlayerCharacter::CanRewindNow() const
{
    return TimelineManager ? TimelineManager->CanRewind() : false;
}
