#include "Props/TemporalSwitch.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TemporalUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Characters/EchoCharacter.h"
#include "Characters/TemporalPlayerCharacter.h"

ATemporalSwitch::ATemporalSwitch()
{
    PrimaryActorTick.bCanEverTick = false;

    BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
    SetRootComponent(BaseMesh);
    BaseMesh->SetCollisionProfileName(TEXT("BlockAll"));

    PlateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlateMesh"));
    PlateMesh->SetupAttachment(BaseMesh);
    PlateMesh->SetRelativeLocation(FVector(0.f, 0.f, 8.f));

    TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
    TriggerBox->SetupAttachment(BaseMesh);
    TriggerBox->SetBoxExtent(FVector(50.f, 50.f, 15.f));
    TriggerBox->SetRelativeLocation(FVector(0.f, 0.f, 15.f));
    TriggerBox->SetCollisionProfileName(TEXT("OverlapAll"));
}

void ATemporalSwitch::BeginPlay()
{
    Super::BeginPlay();

    // Create dynamic material for the plate emissive color feedback
    PlateMaterialDynamic = PlateMesh->CreateDynamicMaterialInstance(0);
    SetActiveVisuals(false);

    // Bind overlap events — player, echo, and physics props all activate the switch
    TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &ATemporalSwitch::OnTriggerBeginOverlap);
    TriggerBox->OnComponentEndOverlap.AddDynamic(this, &ATemporalSwitch::OnTriggerEndOverlap);

    UE_LOG(LogTemp, Verbose, TEXT("[TemporalSwitch] '%s' initialised (%s)."),
        *SwitchLabel, TemporalType == ETemporalObjectType::Anchored ? TEXT("Anchored") : TEXT("Normal"));
}

// ============================================================
// Overlap Detection
// ============================================================

void ATemporalSwitch::OnTriggerBeginOverlap(
    UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*,
    int32, bool, const FHitResult&)
{
    // Accept player, echoes, and physics props (boxes)
    if (Cast<ATemporalPlayerCharacter>(OtherActor) ||
        Cast<AEchoCharacter>(OtherActor) ||
        (OtherActor && OtherActor->GetRootComponent() &&
         OtherActor->GetRootComponent()->IsSimulatingPhysics()))
    {
        AddActivator();
    }
}

void ATemporalSwitch::OnTriggerEndOverlap(
    UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32)
{
    // Accept player, echoes, and physics props (boxes)
    if (Cast<ATemporalPlayerCharacter>(OtherActor) ||
        Cast<AEchoCharacter>(OtherActor) ||
        (OtherActor && OtherActor->GetRootComponent() &&
         OtherActor->GetRootComponent()->IsSimulatingPhysics()))
    {
        RemoveActivator();
    }
}

// ============================================================
// ITemporalObjectInterface
// ============================================================

void ATemporalSwitch::OnActivated_Implementation(AActor* Activator, int32 LoopIndex)
{
    // This is called when an Activator (Player or Echo) explicitly interacts ('F'
    // key) with switches. For floor switches, the overlap handles it. This is useful
    // for wall-mounted button-style switches that aren't pressure-sensitive.
    AddActivator();
    UE_LOG(LogTemp, Log, TEXT("[TemporalSwitch] '%s' activated by %s (loop %d)."),
        *SwitchLabel, *UTemporalUtils::GetActivatorType(Activator), LoopIndex);
}

void ATemporalSwitch::OnDeactivated_Implementation(AActor* Activator, int32 LoopIndex)
{
    RemoveActivator();
    UE_LOG(LogTemp, Log, TEXT("[TemporalSwitch] '%s' deactivated by %s (loop %d)."),
        *SwitchLabel, *UTemporalUtils::GetActivatorType(Activator), LoopIndex);
}

void ATemporalSwitch::ResetToInitialState_Implementation()
{
    ActivatorCount = 0;
    bWasActive = false;
    SetActiveVisuals(false);
    OnSwitchStateChanged.Broadcast(false);

    // Snap plate back up
    PlateMesh->SetRelativeLocation(FVector(0.f, 0.f, 8.f));
}

// ============================================================
// Internal State
// ============================================================

void ATemporalSwitch::AddActivator()
{
    ActivatorCount++;
    if (ActivatorCount == 1 && !bWasActive)
    {
        bWasActive = true;
        SetActiveVisuals(true);
        OnSwitchStateChanged.Broadcast(true);
        UE_LOG(LogTemp, Log, TEXT("[TemporalSwitch] '%s' ACTIVATED."), *SwitchLabel);
    }
}

void ATemporalSwitch::RemoveActivator()
{
    ActivatorCount = FMath::Max(0, ActivatorCount - 1);
    if (ActivatorCount == 0 && bWasActive)
    {
        // Anchored switches stay active even when nothing is on them
        if (TemporalType != ETemporalObjectType::Anchored)
        {
            bWasActive = false;
            SetActiveVisuals(false);
            OnSwitchStateChanged.Broadcast(false);
            UE_LOG(LogTemp, Log, TEXT("[TemporalSwitch] '%s' DEACTIVATED."), *SwitchLabel);
        }
    }
}

void ATemporalSwitch::SetActiveVisuals(bool bActive)
{
    if (!PlateMaterialDynamic) return;

    PlateMaterialDynamic->SetVectorParameterValue(
        TEXT("EmissiveColor"),
        bActive ? ActiveColor : InactiveColor);

    // Depress the plate when active
    FVector PlateZ = bActive ? FVector(0.f, 0.f, 4.f) : FVector(0.f, 0.f, 8.f);
    PlateMesh->SetRelativeLocation(PlateZ);
}
