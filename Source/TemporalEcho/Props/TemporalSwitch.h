#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/TemporalObjectInterface.h"
#include "Core/TemporalUtils.h"
#include "TemporalSwitch.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

// ============================================================
// ATemporalSwitch
//
// A floor pressure switch. Can be activated by:
//   - The player standing on it
//   - An echo standing on it
//   - A physics object (box) placed on it
//
// Types:
//   - Normal: resets every loop
//   - Anchored: stays activated across loops
//
// Broadcasts OnSwitchActivated / OnSwitchDeactivated.
// Wire these to doors, platforms, or other puzzle elements in BP.
// ============================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSwitchStateChanged, bool, bIsActive);

UCLASS(DisplayName="Temporal Switch (Pressure Plate)")
class TEMPORALECHO_API ATemporalSwitch : public AActor, public ITemporalObjectInterface
{
    GENERATED_BODY()

public:
    ATemporalSwitch();

    // -------------------------------------------------------
    // Components
    // -------------------------------------------------------

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UStaticMeshComponent* BaseMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UStaticMeshComponent* PlateMesh;  // Depresses when activated

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UBoxComponent* TriggerBox;

    // -------------------------------------------------------
    // Settings
    // -------------------------------------------------------

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Switch")
    ETemporalObjectType TemporalType = ETemporalObjectType::Normal;

    /** Label shown in HUD (e.g., "A", "B", "1"). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Switch")
    FString SwitchLabel = TEXT("A");

    /** Color of this switch's indicator light. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Switch")
    FLinearColor ActiveColor = TemporalDefaults::ActiveColor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Switch")
    FLinearColor InactiveColor = TemporalDefaults::InactiveColor;

    // -------------------------------------------------------
    // State
    // -------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Temporal|Switch")
    bool IsSwitchActive() const { return ActivatorCount > 0; }

    UFUNCTION(BlueprintPure, Category = "Temporal|Switch")
    int32 GetActivatorCount() const { return ActivatorCount; }

    // -------------------------------------------------------
    // Events — wire to doors, platforms, etc. in BP
    // -------------------------------------------------------

    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnSwitchStateChanged OnSwitchStateChanged;

    // -------------------------------------------------------
    // ITemporalObjectInterface overrides
    // -------------------------------------------------------

    virtual ETemporalObjectType GetTemporalType_Implementation() const override { return TemporalType; }

    virtual void ResetToInitialState_Implementation() override;
    // Reports whether any activator is currently on this switch.
    virtual bool IsActive_Implementation() const override { return ActivatorCount > 0; }
    // Unified activation — called by player (LoopIndex=-1) or echo (LoopIndex>=0)
    virtual void OnActivated_Implementation(AActor* Activator, int32 LoopIndex) override;
    // Unified deactivation — called by player (LoopIndex=-1) or echo (LoopIndex>=0)
    virtual void OnDeactivated_Implementation(AActor* Activator, int32 LoopIndex) override;

protected:
    virtual void BeginPlay() override;

    UFUNCTION()
    void OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
        bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
    int32 ActivatorCount = 0;
    bool bWasActive = false;

    UPROPERTY()
    UMaterialInstanceDynamic* PlateMaterialDynamic = nullptr;

    void SetActiveVisuals(bool bActive);
    void AddActivator();
    void RemoveActivator();
};
