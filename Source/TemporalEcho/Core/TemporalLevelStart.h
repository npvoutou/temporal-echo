#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TemporalLevelStart.generated.h"

class UArrowComponent;
class UBillboardComponent;

// ============================================================
// ATemporalLevelStart
//
// Place ONE of these in your puzzle level to define where the
// player and echoes spawn at the start of each loop.
//
// This replaces the approach of using the player's BeginPlay
// spawn position — which was unreliable if PlayerStart is
// in a different location from the intended loop start.
//
// HOW TO USE:
//   1. Place BP_TemporalLevelStart in your level
//   2. Position and rotate it exactly where you want the
//      player to rewind to (facing direction matters)
//   3. It auto-registers with TimelineManagerSubsystem
//      in BeginPlay — no Blueprint wiring needed
//
// The arrow component shows the facing direction visually
// in the editor so you can align it precisely.
// ============================================================

UCLASS(DisplayName="Temporal Level Start")
class TEMPORALECHO_API ATemporalLevelStart : public AActor
{
    GENERATED_BODY()

public:
    ATemporalLevelStart();

    /** Visual arrow showing spawn facing direction (editor only). */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UArrowComponent* DirectionArrow;

    /** Editor billboard so it's visible when placed. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UBillboardComponent* Billboard;

    /**
     * If true, also teleports the player to this location immediately
     * on BeginPlay (overrides PlayerStart position).
     * Useful when the level's PlayerStart is in a different location
     * from the intended puzzle start.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|LevelStart")
    bool bTeleportPlayerOnBeginPlay = false;

protected:
    virtual void BeginPlay() override;

#if WITH_EDITOR
    // Draw a helpful ground marker in the editor viewport
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
