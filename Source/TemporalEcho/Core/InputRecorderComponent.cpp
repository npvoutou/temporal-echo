#include "Core/InputRecorderComponent.h"

UInputRecorderComponent::UInputRecorderComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void UInputRecorderComponent::StartRecording()
{
    CurrentLoop.Frames.Empty();
    CurrentLoop.LoopDuration = 0.f;
    CurrentLoop.LoopIndex = CurrentLoopIndex;
    RecordStartTime = GetWorld()->GetTimeSeconds();
    bIsRecording = true;
}

FRecordedLoop UInputRecorderComponent::StopAndGetLoop()
{
    bIsRecording = false;
    CurrentLoop.LoopDuration = GetWorld()->GetTimeSeconds() - RecordStartTime;
    CurrentLoopIndex++;
    return CurrentLoop;
}

void UInputRecorderComponent::RecordFrame(
    const FVector& WorldPos,
    const FRotator& WorldRot,
    const FVector& WorldVelocity,
    float MoveForward,
    float MoveRight,
    bool bJump,
    bool bJumpPressed,
    bool bGrab,
    bool bGrabPressed,
    bool bInteract,
    bool bThrow,
    AActor* GrabbedActor,
    const FVector& ThrowImpulse)
{
    if (!bIsRecording) return;

    FTemporalFrame Frame;
    Frame.Timestamp     = GetWorld()->GetTimeSeconds() - RecordStartTime;
    Frame.Position      = WorldPos;
    Frame.Rotation      = WorldRot;
    Frame.Velocity      = WorldVelocity;
    Frame.MoveForward   = MoveForward;
    Frame.MoveRight     = MoveRight;
    Frame.bJump         = bJump;
    Frame.bJumpPressed  = bJumpPressed;
    Frame.bGrab         = bGrab;
    Frame.bGrabPressed  = bGrabPressed;
    Frame.bInteract     = bInteract;
    Frame.bThrow        = bThrow;
    Frame.GrabbedActor  = GrabbedActor;
    Frame.ThrowImpulse  = ThrowImpulse;

    CurrentLoop.Frames.Add(Frame);
}

float UInputRecorderComponent::GetElapsedLoopTime() const
{
    if (!bIsRecording) return 0.f;
    return GetWorld()->GetTimeSeconds() - RecordStartTime;
}

void UInputRecorderComponent::StampThrowOnLastFrame(const FVector& ThrowImpulse)
{
    if (CurrentLoop.Frames.Num() > 0)
    {
        CurrentLoop.Frames.Last().bThrow = true;
        CurrentLoop.Frames.Last().ThrowImpulse = ThrowImpulse;
    }
}

void UInputRecorderComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // Auto-stop when the loop time limit is hit
    if (bIsRecording && MaxLoopDuration > 0.f)
    {
        if (GetElapsedLoopTime() >= MaxLoopDuration)
        {
            FRecordedLoop Completed = StopAndGetLoop();
            OnMaxDurationReached.Broadcast(Completed);
        }
    }
}
