#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/TemporalObjectInterface.h"
#include "Core/TemporalUtils.h"
#include "TemporalButton.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

// ============================================================
// ATemporalButton
//
// A wall-mounted toggle/momentary button activated by pressing 
// Interact (F) while facing it. Works for both player and echo.
//
// The caller (PerformInteract / PerformEchoInteract) is looking for 
// a single ITemporalObjectInterface actor via sphere sweeps within a 
// certain range and then checks whether it's already active and routes 
// to either OnActivated or OnDeactivated accordingly. This means:
//
//   First F press  → OnActivated   → Press()   → bIsPressed = true
//   Second F press → OnDeactivated → Release() → bIsPressed = false
//
// This toggle behavior only applies to latching buttons.
// Non-latching (momentary) buttons auto-release after HoldDuration
// and cannot be manually deactivated.
//
// TemporalType:
//   Normal   — resets to unpressed on rewind
//   Anchored — stays in current state across rewinds
//
// BLUEPRINT SETUP:
//   1. Place BP_TemporalButton in level
//   2. Wire OnButtonStateChanged to a door's RegisterSwitchState
//   3. Set SwitchId to match the door's expected ID
// ============================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnButtonStateChanged, bool, bIsPressed);

UCLASS(DisplayName="Temporal Button (Wall)")
class TEMPORALECHO_API ATemporalButton : public AActor, public ITemporalObjectInterface
{
    GENERATED_BODY()

public:
    ATemporalButton();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UStaticMeshComponent* HousingMesh;   // The wall plate

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UStaticMeshComponent* ButtonMesh;    // The pressable knob

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Button")
    ETemporalObjectType TemporalType = ETemporalObjectType::Normal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Button")
    FString ButtonLabel = TEXT("A");

    /** 
     * If true: the button stays pressed until F is pressed again (Latching/Toggle button).
     * If false: the button auto-releases after HoldDuration seconds (Momentary button).
     * Momentary buttons cannot be manually deactivated via F, they
     * release on their own timer. Useful for timed platforms.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Button")
    bool bIsLatchingButton = true;

    /** For non-latching buttons: how long to stay pressed (seconds). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Button",
              meta=(EditCondition="!bIsLatchingButton", ClampMin=0.1f))
    float HoldDuration = 2.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Button")
    FLinearColor ActiveColor   = TemporalDefaults::ActiveColor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Button")
    FLinearColor InactiveColor = TemporalDefaults::InactiveColor;

    // -------------------------------------------------------
    // Press / Release — called by player/echo interact system
    // -------------------------------------------------------
    
    /** Activate the button (called by OnActivated). */
    UFUNCTION(BlueprintCallable, Category = "Temporal|Button")
    void Press();
    
    /** Deactivate the button (called by OnDeactivated). */
    UFUNCTION(BlueprintCallable, Category = "Temporal|Button")
    void Release();

    UFUNCTION(BlueprintPure, Category = "Temporal|Button")
    bool IsPressed() const { return bIsPressed; }

    // -------------------------------------------------------
    // Events
    // -------------------------------------------------------

    UPROPERTY(BlueprintAssignable, Category = "Temporal|Events")
    FOnButtonStateChanged OnButtonStateChanged;

    // -------------------------------------------------------
    // ITemporalObjectInterface
    // -------------------------------------------------------

    virtual ETemporalObjectType GetTemporalType_Implementation() const override { return TemporalType; }

    virtual void ResetToInitialState_Implementation() override;
    
    // Reports whether the button is currently pressed.
    // Used by PerformInteract/PerformEchoInteract to decide
    // whether to call OnActivated or OnDeactivated.
    virtual bool IsActive_Implementation() const override { return bIsPressed; }

    /** Called when player/echo presses F while the button is not active. */
    virtual void OnActivated_Implementation(AActor* Activator, int32 LoopIndex) override;

    /** Called when player/echo presses F while the button is already active. */
    virtual void OnDeactivated_Implementation(AActor* Activator, int32 LoopIndex) override;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

private:
    bool bIsPressed = false;
    float HoldTimer = 0.f;

    UPROPERTY()
    UMaterialInstanceDynamic* ButtonMaterialDynamic = nullptr;

    void SetPressedVisuals(bool bPressed) const;
};
