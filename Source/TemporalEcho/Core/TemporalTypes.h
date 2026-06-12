#pragma once

#include "CoreMinimal.h"
#include "TemporalTypes.generated.h"

// ============================================================
// TEMPORAL ECHO PUZZLE SYSTEM — Core Types
// Drop into your UE5 Third Person Template project.
// ============================================================

/**
 * Enum describing how a prop/object behaves across time loops.
 */
UENUM(BlueprintType)
enum class ETemporalObjectType : uint8
{
    /** 
     * Resets to its initial position/state every loop. 
     * Used for boxes, moveable props, anything the player physically moves.
     */
    Normal      UMETA(DisplayName = "Normal"),

    /** 
     * Never resets. Persists across all loops and rewinds. 
     * Used for doors, story objects, switches that should "latch" permanently.
     */
    Anchored    UMETA(DisplayName = "Anchored"),

    /** 
     * Saves/restores state per-loop index. Advanced paradox puzzles. 
     * Item "remembers" where it was in each loop.
     * 
     * Example: you push a box to position A in loop 1, rewind, push 
     * it to position B in loop 2 — now Echo 1 interacts with it at 
     * position A while Echo 2 interacts with it at position B simultaneously. 
     * This requires the box to store both states. It's the hardest to 
     * implement correctly and best saved for after the basics work.
     */
    TimelineOwned UMETA(DisplayName = "Timeline Owned"),
};

/**
 * One recorded frame of player state.
 * Captured every Tick during the active loop.
 *
 * KEY DESIGN: We record Velocity directly from CharacterMovementComponent.
 * On playback we set this velocity directly on the echo's movement component
 * — no controller required. The movement component sees real velocity so:
 *   - animations blend correctly (idle/walk/run/jump)
 *   - physics contact forces work on boxes
 *   - Position is stored for TeleportPhysics each frame (perfect path fidelity)
 */
USTRUCT(BlueprintType)
struct FTemporalFrame
{
    GENERATED_BODY()

    /** Seconds since loop start. */
    UPROPERTY()
    float Timestamp = 0.f;

    /** World-space position at this frame.
     * Used by EchoPlaybackComponent to TeleportPhysics the echo to the
     * exact recorded location every frame — guarantees perfect path fidelity.
     * NOT used as the primary movement driver (that is Velocity). */
    UPROPERTY()
    FVector Position = FVector::ZeroVector;

    /** World-space rotation at this frame. */
    UPROPERTY()
    FRotator Rotation = FRotator::ZeroRotator;

    /**
     * World-space velocity from CharacterMovementComponent.
     * PRIMARY driver of echo movement during playback.
     * Set directly via GetCharacterMovement()->Velocity = Frame.Velocity
     */
    UPROPERTY()
    FVector Velocity = FVector::ZeroVector;

    // Axis values kept for reference / future use.
    // Not actively used in the current position+velocity playback approach.
    UPROPERTY()
    float MoveForward = 0.f;

    UPROPERTY()
    float MoveRight = 0.f;

    // Digital Inputs
    
    /**
     * True for the ENTIRE duration the character is airborne (IsFalling()).
     * Used by bRecordedIsInAir on EchoCharacter — drives jump/fall animation
     * for the correct full duration, not just the button-press frame.
     */
    UPROPERTY()
    bool bJump = false;
    
    /**
     * True only on the SINGLE frame the jump button was pressed.
     * Used by EchoPlaybackComponent to call Jump() at the right moment,
     * giving the echo the upward impulse to start the jump arc.
     */
    UPROPERTY()
    bool bJumpPressed = false;
    
    /**
     * True for the ENTIRE duration the player is holding an object (bIsGrabbing).
     * Used by the echo to keep its grab active and update PhysicsHandle target.
     */
    UPROPERTY()
    bool bGrab = false;
    
    /**
     * True only on the SINGLE frame the grab button was pressed.
     * Used by the echo to call PerformEchoGrab() at the right moment.
     */
    UPROPERTY()
    bool bGrabPressed = false;

    UPROPERTY()
    bool bInteract = false;

    UPROPERTY()
    bool bThrow = false;

    // Grab / Throw Data
    /** If grabbing, what object class/actor was grabbed (used for echo interaction sync). */
    UPROPERTY()
    TWeakObjectPtr<AActor> GrabbedActor = nullptr;

    /** If throwing, the impulse direction+magnitude applied. */
    UPROPERTY()
    FVector ThrowImpulse = FVector::ZeroVector;
};

/**
 * A complete recording of one player loop.
 * The TimelineManager stores one of these per rewind.
 */
USTRUCT(BlueprintType)
struct FRecordedLoop
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FTemporalFrame> Frames;

    UPROPERTY()
    float LoopDuration = 0.f;

    /** Which loop index this recording corresponds to (0 = first loop). */
    UPROPERTY()
    int32 LoopIndex = 0;
};

/**
 * Saved state snapshot for Normal objects, taken at level start.
 * Used to reset them at the beginning of each loop.
 */
USTRUCT()
struct FObjectInitialState
{
    GENERATED_BODY()

    UPROPERTY()
    FVector Location = FVector::ZeroVector;

    UPROPERTY()
    FRotator Rotation = FRotator::ZeroRotator;

    UPROPERTY()
    FVector LinearVelocity = FVector::ZeroVector;

    UPROPERTY()
    FVector AngularVelocity = FVector::ZeroVector;
};
