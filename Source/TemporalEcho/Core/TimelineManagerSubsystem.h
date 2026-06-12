#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/TemporalTypes.h"
#include "TimelineManagerSubsystem.generated.h"

class AEchoCharacter;
class ACharacter;

// ============================================================
// UTimelineManagerSubsystem
//
// The single source of truth for the Temporal Echo system.
// Lives on the GameInstance — survives level streaming.
//
// USAGE:
//   auto* TM = GetGameInstance()->GetSubsystem<UTimelineManagerSubsystem>();
//   TM->CommitLoopAndRewind(RecordedLoop, PlayerCharacter);
// ============================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLevelReset);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEchoSpawned, AEchoCharacter*, Echo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRewindExecuted, int32, ActiveEchoCount);

UCLASS(DisplayName="Temporal Timeline Manager")
class TEMPORALECHO_API UTimelineManagerSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // -------------------------------------------------------
    // Configuration (set these in your GameMode or level BP)
    // -------------------------------------------------------

    /**
     * Maximum number of simultaneously active echoes.
     * When this limit is hit, the oldest echo is destroyed first.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Settings")
    int32 MaxActiveEchoes = 5;

    /** Blueprint class used when spawning Echo actors. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Settings")
    TSubclassOf<AEchoCharacter> EchoClass;

    // -------------------------------------------------------
    // Level setup — call once when a puzzle level begins
    // -------------------------------------------------------

    /**
     * Register the puzzle's start transform (where player and echoes spawn).
     * Call this from your level's GameMode or a puzzle controller actor.
     */
    UFUNCTION(BlueprintCallable, Category = "Temporal|Setup")
    void RegisterLevelStart(const FTransform& StartTransform);

    /**
     * Full level reset — destroys all echoes, restores all Normal objects,
     * clears all recorded loops. Hard reset for "stuck" situations.
     */
    UFUNCTION(BlueprintCallable, Category = "Temporal|Setup")
    void ResetLevel(ACharacter* Player);

    // -------------------------------------------------------
    // Core loop — called by the player when rewinding
    // -------------------------------------------------------

    /**
     * Commit the current loop recording, spawn an Echo replaying it,
     * and teleport the Player back to the level start.
     *
     * Returns true if an echo was successfully spawned.
     * Returns false if EchoClass is not set (log warning).
     */
    UFUNCTION(BlueprintCallable, Category = "Temporal|Loop")
    bool CommitLoopAndRewind(const FRecordedLoop& Loop, ACharacter* Player);

    // -------------------------------------------------------
    // Query
    // -------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Temporal|Query")
    int32 GetActiveEchoCount() const { return ActiveEchoes.Num(); }

    UFUNCTION(BlueprintPure, Category = "Temporal|Query")
    int32 GetTotalLoopsCompleted() const { return StoredLoops.Num(); }

    UFUNCTION(BlueprintPure, Category = "Temporal|Query")
    bool CanRewind() const { return ActiveEchoes.Num() < MaxActiveEchoes; }

    UFUNCTION(BlueprintPure, Category = "Temporal|Query")
    FTransform GetLevelStartTransform() const { return LevelStartTransform; }

    // -------------------------------------------------------
    // Echo management
    // -------------------------------------------------------

    /** Manually remove a specific echo (e.g., it fell out of the world). */
    UFUNCTION(BlueprintCallable, Category = "Temporal|Echoes")
    void RemoveEcho(AEchoCharacter* Echo);

    UFUNCTION(BlueprintPure, Category = "Temporal|Echoes")
    const TArray<AEchoCharacter*>& GetActiveEchoes() const { return ActiveEchoes; }

    // -------------------------------------------------------
    // Events — bind from GameMode, HUD, puzzle logic
    // -------------------------------------------------------

    /** Fired after CommitLoopAndRewind successfully rewinds. */
    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnRewindExecuted OnRewindExecuted;

    /** Fired when an echo is spawned. Use for visual/audio effects. */
    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnEchoSpawned OnEchoSpawned;

    /** Fired when ResetLevel is called. */
    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnLevelReset OnLevelReset;

private:
    UPROPERTY()
    TArray<FRecordedLoop> StoredLoops;

    UPROPERTY()
    TArray<AEchoCharacter*> ActiveEchoes;

    FTransform LevelStartTransform;

    // Internal helpers
    void SpawnEcho(const FRecordedLoop& Loop);
    void ResetAllNormalObjects() const;
    void SaveTimelineOwnedStatesForNextLoop() const;
    void DestroyOldestEcho();
    void TeleportPlayerToStart(ACharacter* Player) const;
};
