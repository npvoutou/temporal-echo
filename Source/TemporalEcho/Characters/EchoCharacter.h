#pragma once

#include "CoreMinimal.h"
#include "Core/TemporalUtils.h"
#include "GameFramework/Character.h"
#include "Core/TemporalTypes.h"
#include "EchoCharacter.generated.h"

class UEchoPlaybackComponent;
class UPhysicsHandleComponent;
class UNiagaraComponent;
class UMaterialInstanceDynamic;
class ATemporalBox;

// ============================================================
// AEchoCharacter
//
// The "ghost" actor. Spawned by TimelineManagerSubsystem.
// Uses EchoPlaybackComponent to replay a recorded loop.
//
// Visually: translucent holographic material + Niagara trail.
// Physically: real ACharacter with collision — presses buttons,
//             pushes boxes, blocks lasers. NOT a ghost in physics.
//
// HOW TO SET UP IN EDITOR:
//   1. Duplicate your player's BP_ThirdPersonCharacter
//   2. Name it BP_EchoCharacter
//   3. Set mesh material to M_EchoHologram (create below)
//   4. Add NiagaraComponent with NS_EchoTrail
//   5. Assign BP_EchoCharacter to TimelineManagerSubsystem.EchoClass
// ============================================================

UCLASS(DisplayName="Echo Character")
class TEMPORALECHO_API AEchoCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AEchoCharacter();

    // -------------------------------------------------------
    // Initialization — called by TimelineManagerSubsystem
    // -------------------------------------------------------

    /**
     * Initialize this Echo with a recorded loop and visual index.
     * EchoIndex controls the visual color tint (each echo is distinct).
     */
    UFUNCTION(BlueprintCallable, Category = "Temporal|Echo")
    void InitializePlayback(const FRecordedLoop& Loop, int32 EchoIndex);

    // -------------------------------------------------------
    // Components
    // -------------------------------------------------------

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Temporal|Components")
    UEchoPlaybackComponent* PlaybackComponent;

    /** Grab handle — used when replaying grab actions. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Temporal|Components")
    UPhysicsHandleComponent* GrabHandle;

    /** Optional Niagara particle trail. Assign NS_EchoTrail in the BP. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Temporal|Components")
    UNiagaraComponent* EchoTrail;

    // -------------------------------------------------------
    // Visual Settings
    // -------------------------------------------------------

    /**
     * Each echo gets a unique color from this list.
     * Index 0 = first echo, 1 = second, etc.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Visual")
    TArray<FLinearColor> EchoColors = {
        FLinearColor(0.0f, 0.8f, 1.0f, 0.6f),   // Cyan
        FLinearColor(1.0f, 0.4f, 0.0f, 0.6f),   // Orange
        FLinearColor(0.4f, 1.0f, 0.2f, 0.6f),   // Green
        FLinearColor(0.8f, 0.0f, 1.0f, 0.6f),   // Purple
        FLinearColor(1.0f, 1.0f, 0.0f, 0.6f),   // Yellow
    };
    
    // Socket name on the Echo's skeletal mesh to which the NS_EchoTrail will be attached
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temporal|Visual")
    FName ParentSocketForTrail{"spine_01"};

    /** Material parameter name for the color tint on M_EchoHologram. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Visual")
    FName ColorParameterName = TEXT("EchoColor");

    /** Material parameter name for flicker/dissolve intensity. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|Visual")
    FName DissolveParameterName = TEXT("DissolveAmount");

    // -------------------------------------------------------
    // Query
    // -------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Temporal|Echo")
    bool IsPlaybackActive() const;

    UFUNCTION(BlueprintPure, Category = "Temporal|Echo")
    int32 GetEchoIndex() const { return MyEchoIndex; }

    UFUNCTION(BlueprintPure, Category = "Temporal|Echo")
    int32 GetLoopIndex() const;
    
    // -------------------------------------------------------
    // Animation variables — read these in your ABP instead of
    // reading from the movement component directly. They hold
    // the RAW recorded values, unmodified by physics processing.
    // -------------------------------------------------------
    
    /** Recorded player speed. Use this in ABP for walk/run blend.
     *  More accurate than GetVelocity() of the CMC which reflects
     *  post-physics-processed velocity, not the original player speed. */
    UPROPERTY(BlueprintReadOnly, Category = "Temporal|Animation")
    FVector RecordedVelocity = FVector::ZeroVector;

    /** True when the echo was airborne in the recording. Use for jump anim. */
    UPROPERTY(BlueprintReadOnly, Category = "Temporal|Animation")
    bool bRecordedIsInAir = false;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

private:
    int32 MyEchoIndex = 0;

    UPROPERTY()
    UMaterialInstanceDynamic* HologramMaterial = nullptr;

    // Called by PlaybackComponent delegates
    UFUNCTION()
    void OnInteractFrame(bool bGrab, bool bGrabPressed, bool bInteract);

    UFUNCTION()
    void OnThrowFrame(FVector Impulse);

    UFUNCTION()
    void OnPlaybackFinished();

    void ApplyEchoVisuals(int32 EchoIndex);
    void PerformEchoInteract();
    void PerformEchoGrab();
    void UpdateEchoGrabHold(); // Updates PhysicsHandle target while holding
    void PerformEchoThrow(FVector Impulse);

    // Grab state
    UPROPERTY()
    AActor* CurrentlyGrabbedActor = nullptr;
    bool bIsGrabbing = false;

    // Ghost boxes spawned for this echo by TimelineManagerSubsystem.
    // Checked first in PerformEchoGrab so the echo always interacts with
    // its own timeline copy of the box, not another echo's ghost.
    UPROPERTY()
    TArray<ATemporalBox*> OwnedGhosts;

    // Dissolve-out on playback end
    bool bDissolvingOut = false;
    float DissolveTimer = 0.f;
    float DissolveDuration = TemporalDefaults::EchoDissolveDuration;
};
