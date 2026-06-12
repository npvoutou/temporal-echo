#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/TemporalObjectInterface.h"
#include "Core/TemporalTypes.h"
#include "Core/TemporalUtils.h"
#include "TemporalBox.generated.h"

class UStaticMeshComponent;

// ============================================================
// ATemporalBox
//
// A physics box the player and echo can grab and throw.
// Three modes via TemporalType:
//
//   Normal			— resets to spawn position every rewind
//   Anchored		— never resets, stays where last placed
//   TimelineOwned	— remembers its position per loop index
//                  (for paradox puzzles with multiple echoes)
//
// BLUEPRINT SETUP:
//   1. Create BP_TemporalBox from ATemporalBox
//   2. Assign any cube static mesh to BoxMesh
//   3. Ensure BoxMesh has Simulate Physics = true
//   4. Set TemporalType based on puzzle needs
// ============================================================

UCLASS(DisplayName="Temporal Box")
class TEMPORALECHO_API ATemporalBox : public AActor, public ITemporalObjectInterface
{
	GENERATED_BODY()
	
public:
	ATemporalBox();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* BoxMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Box")
	ETemporalObjectType TemporalType = ETemporalObjectType::Normal;
	
	// -------------------------------------------------------
	// ITemporalObjectInterface overrides
	// -------------------------------------------------------
	
	virtual ETemporalObjectType GetTemporalType_Implementation() const override { return TemporalType; }

	virtual void ResetToInitialState_Implementation() override;
	virtual void SaveStateForLoop_Implementation(int32 LoopIndex) override;
	virtual void RestoreStateForLoop_Implementation(int32 LoopIndex) override;

	/**
	 * True for ghost copies created by SpawnGhostForLoop.
	 * Ghosts skip save/restore/reset — they exist only as physics stand-ins
	 * for a specific echo's timeline position and are destroyed on full reset.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Temporal|Box")
	bool bIsGhost = false;

	/**
	 * Spawn a physics clone of this box at its saved state for LoopIndex.
	 * Called by TimelineManagerSubsystem when an echo is spawned, so that
	 * each echo gets its own box copy at the position it recorded — enabling
	 * multiple echoes to interact with "the same" box at different positions.
	 * Returns nullptr if no saved state exists for that loop.
	 */
	ATemporalBox* SpawnGhostForLoop(int32 LoopIndex);

	// Visual feedback so players recognise TimelineOwned boxes
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Box")
	bool bShowTimelineOwnedVisual = true;

	/** Purple tint applied when TemporalType = TimelineOwned. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Box")
	FLinearColor TimelineOwnedColor = TemporalDefaults::TimelineOwnedColor;

protected:
	virtual void BeginPlay() override;

private:
	FVector InitialLocation;
	FRotator InitialRotation;

	// Per-loop state for TimelineOwned mode
	TMap<int32, FObjectInitialState> LoopStates;

	UPROPERTY()
	UMaterialInstanceDynamic* BoxMaterialDynamic = nullptr;
};