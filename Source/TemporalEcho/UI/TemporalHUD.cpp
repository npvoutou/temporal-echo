#include "UI/TemporalHUD.h"
#include "Core/TimelineManagerSubsystem.h"
#include "Characters/TemporalPlayerCharacter.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Kismet/GameplayStatics.h"

// NativeConstruct — runs once when the widget is added to viewport
void UTemporalHUD::NativeConstruct()
{
    Super::NativeConstruct();

    TimelineManager = GetGameInstance()->GetSubsystem<UTimelineManagerSubsystem>();
    PlayerCharacter = Cast<ATemporalPlayerCharacter>(
        UGameplayStatics::GetPlayerCharacter(GetWorld(), 0));

    // Hide optional widgets that only show contextually
    if (EchoLimitText) EchoLimitText->SetVisibility(ESlateVisibility::Hidden);

    // Cache references to the individual echo slot Image widgets so
    // RefreshEchoSlots() can address them by index without searching every tick
    BuildEchoSlotCache();
}

// NativeTick — polls state and refreshes HUD every frame
void UTemporalHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!TimelineManager || !PlayerCharacter) return;

    const float   LoopTime     = PlayerCharacter->GetCurrentLoopTime();
    const int32   ActiveEchoes = TimelineManager->GetActiveEchoCount();
    const int32   MaxEchoes    = TimelineManager->MaxActiveEchoes;
    const bool    bCanRewind   = TimelineManager->CanRewind();

    RefreshTimerBar(LoopTime);
    RefreshEchoSlots(ActiveEchoes, MaxEchoes);
    RefreshRewindHint(bCanRewind);
}

void UTemporalHUD::RefreshTimerBar(float LoopTime) const
{
    if (!LoopTimerBar) return;

    const float FillTime = FMath::Clamp(LoopTime / FMath::Max(MaxLoopTime, 1.f), 0.f, 1.f);
    LoopTimerBar->SetPercent(FillTime);

    // Color shifts from safe → warning as the loop fills past 60% to warn the player
    const FLinearColor BarColor = FLinearColor::LerpUsingHSV(
        TimerSafeColor, TimerWarningColor,
        FMath::Clamp((FillTime - 0.6f) / 0.4f, 0.f, 1.f));
    LoopTimerBar->SetFillColorAndOpacity(BarColor);

    if (LoopTimerText)
    {
        LoopTimerText->SetText(
            FText::FromString(FString::Printf(TEXT("%.1fs"), LoopTime)));
    }
}

/**
 * Colors each slot image: active (filled) or empty.
 * Only rebuilds when the echo count actually changes — avoids
 * redundant SetColorAndOpacity calls every single tick.
 */
void UTemporalHUD::RefreshEchoSlots(int32 ActiveEchoes, int32 MaxEchoes)
{
    // Update the optional fallback text counter regardless
    if (EchoCountText)
    {
        EchoCountText->SetText(FText::FromString(
            FString::Printf(TEXT("Echoes: %d / %d"), ActiveEchoes, MaxEchoes)));
    }

    // Show/hide the limit warning
    if (EchoLimitText)
    {
        EchoLimitText->SetVisibility(
            ActiveEchoes >= MaxEchoes ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
    }

    // Skip slot update if the echo count hasn't changed since the last tick
    if (ActiveEchoes == CachedEchoCount) return;
    CachedEchoCount = ActiveEchoes;

    // Color each slot: indices 0…(ActiveEchoes-1) are filled,
    // the rest are empty.  We iterate up to the number of slots
    // we found in the cache (which may be fewer than MaxEchoes
    // if the designer added fewer Image children).
    for (int32 i = 0; i < EchoSlotImages.Num(); i++)
    {
        if (!EchoSlotImages[i]) continue;

        const bool bFilled = (i < ActiveEchoes);
        EchoSlotImages[i]->SetColorAndOpacity(
            bFilled ? EchoSlotActiveColor : EchoSlotEmptyColor);
    }
}

void UTemporalHUD::RefreshRewindHint(bool bCanRewind) const
{
    if (!RewindHintText) return;

    if (bCanRewind)
    {
        RewindHintText->SetText(FText::FromString(TEXT("[R] Rewind")));
        RewindHintText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
    }
    else
    {
        RewindHintText->SetText(FText::FromString(TEXT("Echo Limit Reached")));
        RewindHintText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.3f, 0.3f)));
    }
    
    /*if (bCanRewind)
    {
        RewindHintText->SetText(FText::FromString(TEXT("[R] Rewind")));
    }
    else
    {
        RewindHintText->SetText(FText::FromString(""));
    }*/
}

/**
* Finds Image children named "EchoSlot_0" … "EchoSlot_4"
* inside EchoSlotsBox and caches them for fast per-tick access.
* 
* If no named images are found, we fall back to indexing all
* Image children in order — useful if the designer didn't
* name them explicitly.
 */
void UTemporalHUD::BuildEchoSlotCache()
{
    EchoSlotImages.Empty();

    if (!EchoSlotsBox) return;

    const int32 MaxSlots = TimelineManager ? TimelineManager->MaxActiveEchoes : 5;

    // First pass: try named lookup (EchoSlot_0, EchoSlot_1, ...)
    bool bFoundNamed = false;
    for (int32 i = 0; i < MaxSlots; i++)
    {
        const FString SlotName = FString::Printf(TEXT("EchoSlot_%d"), i);
        UWidget* Found = GetWidgetFromName(*SlotName);

        if (UImage* Img = Cast<UImage>(Found))
        {
            EchoSlotImages.Add(Img);
            bFoundNamed = true;
        }
        else
        {
            // Named widget not found — break out and use fallback
            break;
        }
    }

    // Fallback: collect all Image children in order
    if (!bFoundNamed)
    {
        for (int32 i = 0; i < EchoSlotsBox->GetChildrenCount(); i++)
        {
            if (UImage* Img = Cast<UImage>(EchoSlotsBox->GetChildAt(i)))
            {
                EchoSlotImages.Add(Img);
            }
        }

        if (EchoSlotImages.Num() > 0)
        {
            UE_LOG(LogTemp, Log,
                TEXT("[TemporalHUD] Found %d echo slot images by position (no named slots)."),
                EchoSlotImages.Num());
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[TemporalHUD] No echo slot Images found in EchoSlotsBox. "
                     "Add Image children named EchoSlot_0 … EchoSlot_4, or any Images in order."));
        }
    }
    else
    {
        UE_LOG(LogTemp, Log,
            TEXT("[TemporalHUD] Found %d named echo slot images."),
            EchoSlotImages.Num());
    }

    // Set all slots to empty color on startup
    for (UImage* Img : EchoSlotImages)
    {
        if (Img) Img->SetColorAndOpacity(EchoSlotEmptyColor);
    }
}
