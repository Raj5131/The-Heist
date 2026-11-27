#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/CoreStyle.h"

/**
 * One visual language for every screen. Four colours and nothing else:
 *   black glass panels, white type, turquoise for what is selected or yours (progress,
 *   objectives, the mission title), deep red for warnings and anything you cannot undo.
 * Square-cornered boxes, no outlines, no gradients; motion is short and eased.
 */
namespace HeistStyle
{
	inline const FLinearColor Black = FLinearColor::FromSRGBColor(FColor(8, 9, 10));
	inline const FLinearColor White = FLinearColor::FromSRGBColor(FColor(246, 246, 244));
	inline const FLinearColor Turquoise = FLinearColor::FromSRGBColor(FColor(25, 199, 181));
	inline const FLinearColor DeepRed = FLinearColor::FromSRGBColor(FColor(163, 18, 31));
	inline const FLinearColor Grey = FLinearColor::FromSRGBColor(FColor(168, 171, 172));
	inline const FLinearColor DarkGrey = FLinearColor::FromSRGBColor(FColor(104, 107, 109));

	// Names the screens already use, mapped onto the palette.
	inline const FLinearColor Bone = White;
	inline const FLinearColor Mist = Grey;
	inline const FLinearColor Dim = DarkGrey;
	inline const FLinearColor Ink = Black;
	inline const FLinearColor Steel = Turquoise;
	inline const FLinearColor Good = Turquoise;
	inline const FLinearColor Alert = DeepRed;

	inline FSlateFontInfo Font(const char* Face, int32 Size, int32 Spacing = 0)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(Face, Size);
		Info.LetterSpacing = Spacing;
		return Info;
	}

	/** Black glass box, square corners, no outline (the arguments are kept for older call sites). */
	inline FSlateRoundedBoxBrush Panel(float Opacity = 0.78f, float OutlineOpacity = 0.f, float Radius = 0.f)
	{
		return FSlateRoundedBoxBrush(Black.CopyWithNewOpacity(Opacity), 0.f, White.CopyWithNewOpacity(OutlineOpacity), OutlineOpacity > 0.f ? 1.f : 0.f);
	}

	/** Thousands separators: 6400 -> "6,400". */
	inline FString FormatMoney(int32 Amount)
	{
		return FString::Printf(TEXT("$%s"), *FText::AsNumber(Amount).ToString());
	}

	inline const FSlateBrush* Solid() { return FCoreStyle::Get().GetBrush("GenericWhiteBox"); }
	inline const FSlateBrush* None() { return FCoreStyle::Get().GetBrush("NoBorder"); }

	inline float EaseOutCubic(float T) { T = FMath::Clamp(T, 0.f, 1.f); return 1.f - FMath::Pow(1.f - T, 3.f); }
	inline float EaseOutBack(float T)
	{
		const float C1 = 1.70158f, C3 = C1 + 1.f;
		return 1.f + C3 * FMath::Pow(T - 1.f, 3.f) + C1 * FMath::Pow(T - 1.f, 2.f);
	}

	/** "1h 04m" style play time. */
	inline FString FormatPlayTime(float Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::FloorToInt(Seconds / 60.f));
		return Total >= 60 ? FString::Printf(TEXT("%dh %02dm"), Total / 60, Total % 60) : FString::Printf(TEXT("%dm"), Total);
	}
}
