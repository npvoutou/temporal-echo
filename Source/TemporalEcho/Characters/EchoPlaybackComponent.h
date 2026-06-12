#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/TemporalTypes.h"
#include "EchoPlaybackComponent.generated.h"

// ============================================================
// UEchoPlaybackComponent
//
// Attach to AEchoCharacter.
// Replays a recorded FRecordedLoop frame by frame.
//
// Each Tick it advances through the recorded FTemporalFrames
// and feeds inputs into CharacterMovementComponent — exactly
// like a real player, so animations, physics, and collisions
// all behave correctly.
//
// DESIGN — Position + Velocity hybrid:
//
//   Every frame we do two things:
//
//   1. TeleportPhysics to the exact recorded position.
//      This guarantees the echo follows the identical path —
//      same corner, same ramp, same timing. No drift possible.
//
//   2. Set MoveComp->Velocity to the recorded velocity.
//      This tells the animation system how fast the character
//      is moving so walk/run/idle blend correctly.
//      It also gives the character real momentum for physics
//      contact (box pushing) even though position is driven.
//
//   ETeleportType::TeleportPhysics is the key — unlike
//   ResetPhysics it does NOT kill the velocity state, so
//   the movement component and animation system still see
//   a character that is "moving" at the correct speed.
// ============================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlaybackFinished);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnInteractFrame, bool, bGrab, bool, bGrabPressed, bool, bInteract);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnThrowFrame, FVector, Impulse);

UCLASS(ClassGroup=(TemporalEcho), meta=(BlueprintSpawnableComponent),
       DisplayName="Echo Playback")
class TEMPORALECHO_API UEchoPlaybackComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UEchoPlaybackComponent();

    // -------------------------------------------------------
    // Initialization
    // -------------------------------------------------------

    /**
     * Load a recorded loop and start playing it back immediately.
     * Call this right after spawning the Echo.
     */
    void InitializePlayback(const FRecordedLoop& Loop);

    // -------------------------------------------------------
    // Query
    // -------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Temporal|Playback")
    bool IsPlaying() const { return bIsPlaying; }

    UFUNCTION(BlueprintPure, Category = "Temporal|Playback")
    float GetPlaybackProgress() const;

    UFUNCTION(BlueprintPure, Category = "Temporal|Playback")
    float GetPlaybackTime() const { return PlaybackTime; }

    /** Which loop index this echo is replaying. */
    UFUNCTION(BlueprintPure, Category = "Temporal|Playback")
    int32 GetLoopIndex() const { return LoopData.LoopIndex; }

    // -------------------------------------------------------
    // Events (bind in AEchoCharacter to handle interactions)
    // -------------------------------------------------------

    /** Fired when the loop finishes playing. */
    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnPlaybackFinished OnPlaybackFinished;

    /** Fired each frame an interact or grab input is active. */
    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnInteractFrame OnInteractFrame;

    /** Fired on the frame a throw was recorded. */
    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnThrowFrame OnThrowFrame;

protected:
    virtual void TickComponent(
        float DeltaTime,
        ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

private:
    FRecordedLoop LoopData;
    float PlaybackTime = 0.f;
    int32 FrameIndex = 0;
    bool bIsPlaying = false;

    // Previous frame state for edge detection
    bool bPrevJump = false;
    bool bPrevGrab = false;

    void ApplyFrame(const FTemporalFrame& Frame);
};
