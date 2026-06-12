#include "Props/TemporalDoor.h"
#include "Components/StaticMeshComponent.h"

ATemporalDoor::ATemporalDoor()
{
    PrimaryActorTick.bCanEverTick = true;

    DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
    SetRootComponent(DoorMesh);
    DoorMesh->SetCollisionProfileName(TEXT("BlockAll"));
    DoorMesh->SetMobility(EComponentMobility::Movable);
}

void ATemporalDoor::BeginPlay()
{
    Super::BeginPlay();
    ClosedLocation = GetActorLocation();
    OpenLocation = ClosedLocation + OpenOffset;
}

void ATemporalDoor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (bAnimating) UpdateDoorAnim(DeltaTime);
}

void ATemporalDoor::RegisterSwitchState(int32 SwitchId, bool bIsActive)
{
    SwitchStates.FindOrAdd(SwitchId) = bIsActive;
    EvaluateDoorState();
}

void ATemporalDoor::EvaluateDoorState()
{
    int32 ActiveCount = 0;
    for (const auto& Pair : SwitchStates)
    {
        if (Pair.Value) ActiveCount++;
    }

    bool bShouldOpen = (ActiveCount >= RequiredSwitchCount);

    if (bShouldOpen != bIsOpen)
    {
        bIsOpen = bShouldOpen;
        bAnimating = true;
        // AnimProgress continues from current position for smooth reversal
        AnimProgress = bIsOpen ? AnimProgress : (1.f - AnimProgress);

        UE_LOG(LogTemp, Log, TEXT("[TemporalDoor] %s (Active switches: %d / %d)"),
            bIsOpen ? TEXT("OPENING") : TEXT("CLOSING"),
            ActiveCount, RequiredSwitchCount);
    }
}

void ATemporalDoor::UpdateDoorAnim(float DeltaTime)
{
    float Step = DeltaTime / FMath::Max(OpenDuration, 0.01f);
    AnimProgress = FMath::Clamp(AnimProgress + (bIsOpen ? Step : -Step), 0.f, 1.f);

    // Smooth step curve for satisfying animation feel
    float EasedProgress = FMath::SmoothStep(0.f, 1.f, AnimProgress);
    FVector NewLocation = FMath::Lerp(ClosedLocation, OpenLocation, EasedProgress);
    SetActorLocation(NewLocation);

    if (AnimProgress >= 1.f || AnimProgress <= 0.f)
        bAnimating = false;
}

void ATemporalDoor::ResetToInitialState_Implementation()
{
    // Reset all switch states
    for (auto& Pair : SwitchStates) Pair.Value = false;
    
    bIsOpen = false;
    bAnimating = false;
    AnimProgress = 0.f;
    SetActorLocation(ClosedLocation);
    
    UE_LOG(LogTemp, Verbose, TEXT("[TemporalDoor] Reset to closed."));
}