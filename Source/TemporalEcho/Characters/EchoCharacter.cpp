#include "Characters/EchoCharacter.h"
#include "Characters/EchoPlaybackComponent.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "NiagaraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/TemporalObjectInterface.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "Props/TemporalBox.h"

// ============================================================
// Construction
// ============================================================

AEchoCharacter::AEchoCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    // Playback component — the brains of the echo
    PlaybackComponent = CreateDefaultSubobject<UEchoPlaybackComponent>(TEXT("PlaybackComponent"));

    // Physics handle for grabbing objects during replay
    GrabHandle = CreateDefaultSubobject<UPhysicsHandleComponent>(TEXT("GrabHandle"));

    // Niagara trail — assign NS_EchoTrail asset in Blueprint subclass
    EchoTrail = CreateDefaultSubobject<UNiagaraComponent>(TEXT("EchoTrail"));
    EchoTrail->SetupAttachment(GetMesh());
    EchoTrail->bAutoActivate = false;

    // Echoes don't cast dynamic shadows (performance + clarity)
    GetMesh()->bCastDynamicShadow = false;

    // Allow echoes to be walked on top of (Echo Staircase puzzle!)
    GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
    
    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    
    // Required: allow movement without a controller.
    // Without this, CharacterMovementComponent ignores externally-set
    // velocity on unpossessed characters. The echo has no controller,
    // so without this flag MoveComp->Velocity = X is silently discarded
    // every tick by the movement update loop.
    MoveComp->bRunPhysicsWithNoController = true;

    // We drive rotation directly from recorded frames — don't let the
    // movement component override it based on the velocity direction.
    MoveComp->bOrientRotationToMovement = false;

    // Match player's movement settings exactly, so physics feel identical
    MoveComp->JumpZVelocity = 700.f;
    MoveComp->AirControl = 0.35f;
    MoveComp->MaxWalkSpeed = 500.f;
    MoveComp->MinAnalogWalkSpeed = 20.f;
    MoveComp->BrakingDecelerationWalking = 2000.f;
    MoveComp->BrakingDecelerationFalling = 1500.f;
    MoveComp->GravityScale = 1.f;
    
    UE_LOG(LogTemp, Log, TEXT("[EchoCharacter] Echo %s constructed."), *GetName());
}

// ============================================================
// Initialization
// ============================================================

void AEchoCharacter::InitializePlayback(const FRecordedLoop& Loop, int32 EchoIndex)
{
    MyEchoIndex = EchoIndex;

    // Wire delegates
    PlaybackComponent->OnPlaybackFinished.AddDynamic(this, &AEchoCharacter::OnPlaybackFinished);
    PlaybackComponent->OnInteractFrame.AddDynamic(this, &AEchoCharacter::OnInteractFrame);
    PlaybackComponent->OnThrowFrame.AddDynamic(this, &AEchoCharacter::OnThrowFrame);

    // Apply hologram visuals
    ApplyEchoVisuals(EchoIndex);
    
    // Enable Custom Depth & Outline
    GetMesh()->SetRenderCustomDepth(true);
    GetMesh()->SetCustomDepthStencilValue(EchoIndex);

    // Start Niagara trail
    if (EchoTrail)
    {
        EchoTrail->Activate(true);
        // Pass color to the Niagara system
        if (EchoColors.IsValidIndex(EchoIndex))
        {
            EchoTrail->SetColorParameter(TEXT("TrailColor"), EchoColors[EchoIndex]);
        }
    }

    // Begin playback
    PlaybackComponent->InitializePlayback(Loop);

    UE_LOG(LogTemp, Log, TEXT("[EchoCharacter] Echo #%d initialized. Loop %d, %d frames."),
        EchoIndex, Loop.LoopIndex, Loop.Frames.Num());
}

// ============================================================
// BeginPlay
// ============================================================

void AEchoCharacter::BeginPlay()
{
    Super::BeginPlay();

    // Echoes don't receive player input
    AutoPossessAI = EAutoPossessAI::Disabled;
    
    UE_LOG(LogTemp, Log, TEXT("[EchoCharacter] Echo #%d / %s begun play."), MyEchoIndex, *GetName());
}

// ============================================================
// Tick — handle dissolve-out
// ============================================================

void AEchoCharacter::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (bDissolvingOut)
    {
        DissolveTimer += DeltaTime;
        float Progress = FMath::Clamp(DissolveTimer / DissolveDuration, 0.f, 1.f);

        if (HologramMaterial)
        {
            HologramMaterial->SetScalarParameterValue(DissolveParameterName, Progress);
        }

        if (Progress >= 1.f)
        {
            // Fully dissolved — destroy this echo
            Destroy();
        }
    }

