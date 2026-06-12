#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/TemporalObjectInterface.h"
#include "TemporalDoor.generated.h"

class UStaticMeshComponent;
class UTimelineComponent;

// ============================================================
// ATemporalDoor
//
// Slides open when RequiredSwitchCount switches are active
// simultaneously. Wire each switch's OnSwitchStateChanged
// event to RegisterSwitchState() in the Level Blueprint.
//
// Always Anchored — never resets on rewind, only on full
// level reset (T key). Door state persists across loops
// so echoes can hold switches while the player runs through.
//
// BLUEPRINT SETUP:
//   1. Place BP_TemporalDoor in level
//   2. Set OpenOffset direction (default Z = slides upward)
//   3. Set RequiredSwitchCount to match your puzzle
//   4. In Level Blueprint, wire each BP_TemporalSwitch's
//      OnSwitchStateChanged → RegisterSwitchState(Id, Active)
//      Use Id = 0 for first switch, 1 for second, etc.
// ============================================================

UCLASS(DisplayName="Temporal Door")
class TEMPORALECHO_API ATemporalDoor : public AActor, public ITemporalObjectInterface
{
    GENERATED_BODY()
    
public:
    ATemporalDoor();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UStaticMeshComponent* DoorMesh;

    /** How many switches must be active simultaneously to open. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Door")
    int32 RequiredSwitchCount = 2;

    /** Direction and distance the door slides when open. Default = up 300cm. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Door")
    FVector OpenOffset = FVector(0.f, 0.f, 300.f);

    /** Seconds to slide from closed to fully open. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Door")
    float OpenDuration = 0.8f;

    /**
     * Call from each switch's OnSwitchStateChanged event in the Level Blueprint.
     * SwitchId must be unique per switch (0, 1, 2...).
     */
    UFUNCTION(BlueprintCallable, Category = "Temporal|Door")
    void RegisterSwitchState(int32 SwitchId, bool bIsActive);

    UFUNCTION(BlueprintPure, Category = "Temporal|Door")
    bool IsOpen() const { return bIsOpen; }
    
    // -------------------------------------------------------
    // ITemporalObjectInterface overrides
    // -------------------------------------------------------
    
    // Doors are always Anchored — persist across rewinds
    virtual ETemporalObjectType GetTemporalType_Implementation() const override { return ETemporalObjectType::Anchored; }
    virtual void ResetToInitialState_Implementation() override;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

private:
    TMap<int32, bool> SwitchStates;
    bool bIsOpen = false;
    bool bAnimating = false;
    float AnimProgress = 0.f;
    FVector ClosedLocation;
    FVector OpenLocation;

    void EvaluateDoorState();
    void UpdateDoorAnim(float DeltaTime);
};
