#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/TemporalTypes.h"
#include "InputRecorderComponent.generated.h"

// ============================================================
// UInputRecorderComponent
//
// Attach to your PlayerCharacter (ATemporalPlayerCharacter).
// Each Tick it writes one FTemporalFrame to the current loop.
// When the player rewinds, call StopAndGetLoop() to retrieve
// the completed recording, then StartRecording() for the next.
// ============================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLoopRecorded, const FRecordedLoop&, CompletedLoop);

UCLASS(ClassGroup=(TemporalEcho), meta=(BlueprintSpawnableComponent),
       DisplayName="Temporal Input Recorder")
class TEMPORALECHO_API UInputRecorderComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UInputRecorderComponent();
    
    /** Begin recording a new loop. Clears any previous data. */
    void StartRecording();

    /** Stop recording. Returns the completed loop so TimelineManager can store it. */
    FRecordedLoop StopAndGetLoop();

    /**
     * Called every Tick from the player character.
     * Pass GetCharacterMovement()->Velocity directly — this is the
     * key value that drives echo animation and physics on playback.
     */
    void RecordFrame(
        const FVector& WorldPos,
        const FRotator& WorldRot,
        const FVector& WorldVelocity,
        float MoveForward,
        float MoveRight,
        bool bJump,          // IsFalling() — true entire airborne duration
        bool bJumpPressed,   // true only on the single button-press frame
        bool bGrab,          // bIsGrabbing — true entire hold duration
        bool bGrabPressed,   // true only on the single button-press frame
        bool bInteract,
        bool bThrow,
        AActor* GrabbedActor = nullptr,
        const FVector& ThrowImpulse = FVector::ZeroVector
    );

    UFUNCTION(BlueprintPure, Category = "Temporal|Recording")
    bool IsRecording() const { return bIsRecording; }

    /** How many frames have been recorded in the current loop. */
    UFUNCTION(BlueprintPure, Category = "Temporal|Recording")
    int32 GetFrameCount() const { return CurrentLoop.Frames.Num(); }

    /** Elapsed time since recording started (loop duration so far). */
    UFUNCTION(BlueprintPure, Category = "Temporal|Recording")
    float GetElapsedLoopTime() const;
    
    /**
     * Stamps throw data onto the most recently recorded frame.
     * Call this immediately after applying a throw impulse so the
     * echo can replay the exact same impulse direction and strength.
     * Does nothing if no frames have been recorded yet.
     */
    void StampThrowOnLastFrame(const FVector& ThrowImpulse);

    // -------------------------------------------------------
    // Settings
    // -------------------------------------------------------

    /**
     * Maximum length of a single loop in seconds.
     * Recording auto-stops and triggers OnLoopRecorded when hit.
     * Set to 0 to disable the limit.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Settings",
              meta=(ClampMin=0.f, UIMin=5.f, UIMax=120.f))
    float MaxLoopDuration = 30.f;

    // -------------------------------------------------------
    // Delegates
    // -------------------------------------------------------

    /** Fired when MaxLoopDuration is reached. Player should rewind. */
    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnLoopRecorded OnMaxDurationReached;

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    FRecordedLoop CurrentLoop;
    bool bIsRecording = false;
    float RecordStartTime = 0.f;
    int32 CurrentLoopIndex = 0;
};
