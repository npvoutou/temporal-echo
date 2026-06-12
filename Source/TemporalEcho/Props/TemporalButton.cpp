#include "Props/TemporalButton.h"

#include "Components/StaticMeshComponent.h"
#include "Core/TemporalUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

ATemporalButton::ATemporalButton()
{
    PrimaryActorTick.bCanEverTick = true;

    HousingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HousingMesh"));
    SetRootComponent(HousingMesh);
    HousingMesh->SetCollisionProfileName(TEXT("BlockAll"));
    
    // ButtonMesh sticks out from the housing along X axis.
    // Dimensions: housing ~20x60x60cm, button ~15x40x40cm cylinder.
    // Place housing flush with wall (thin side touching wall surface).
    ButtonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ButtonMesh"));
    ButtonMesh->SetupAttachment(HousingMesh);
    ButtonMesh->SetRelativeLocation(FVector(12.f, 0.f, 0.f)); // Sticks out from wall
}

void ATemporalButton::BeginPlay()
{
    Super::BeginPlay();
    ButtonMaterialDynamic = ButtonMesh->CreateDynamicMaterialInstance(0);
    SetPressedVisuals(false);
}

void ATemporalButton::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Momentary (non-latching) button: auto-release after HoldDuration
    if (bIsPressed && !bIsLatchingButton)
    {
        HoldTimer += DeltaTime;
        if (HoldTimer >= HoldDuration)
        {
            Release();
            UE_LOG(LogTemp, Log, TEXT("[TemporalButton] '%s' auto-released after %f seconds."), *ButtonLabel, HoldDuration);
        }
    }
}

// ============================================================
// Press / Release — called by player/echo interact system
// ============================================================

void ATemporalButton::Press()
{
    if (bIsPressed) return; // Already pressed — caller should have routed to Release()

    bIsPressed = true;
    HoldTimer = 0.f;
    SetPressedVisuals(true);
    OnButtonStateChanged.Broadcast(true);

    UE_LOG(LogTemp, Log, TEXT("[TemporalButton] '%s' PRESSED."), *ButtonLabel);
}

void ATemporalButton::Release()
{
    if (!bIsPressed) return; // Already released
    
    bIsPressed = false;
    HoldTimer = 0.f;
    SetPressedVisuals(false);
    OnButtonStateChanged.Broadcast(false);

    UE_LOG(LogTemp, Log, TEXT("[TemporalButton] '%s' RELEASED."), *ButtonLabel);
}

// ============================================================
// ITemporalObjectInterface
// ============================================================

void ATemporalButton::OnActivated_Implementation(AActor* Activator, int32 LoopIndex)
{
    Press();
    UE_LOG(LogTemp, Log, TEXT("[TemporalButton] '%s' pressed by %s (loop %d)."),
        *ButtonLabel, *UTemporalUtils::GetActivatorType(Activator), LoopIndex);
}

void ATemporalButton::OnDeactivated_Implementation(AActor* Activator, int32 LoopIndex)
{
    // Only latching buttons can be manually deactivated.
    // Momentary buttons release on their own timer.
    if (bIsLatchingButton)
    {
        Release();
        UE_LOG(LogTemp, Log, TEXT("[TemporalButton] '%s' released by %s (loop %d)."),
            *ButtonLabel, *UTemporalUtils::GetActivatorType(Activator), LoopIndex);
    }
}

void ATemporalButton::ResetToInitialState_Implementation()
{
    bIsPressed = false;
    HoldTimer = 0.f;
    SetPressedVisuals(false);
    OnButtonStateChanged.Broadcast(false);
    
    UE_LOG(LogTemp, Log, TEXT("[TemporalButton] '%s' RESET."), *ButtonLabel);
}

// ============================================================
// Visuals
// ============================================================

void ATemporalButton::SetPressedVisuals(bool bPressed) const
{
    if (!ButtonMaterialDynamic) return;

    ButtonMaterialDynamic->SetVectorParameterValue(
        TEXT("EmissiveColor"),
        bPressed ? ActiveColor : InactiveColor);

    // Push button in when pressed
    FVector Offset = bPressed
        ? FVector(6.f, 0.f, 0.f)   // pressed in
        : FVector(12.f, 0.f, 0.f); // default out
    ButtonMesh->SetRelativeLocation(Offset);
}
