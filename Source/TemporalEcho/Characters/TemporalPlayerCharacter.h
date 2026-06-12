#pragma once

#include "CoreMinimal.h"
#include "Core/TemporalUtils.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "TemporalPlayerCharacter.generated.h"

class UInputMappingContext;
class UInputAction;
class UInputRecorderComponent;
class UPhysicsHandleComponent;
class USpringArmComponent;
class UCameraComponent;
class UTimelineManagerSubsystem;

// ============================================================
// TemporalPlayerCharacter — Enhanced Input Version
//
// UE5 uses Enhanced Input by default. This file shows how to
// wire up Temporal Echo actions using the new IA_ / IMC_ system
// instead of the legacy BindAxis/BindAction approach.
//
// SETUP STEPS:
//   1. Create Input Actions (right-click Content Browser → Input):
//        IA_Move        (Value Type: Axis2D)
//        IA_Look        (Value Type: Axis2D)
//        IA_Jump        (Value Type: Digital)
//        IA_Rewind      (Value Type: Digital)
//        IA_ResetLevel  (Value Type: Digital)
//        IA_Grab        (Value Type: Digital)
//        IA_Interact    (Value Type: Digital)
//
//   2. Create Input Mapping Context:
//        IMC_TemporalDefault
//        Map:
//          IA_Move        → WASD  (with 2D axis modifiers)
//          IA_Look        → Mouse XY
//          IA_Jump        → Space / Gamepad Face Bottom
//          IA_Rewind      → R     / Gamepad Right Shoulder
//          IA_ResetLevel  → T     / Gamepad Back/Select
//          IA_Grab        → E     / Gamepad Left Trigger
//          IA_Interact    → F     / Gamepad Face Left
//
//   3. In BP_TemporalPlayerCharacter, set the DataAsset
//      references for MappingContext and each InputAction.
//
// Adds:
//   - Input recording every Tick
//   - Rewind action (presses R / Gamepad RB)
//   - Full level reset (presses T / Gamepad Back)
//   - Grab / throw mechanic
//   - Interact (press switches, levers)
//
// HOW TO USE:
//   1. Open ThirdPersonGameMode, change DefaultPawnClass
//      to BP_TemporalPlayerCharacter.
//   2. In your puzzle level, place a TemporalLevelStart actor
//      (or call TimelineManagerSubsystem::RegisterLevelStart
//       from your level Blueprint).
//   3. Set TimelineManagerSubsystem.EchoClass = BP_EchoCharacter.
// ============================================================

UCLASS(DisplayName="Temporal Player Character")
class TEMPORALECHO_API ATemporalPlayerCharacter : public ACharacter
{
    GENERATED_BODY()

    // -------------------------------------------------------
    // Enhanced Input DataAssets — assign in BP subclass
    // -------------------------------------------------------

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Temporal|Input", meta=(AllowPrivateAccess=true))
    UInputMappingContext* DefaultMappingContext;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Temporal|Input", meta=(AllowPrivateAccess=true))
    UInputAction* MoveAction;
    
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Temporal|Input", meta=(AllowPrivateAccess=true))
    UInputAction* LookAction;
    
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Temporal|Input", meta=(AllowPrivateAccess=true))
    UInputAction* JumpAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Temporal|Input", meta=(AllowPrivateAccess=true))
    UInputAction* RewindAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Temporal|Input", meta=(AllowPrivateAccess=true))
    UInputAction* ResetLevelAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Temporal|Input", meta=(AllowPrivateAccess=true))
    UInputAction* GrabAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Temporal|Input", meta=(AllowPrivateAccess=true))
    UInputAction* InteractAction;
    
protected:
    
    // -------------------------------------------------------
    // Components
    // -------------------------------------------------------

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Temporal|Components")
    UInputRecorderComponent* InputRecorder;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Temporal|Components")
    UPhysicsHandleComponent* GrabHandle;
    
    /** Camera boom positioning the camera behind the character */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Temporal|Components")
    USpringArmComponent* CameraBoom;
    
    /** Follow camera */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Temporal|Components")
    UCameraComponent* FollowCamera;
    
public:
    
    ATemporalPlayerCharacter();
    
    // -------------------------------------------------------
    // Settings
    // -------------------------------------------------------
    
    /** Reach distance for grabbing and interacting. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Interaction")
    float GrabRange = TemporalDefaults::GrabRange;
    
    /** Height offset for the held object relative to the character. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Interaction")
    float GrabHoldHeight = TemporalDefaults::GrabHoldHeight;
    
    /** Distance offset for the held object relative to the character. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Interaction")
    float GrabHoldDistance = TemporalDefaults::GrabHoldDistance;    
    
    /** Impulse multiplier when throwing. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Interaction")
    float ThrowStrength = TemporalDefaults::ThrowStrength;
    
    // -------------------------------------------------------
    // Blueprint-readable state
    // -------------------------------------------------------
    
    UFUNCTION(BlueprintPure, Category = "Temporal|State")
    bool IsGrabbing() const { return bIsGrabbing; }
    
    UFUNCTION(BlueprintPure, Category = "Temporal|State")
    float GetCurrentLoopTime() const;

    UFUNCTION(BlueprintPure, Category = "Temporal|State")
    int32 GetActiveEchoCount() const;

    UFUNCTION(BlueprintPure, Category = "Temporal|State")
    bool CanRewindNow() const;

protected:
    
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    
    /** Initialize input action bindings */
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
    
    // -------------------------------------------------------
    // Enhanced Input callbacks
    // -------------------------------------------------------
    void HandleMove(const FInputActionValue& Value);
    void HandleLook(const FInputActionValue& Value);
    void HandleJump(const FInputActionValue& Value);
    void HandleJumpStop(const FInputActionValue& Value);
    void HandleRewind(const FInputActionValue& Value);
    void HandleResetLevel(const FInputActionValue& Value);
    void HandleGrab(const FInputActionValue& Value);
    void HandleGrabStop(const FInputActionValue& Value);
    void HandleInteract(const FInputActionValue& Value);
    
    // -------------------------------------------------------
    // Grab / Throw / Interact internal
    // -------------------------------------------------------
    void AttemptGrab();
    void ReleaseGrab();
    void ThrowGrabbedObject();
    void UpdateGrabHold();
    void PerformInteract();
    void ExecuteRewind();
    
    // -------------------------------------------------------
    // State / Per-frame input cache for recorder
    // -------------------------------------------------------
    float CurrentMoveForward = 0.f;
    float CurrentMoveRight = 0.f;
    bool bJumpThisFrame = false;
    bool bGrabThisFrame = false;
    bool bInteractThisFrame = false;
    bool bIsGrabbing = false;

    UPROPERTY()
    AActor* GrabbedActor = nullptr;

    UPROPERTY()
    UTimelineManagerSubsystem* TimelineManager = nullptr;
};
