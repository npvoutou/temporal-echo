#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TemporalUtils.generated.h"

// ============================================================
// TemporalEcho — Global Constants
//
// Centralized defaults for colors, distances, and timing
// used across all Temporal props and the HUD.
//
// Props (TemporalButton, TemporalSwitch) expose these as
// EditAnywhere UPROPERTY fields so designers can override
// per-instance in the editor, but their default values
// come from here, so the whole game looks consistent.
//
// TO CHANGE A GLOBAL DEFAULT: edit the value here, then
// recompile. All props that haven't been manually overridden
// in the editor will pick up the new default automatically.
// ============================================================

namespace TemporalDefaults
{
    // --- Prop colors ---

    /** Active/pressed state — green by default. */
    inline constexpr FLinearColor ActiveColor  = FLinearColor(0.f, 1.f, 0.2f, 1.f);

    /** Inactive/unpressed state — dark red by default. */
    inline constexpr FLinearColor InactiveColor = FLinearColor(0.6f, 0.f, 0.f, 1.f); // or maybe FLinearColor(0.8f, 0.1f, 0.1f, 1.f);
    
    /** TimelineOwned TemporalType props - purple by default. */
    inline constexpr FLinearColor TimelineOwnedColor = FLinearColor(0.6f, 0.f, 1.f, 1.f);

    // --- Interaction distances (cm) ---

    /** How far in front of the player/echo the grab sphere sweep reaches. */
    inline constexpr float GrabRange = 200.f;

    /** How far in front of the player/echo the interact sphere sweep reaches. */
    inline constexpr float InteractRange = 150.f;

    /** Radius of the grab sphere sweep. */
    inline constexpr float GrabSphereRadius = 50.f;

    /** Radius of the interact sphere sweep. */
    inline constexpr float InteractSphereRadius = 60.f;

    /** Height offset when holding a grabbed object above the character. */
    inline constexpr float GrabHoldHeight = 80.f;

    /** Horizontal distance in front of character when holding a grabbed object. */
    inline constexpr float GrabHoldDistance = 120.f;

    // --- Throw ---

    /** Default throw strength impulse magnitude. */
    inline constexpr float ThrowStrength = 1200.f;

    // --- Echo visuals ---

    /** How long the echo dissolve-out animation takes (seconds). */
    inline constexpr float EchoDissolveDuration = 1.5f;

    // --- HUD ---

    /** Timer bar color when loop is under 60% full. */
    inline constexpr FLinearColor HUDTimerSafeColor    = FLinearColor(0.2f, 0.8f, 1.0f, 1.f);

    /** Timer bar color when loop is over 70% full. */
    inline constexpr FLinearColor HUDTimerWarningColor = FLinearColor(1.0f, 0.4f, 0.0f, 1.f);

    /** Color of a filled echo slot in the HUD. */
    inline constexpr FLinearColor HUDEchoSlotActive   = FLinearColor(0.0f, 0.8f, 1.0f, 1.f);

    /** Color of an empty echo slot in the HUD. */
    inline constexpr FLinearColor HUDEchoSlotEmpty    = FLinearColor(0.15f, 0.15f, 0.15f, 1.f);
}

// ============================================================
// UTemporalUtils — Blueprint-accessible utility functions
// ============================================================

UCLASS()
class TEMPORALECHO_API UTemporalUtils : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:

    /**
     * Returns "Echo" if Activator is an AEchoCharacter, otherwise "Player".
     * Used for logging which type of character activated a temporal object.
     */
    UFUNCTION(BlueprintPure, Category = "Temporal|Utils")
    static FString GetActivatorType(AActor* Activator);
};