#if WITH_EDITOR
    // Debug: draw the echo's recorded path in green
    if (PlaybackComponent && PlaybackComponent->IsPlaying())
    {
        DrawDebugSphere(GetWorld(), GetActorLocation(), 15.f, 8,
            FColor::Cyan, false, -1.f, 0, 1.f);
    }
#endif
}

// ============================================================
// Visual Setup
// ============================================================

void AEchoCharacter::ApplyEchoVisuals(int32 EchoIndex)
{
    if (!GetMesh()) return;

    // Create a dynamic material instance so we can set parameters at runtime
    HologramMaterial = GetMesh()->CreateDynamicMaterialInstance(0);
    if (!HologramMaterial) return;

    // Set the echo's unique color
    FLinearColor EchoColor = EchoColors.IsValidIndex(EchoIndex)
        ? EchoColors[EchoIndex]
        : FLinearColor(0.f, 0.8f, 1.f, 0.6f);

    HologramMaterial->SetVectorParameterValue(ColorParameterName, EchoColor);
    HologramMaterial->SetScalarParameterValue(DissolveParameterName, 0.f);

    // Apply to all mesh material slots
    for (int32 i = 0; i < GetMesh()->GetNumMaterials(); i++)
    {
        GetMesh()->SetMaterial(i, HologramMaterial);
    }
}

// ============================================================
// Playback Callbacks
// ============================================================

void AEchoCharacter::OnInteractFrame(bool bGrab, bool bGrabPressed, bool bInteract)
{
    // bGrabPressed = rising edge (one frame) — trigger the grab sweep
    if (bGrabPressed && !bIsGrabbing)
    {
        PerformEchoGrab();
    }
    // bGrab = sustained hold — keep the grabbed object following the echo
    // This is the key fix: without this the PhysicsHandle target never updates
    // and the held object stays at the grab position while the echo walks away.
    else if (bGrab && bIsGrabbing && CurrentlyGrabbedActor)
    {
        UpdateEchoGrabHold();
    }
    // Release when bGrab goes false (player released the hold)
    else if (!bGrab && bIsGrabbing)
    {
        GrabHandle->ReleaseComponent();
        CurrentlyGrabbedActor = nullptr;
        bIsGrabbing = false;
    }

    if (bInteract)
    {
        PerformEchoInteract();
    }
}

void AEchoCharacter::OnThrowFrame(FVector Impulse)
{
    PerformEchoThrow(Impulse);
}

void AEchoCharacter::OnPlaybackFinished()
{
    UE_LOG(LogTemp, Log, TEXT("[EchoCharacter] Echo #%d playback finished. Dissolving out."),
        MyEchoIndex);

    // Release anything still grabbed
    if (bIsGrabbing)
    {
        GrabHandle->ReleaseComponent();
        bIsGrabbing = false;
    }

    // Begin the dissolve-out sequence
    bDissolvingOut = true;
    DissolveTimer = 0.f;

    // Stop Niagara trail
    if (EchoTrail) EchoTrail->Deactivate();

    // Disable collision so the echo doesn't interfere as it fades
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// ============================================================
// Interaction Replay
// ============================================================

void AEchoCharacter::PerformEchoInteract()
{
    // Sphere trace for interactable objects (buttons, levers)
    FVector Start = GetActorLocation();
    FVector End = Start + GetActorForwardVector() * 120.f;

    FHitResult Hit;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);

    if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity,
        ECC_WorldDynamic, FCollisionShape::MakeSphere(50.f), Params))
    {
        AActor* HitActor = Hit.GetActor();
        if (!HitActor) return;
        
        // ITemporalObjectInterface actors' activation/deactivation by an echo.
        // LoopIndex tells the actor which echo is activating/deactivating it.
        // The same interface is used by the player (with -1 as the LoopIndex).
        if (HitActor->GetClass()->ImplementsInterface(UTemporalObjectInterface::StaticClass()))
        {
            // LoopIndex identifies which echo is interacting.
            const int32 EchoLoopIndex = PlaybackComponent->GetLoopIndex();
            
            // Toggle: check whether the object is currently active.
            // If active    → call OnDeactivated (echo turns it off)
            // If inactive  → call OnActivated (echo turns it on)
            //
            // This works for TemporalButton, TemporalSwitch, any future lever,
            // or any other ITemporalObjectInterface actor that supports toggling.
            if (ITemporalObjectInterface::Execute_IsActive(HitActor))
            {
                ITemporalObjectInterface::Execute_OnDeactivated(HitActor, this, EchoLoopIndex);
                UE_LOG(LogTemp, Log, TEXT("[EchoCharacter] Echo #%d interact with: %s - Deactivated it"), MyEchoIndex, *HitActor->GetName());
            }
            else
            {
                ITemporalObjectInterface::Execute_OnActivated(HitActor, this, EchoLoopIndex);
                UE_LOG(LogTemp, Log, TEXT("[EchoCharacter] Echo #%d interact with: %s - Activated it"), MyEchoIndex, *HitActor->GetName());
            }
        }
    }
}

