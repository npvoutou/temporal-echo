#include "Core/TimelineManagerSubsystem.h"
#include "Core/TemporalObjectInterface.h"
#include "Characters/EchoCharacter.h"
#include "Props/TemporalBox.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

// ============================================================
// Setup
// ============================================================

void UTimelineManagerSubsystem::RegisterLevelStart(const FTransform& StartTransform)
{
    LevelStartTransform = StartTransform;

    // Save the initial state of all TimelineOwned objects for Loop 0.
    // This is the world state at level start — before the player does anything.
    SaveTimelineOwnedStatesForNextLoop();

    UE_LOG(LogTemp, Log, TEXT("[TimelineManager] Level start registered at %s"),
        *StartTransform.GetLocation().ToString());
}

// ============================================================
// Core Loop — Rewind
// ============================================================

bool UTimelineManagerSubsystem::CommitLoopAndRewind(const FRecordedLoop& Loop, ACharacter* Player)
{
    if (!EchoClass)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[TimelineManager] CommitLoopAndRewind called but EchoClass is not set! "
                 "Set it in your GameMode or TimelineManager settings."));
        return false;
    }

    if (Loop.Frames.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("[TimelineManager] Tried to commit an empty loop. Ignoring."));
        return false;
    }

    // 1. If at echo limit, destroy the oldest one to make room
    if (ActiveEchoes.Num() >= MaxActiveEchoes)
    {
        DestroyOldestEcho();
    }

    // 2. Store the loop recording
    StoredLoops.Add(Loop);

    // 3. Reset all Normal temporal objects back to their initial state
    ResetAllNormalObjects();

    // 4. Spawn a new echo that will replay this loop
    SpawnEcho(Loop);

    // 5. Teleport the player back to the level start
    TeleportPlayerToStart(Player);

    // 6. Save TimelineOwned object states NOW for the NEXT loop.
    // The player is about to start Loop N+1, so snapshot all objects.
    // When Echo N+1 spawns later, it will restore to this position.
    SaveTimelineOwnedStatesForNextLoop();

    // 7. Notify listeners (HUD, audio, VFX)
    OnRewindExecuted.Broadcast(ActiveEchoes.Num());

    UE_LOG(LogTemp, Log, TEXT("[TimelineManager] Rewind complete. Active echoes: %d / %d"),
        ActiveEchoes.Num(), MaxActiveEchoes);

    return true;
}

// ============================================================
// Level Reset
// ============================================================

void UTimelineManagerSubsystem::ResetLevel(ACharacter* Player)
{
    // Destroy all echoes
    for (AEchoCharacter* Echo : ActiveEchoes)
    {
        if (IsValid(Echo)) Echo->Destroy();
    }
    ActiveEchoes.Empty();
    StoredLoops.Empty();

    // Reset all temporal objects (including Anchored ones on full reset)
    TArray<AActor*> TemporalActors;
    UGameplayStatics::GetAllActorsWithInterface(
        GetWorld(), UTemporalObjectInterface::StaticClass(), TemporalActors);

    for (AActor* Actor : TemporalActors)
    {
        // Full level reset resets everything, including Anchored
        ITemporalObjectInterface::Execute_ResetToInitialState(Actor);
    }

    TeleportPlayerToStart(Player);
    OnLevelReset.Broadcast();

    UE_LOG(LogTemp, Log, TEXT("[TimelineManager] Full level reset."));
}

// ============================================================
// Echo Management
// ============================================================

