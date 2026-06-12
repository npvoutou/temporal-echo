#include "Core/TemporalLevelStart.h"
#include "Core/TimelineManagerSubsystem.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Texture2D.h"

ATemporalLevelStart::ATemporalLevelStart()
{
    PrimaryActorTick.bCanEverTick = false;

    // Root is a simple scene component so the actor is moveable
    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    DirectionArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("DirectionArrow"));
    DirectionArrow->SetupAttachment(Root);
    DirectionArrow->ArrowSize = 2.0f;
    DirectionArrow->ArrowColor = FColor(0, 200, 255); // Cyan — matches echo color
    DirectionArrow->bIsScreenSizeScaled = true;

    Billboard = CreateDefaultSubobject<UBillboardComponent>(TEXT("Billboard"));
    Billboard->SetupAttachment(Root);
    Billboard->SetRelativeLocation(FVector(0.f, 0.f, 80.f));

    // Only visible in editor, costs nothing at runtime
    DirectionArrow->SetHiddenInGame(true);
    Billboard->SetHiddenInGame(true);
}

void ATemporalLevelStart::BeginPlay()
{
    Super::BeginPlay();

    // Auto-register with the Timeline Manager — no Blueprint wiring needed
    UTimelineManagerSubsystem* TM =
        GetGameInstance()->GetSubsystem<UTimelineManagerSubsystem>();

    if (TM)
    {
        TM->RegisterLevelStart(GetActorTransform());
        UE_LOG(LogTemp, Log,
            TEXT("[TemporalLevelStart] Registered at %s facing %s"),
            *GetActorLocation().ToString(),
            *GetActorForwardVector().ToString());
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[TemporalLevelStart] Could not find TimelineManagerSubsystem!"));
    }

    // Optionally teleport the player here on game start
    if (bTeleportPlayerOnBeginPlay)
    {
        if (ACharacter* Player = Cast<ACharacter>(
            UGameplayStatics::GetPlayerCharacter(GetWorld(), 0)))
        {
            Player->SetActorLocationAndRotation(
                GetActorLocation(),
                GetActorRotation(),
                false, nullptr,
                ETeleportType::TeleportPhysics);

            if (AController* PC = Player->GetController())
            {
                PC->SetControlRotation(GetActorRotation());
            }

            UE_LOG(LogTemp, Log, TEXT("[TemporalLevelStart] Player teleported to level start."));
        }
    }
}

#if WITH_EDITOR
void ATemporalLevelStart::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    // Forces a viewport redraw when properties change in the Details panel
    MarkComponentsRenderStateDirty();
}
#endif