void AEchoCharacter::PerformEchoGrab()
{
    // Prefer an owned ghost: each echo grabs its own timeline copy of the box.
    // Without this, two echoes near overlapping grab ranges could steal each other's box.
    for (ATemporalBox* Ghost : OwnedGhosts)
    {
        if (!IsValid(Ghost)) continue;

        UPrimitiveComponent* GhostRoot = Cast<UPrimitiveComponent>(Ghost->GetRootComponent());
        if (!GhostRoot || !GhostRoot->IsSimulatingPhysics()) continue;

        // Only grab if the ghost is within the same reach as the sphere sweep (150 + 60 cm)
        constexpr float GrabRangeSq = 210.f * 210.f;
        if (FVector::DistSquared(GetActorLocation(), Ghost->GetActorLocation()) > GrabRangeSq) continue;

        GrabHandle->GrabComponentAtLocationWithRotation(
            GhostRoot, NAME_None,
            Ghost->GetActorLocation(),
            Ghost->GetActorRotation());

        CurrentlyGrabbedActor = Ghost;
        bIsGrabbing = true;

        UE_LOG(LogTemp, Log, TEXT("[EchoCharacter] Echo #%d grabbed owned ghost: %s"),
            MyEchoIndex, *Ghost->GetName());
        return;
    }

    // Fallback: sphere sweep for Normal boxes or any other physics prop
    FVector Start = GetActorLocation();
    FVector End = Start + GetActorForwardVector() * 150.f;

    TArray<FHitResult> Hits;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);

    GetWorld()->SweepMultiByChannel(
        Hits, Start, End,
        FQuat::Identity,
        ECC_PhysicsBody,
        FCollisionShape::MakeSphere(60.f),
        Params);

    for (const FHitResult& Hit : Hits)
    {
        UPrimitiveComponent* HitComp = Hit.GetComponent();
        if (!HitComp || !HitComp->IsSimulatingPhysics()) continue;

        // Skip ghosts owned by other echoes — they grab via the owned-ghost path above
        if (ATemporalBox* HitBox = Cast<ATemporalBox>(Hit.GetActor()))
        {
            if (HitBox->bIsGhost) continue;
        }

        GrabHandle->GrabComponentAtLocationWithRotation(
            HitComp,
            NAME_None,
            Hit.ImpactPoint,
            HitComp->GetComponentRotation());

        CurrentlyGrabbedActor = Hit.GetActor();
        bIsGrabbing = true;

        if (CurrentlyGrabbedActor->GetClass()->ImplementsInterface(UTemporalObjectInterface::StaticClass()))
        {
            const int32 EchoLoop = PlaybackComponent->GetLoopIndex();

            // Notify the object it's been grabbed by an echo
            ITemporalObjectInterface::Execute_OnActivated(CurrentlyGrabbedActor, this, EchoLoop);

            UE_LOG(LogTemp, Log, TEXT("[EchoCharacter] Echo #%d grabbed: %s"), MyEchoIndex, *CurrentlyGrabbedActor->GetName());
        }

        break; // Grab only one object
    }
}

void AEchoCharacter::UpdateEchoGrabHold()
{
    // Keep the held object floating in front of the echo — same as the
    // player's UpdateGrabHold(). Without this, the PhysicsHandle target
    // stays at the original grab location while the echo moves away,
    // so the object just dangles behind or gets pulled incorrectly.
    FVector HoldPos = GetActorLocation()
        + GetActorForwardVector() * 150.f
        + FVector(0.f, 0.f, 80.f);

    GrabHandle->SetTargetLocationAndRotation(HoldPos, GetActorRotation());
}

void AEchoCharacter::PerformEchoThrow(FVector Impulse)
{
    if (!bIsGrabbing || !CurrentlyGrabbedActor) return;
    
    UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(CurrentlyGrabbedActor->GetRootComponent());
    if (!Root) return;

    // Snap the hold position one final time so the box is exactly
    // where the echo is holding it — not lagging behind by one frame.
    // Without this the impulse fires on a box that may still be
    // moving toward the hold target, making the throw feel weak.
    UpdateEchoGrabHold();
    
    // Release and apply throw impulse
    GrabHandle->ReleaseComponent();
    //Root->AddImpulse(Impulse, NAME_None, true); // TODO: add a bool for throwing or just releasing..

    CurrentlyGrabbedActor = nullptr;
    bIsGrabbing = false;
}

// ============================================================
// Query
// ============================================================

bool AEchoCharacter::IsPlaybackActive() const
{
    return PlaybackComponent && PlaybackComponent->IsPlaying();
}

int32 AEchoCharacter::GetLoopIndex() const
{
    return PlaybackComponent ? PlaybackComponent->GetLoopIndex() : -1;
}
