#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/TemporalUtils.h"
#include "TemporalHUD.generated.h"

class UProgressBar;
class UTextBlock;
class UImage;
class UHorizontalBox;
class UTimelineManagerSubsystem;
class ATemporalPlayerCharacter;

// ============================================================
// UTemporalHUD
//
// In-game HUD for the Temporal Echo system.
// Create a Blueprint subclass (WBP_TemporalHUD) and bind
// the UPROPERTY widget variables to your UMG elements.
// Add WBP_TemporalHUD to your GameMode or HUD class.
//
// DISPLAYS:
//   - Loop timer progress bar (safe/warning color shift)
//   - Loop time text ("12.4s")
//   - Echo slots: N circles, filled = active echo, empty = slot free
//   - Rewind hint / Echo Limit Reached message
//
// UMG SETUP GUIDE:
//   LoopTimerBar     → ProgressBar widget      (required)
//   LoopTimerText    → TextBlock widget         (optional)
//   EchoSlotsBox     → HorizontalBox widget     (required for slots)
//     └─ 5x Image children named EchoSlot_0 … EchoSlot_4  (see below)
//   EchoCountText    → TextBlock widget         (optional, fallback counter)
//   EchoLimitText    → TextBlock widget         (optional, limit warning)
//   RewindHintText   → TextBlock widget         (optional, key prompt)
//
// ECHO SLOT IMAGES SETUP:
//   Inside EchoSlotsBox add 5 Image widgets.
//   Name them exactly: EchoSlot_0, EchoSlot_1, … EchoSlot_4
//   Suggested size: 24x24px each, 6px padding between.
//   They don't need textures — we tint them via SetColorAndOpacity().
//   Use a solid white circle texture (or the default white square)
//   for the cleanest tinting result.
// ============================================================

UCLASS(Abstract, DisplayName="Temporal HUD Widget")
class TEMPORALECHO_API UTemporalHUD : public UUserWidget
{
    GENERATED_BODY()

public:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    // -------------------------------------------------------
    // Required widget bindings — create these in UMG designer
    // -------------------------------------------------------

    /** Progress bar showing how full the current loop timer is. */
    UPROPERTY(meta=(BindWidget))
    UProgressBar* LoopTimerBar;

    /**
     * Container for the 5 echo slot images.
     * Add 5 Image children named EchoSlot_0 … EchoSlot_4 inside it.
     * Required for visual echo slots.
     */
    UPROPERTY(meta=(BindWidget))
    UHorizontalBox* EchoSlotsBox;

    // -------------------------------------------------------
    // Optional widget bindings
    // -------------------------------------------------------

    /** Text showing current loop time, e.g., "12.4s". */
    UPROPERTY(meta=(BindWidgetOptional))
    UTextBlock* LoopTimerText;

    /**
     * Fallback text showing active echo count, e.g., "Echoes: 2 / 5".
     * Shown alongside or instead of slots if you prefer text.
     */
    UPROPERTY(meta=(BindWidgetOptional))
    UTextBlock* EchoCountText;

    /** Shown when the player cannot rewind (echo limit is reached). */
    UPROPERTY(meta=(BindWidgetOptional))
    UTextBlock* EchoLimitText;

    /** Displays the Rewind key hint or the limit warning text. */
    UPROPERTY(meta=(BindWidgetOptional))
    UTextBlock* RewindHintText;

    // -------------------------------------------------------
    // Settings
    // -------------------------------------------------------

    /** Max loop time used to calculate timer bar fill (should match InputRecorder setting). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|HUD")
    float MaxLoopTime = 30.f;

    /** Color of the timer bar when safe (< 60% full). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|HUD")
    FLinearColor TimerSafeColor = TemporalDefaults::HUDTimerSafeColor;

    /** Color of the timer bar when nearly full (> 70%) — warns player to rewind. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|HUD")
    FLinearColor TimerWarningColor = TemporalDefaults::HUDTimerWarningColor;

    /** Color of a filled echo slot (active echo exists). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|HUD")
    FLinearColor EchoSlotActiveColor = TemporalDefaults::HUDEchoSlotActive;

    /** Color of an empty echo slot (no echo in this slot yet). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temporal|HUD")
    FLinearColor EchoSlotEmptyColor = TemporalDefaults::HUDEchoSlotEmpty;

private:
    UPROPERTY()
    UTimelineManagerSubsystem* TimelineManager = nullptr;

    UPROPERTY()
    ATemporalPlayerCharacter* PlayerCharacter = nullptr;

    // Cached references to the 5 slot images, populated on NativeConstruct
    UPROPERTY()
    TArray<UImage*> EchoSlotImages;

    // Last known echo count — used to avoid redundant slot updates every tick
    int32 CachedEchoCount = -1;

    void RefreshTimerBar(float LoopTime) const;
    void RefreshEchoSlots(int32 ActiveEchoes, int32 MaxEchoes);
    void RefreshRewindHint(bool bCanRewind) const;
    void BuildEchoSlotCache();
};