void UTimelineManagerSubsystem::SpawnEcho(const FRecordedLoop& Loop)
{
    UWorld* World = GetWorld();
    if (!World) return;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    AEchoCharacter* Echo = World->SpawnActor<AEchoCharacter>(
        EchoClass,
        LevelStartTransform,
        Params);

    if (!Echo)
    {
        UE_LOG(LogTemp, Error, TEXT("[TimelineManager] Failed to spawn EchoCharacter!"));
        return;
    }

    // For each TimelineOwned box, spawn a ghost at its saved loop position
    // instead of teleporting the real box. This lets multiple echoes simultaneously
    // interact with "the same" box in different positions — the paradox relay.
    // Each echo owns its ghosts; the sweep in PerformEchoGrab prefers them.
    // Non-box TimelineOwned actors fall back to the original restore path.
    TArray<AActor*> TemporalActors;
    UGameplayStatics::GetAllActorsWithInterface(
        GetWorld(), UTemporalObjectInterface::StaticClass(), TemporalActors);

    for (AActor* Actor : TemporalActors)
    {
        if (ITemporalObjectInterface::Execute_GetTemporalType(Actor)
            != ETemporalObjectType::TimelineOwned) continue;

        if (ATemporalBox* Box = Cast<ATemporalBox>(Actor))
        {
            if (Box->bIsGhost) continue; // Never spawn ghosts of ghosts

            ATemporalBox* Ghost = Box->SpawnGhostForLoop(Loop.LoopIndex);
            if (Ghost)
            {
                Echo->OwnedGhosts.Add(Ghost);
                UE_LOG(LogTemp, Log,
                    TEXT("[TimelineManager] Ghost spawned for Echo #%d, Loop %d: '%s'"),
                    ActiveEchoes.Num(), Loop.LoopIndex, *Ghost->GetName());
            }
        }
        else
        {
            // Non-box TimelineOwned actor: use original restore behaviour
            ITemporalObjectInterface::Execute_RestoreStateForLoop(Actor, Loop.LoopIndex);

            UE_LOG(LogTemp, Log,
                TEXT("[TimelineManager] Restored '%s' to Loop %d state for Echo"),
                *Actor->GetName(), Loop.LoopIndex);
        }
    }

    Echo->InitializePlayback(Loop, ActiveEchoes.Num());
    ActiveEchoes.Add(Echo);
    OnEchoSpawned.Broadcast(Echo);

    UE_LOG(LogTemp, Log, TEXT("[TimelineManager] Echo #%d spawned. Loop %d, %d frames."),
        ActiveEchoes.Num() - 1, Loop.LoopIndex, Loop.Frames.Num());
}

void UTimelineManagerSubsystem::RemoveEcho(AEchoCharacter* Echo)
{
    ActiveEchoes.Remove(Echo);
    if (IsValid(Echo)) Echo->Destroy();
}

void UTimelineManagerSubsystem::DestroyOldestEcho()
{
    if (ActiveEchoes.Num() == 0) return;

    AEchoCharacter* Oldest = ActiveEchoes[0];
    ActiveEchoes.RemoveAt(0);
    if (IsValid(Oldest)) Oldest->Destroy();

    UE_LOG(LogTemp, Log, TEXT("[TimelineManager] Oldest echo destroyed to make room."));
}

// ============================================================
// Helpers
// ============================================================

void UTimelineManagerSubsystem::ResetAllNormalObjects() const
{
    TArray<AActor*> TemporalActors;
    UGameplayStatics::GetAllActorsWithInterface(
        GetWorld(), UTemporalObjectInterface::StaticClass(), TemporalActors);

    for (AActor* Actor : TemporalActors)
    {
        ETemporalObjectType Type =
            ITemporalObjectInterface::Execute_GetTemporalType(Actor);

        if (Type == ETemporalObjectType::Normal)
        {
            ITemporalObjectInterface::Execute_ResetToInitialState(Actor);
        }
        // TimelineOwned and Anchored objects: do nothing — they stay exactly where they are
    }
}

void UTimelineManagerSubsystem::SaveTimelineOwnedStatesForNextLoop() const
{
    const int32 NextLoopIndex = StoredLoops.Num(); // Loop that's about to start

    TArray<AActor*> TemporalActors;
    UGameplayStatics::GetAllActorsWithInterface(
        GetWorld(), UTemporalObjectInterface::StaticClass(), TemporalActors);

    for (AActor* Actor : TemporalActors)
    {
        if (ITemporalObjectInterface::Execute_GetTemporalType(Actor)
            == ETemporalObjectType::TimelineOwned)
        {
            ITemporalObjectInterface::Execute_SaveStateForLoop(Actor, NextLoopIndex);

            UE_LOG(LogTemp, Log,
                TEXT("[TimelineManager] Saved '%s' state for upcoming Loop %d"),
                *Actor->GetName(), NextLoopIndex);
        }
    }
}

void UTimelineManagerSubsystem::TeleportPlayerToStart(ACharacter* Player) const
{
    if (!IsValid(Player)) return;

    Player->SetActorLocation(LevelStartTransform.GetLocation(), false, nullptr,
        ETeleportType::ResetPhysics);
    Player->SetActorRotation(LevelStartTransform.GetRotation());

    // Reset controller rotation to match the level start direction
    if (AController* PC = Player->GetController())
    {
        PC->SetControlRotation(LevelStartTransform.GetRotation().Rotator());
    }
}
