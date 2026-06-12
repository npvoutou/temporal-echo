#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Core/TemporalTypes.h"
#include "TemporalObjectInterface.generated.h"

// ============================================================
// ITemporalObjectInterface
//
// Implement this on ANY actor that needs special time-loop
// behavior (boxes, switches, buttons, doors...).
//
// OnActivated / OnDeactivated are called by BOTH the player
// and echoes when they interact with this object. The caller
// (Activator) is passed so implementations can distinguish
// between player and echo if needed.
// ============================================================

UINTERFACE(MinimalAPI, Blueprintable)
class UTemporalObjectInterface : public UInterface
{
    GENERATED_BODY()
};

class TEMPORALECHO_API ITemporalObjectInterface
{
    GENERATED_BODY()

public:
    // -------------------------------------------------------
    // Required overrides
    // -------------------------------------------------------

    /**
     * Return the temporal behavior type of this object.
     * Called by TimelineManager to decide whether to reset it.
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Temporal")
    ETemporalObjectType GetTemporalType() const;
    virtual ETemporalObjectType GetTemporalType_Implementation() const { return ETemporalObjectType::Normal; }

    /**
     * Restore the object to its state at the very start of the level.
     * Called on Normal objects at the start of each loop.
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Temporal")
    void ResetToInitialState();
    virtual void ResetToInitialState_Implementation() {}

    // -------------------------------------------------------
    // Optional overrides (TimelineOwned objects)
    // -------------------------------------------------------

    /**
     * Save the object's current state tagged to a specific loop index.
     * Called automatically when the player presses Rewind.
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Temporal")
    void SaveStateForLoop(int32 LoopIndex);
    virtual void SaveStateForLoop_Implementation(int32 LoopIndex) {}

    /**
     * Restore the state this object had during a specific loop.
     * Called when spawning an Echo so it sees the world as it was.
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Temporal")
    void RestoreStateForLoop(int32 LoopIndex);
    virtual void RestoreStateForLoop_Implementation(int32 LoopIndex) {}

    // -------------------------------------------------------
    // Interaction hooks — called by BOTH player AND echo
    // -------------------------------------------------------
    
    /**
     * Query whether this object is currently active.
     * Called by PerformInteract / PerformEchoInteract to decide
     * whether to route to OnActivated or OnDeactivated.
     *
     * Each prop implements this to report its own active state:
     *   TemporalButton  → returns bIsPressed
     *   TemporalSwitch  → returns ActivatorCount > 0
     *   Future lever    → returns bIsOn
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Temporal")
    bool IsActive() const;
    virtual bool IsActive_Implementation() const { return false; }

    /**
     * Called when player/echo interacts (F) and IsActive() is false.
     * Activator: the actor triggering this (player or echo).
     * LoopIndex: echo loop index, or -1 for the player.
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Temporal")
    void OnActivated(AActor* Activator, int32 LoopIndex);
    virtual void OnActivated_Implementation(AActor* Activator, int32 LoopIndex) {}

    /**
     * Called when player/echo interacts (F) and IsActive() is true.
     * Only fires if the prop supports deactivation (e.g. latching buttons).
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Temporal")
    void OnDeactivated(AActor* Activator, int32 LoopIndex);
    virtual void OnDeactivated_Implementation(AActor* Activator, int32 LoopIndex) {}
};
