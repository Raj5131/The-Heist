#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/CoreStyle.h"

/**
 * One visual language for every screen: near-black glass panels, bone-white type,
 * a cool steel accent and no gold. Shared by the front end, the HUD and the menus.
 */
namespace HeistStyle
{
	inline const FLinearColor Bone(0.95f, 0.93f, 0.89f, 1.f);
	inline const FLinearColor Mist(0.70f, 0.74f, 0.78f, 1.f);
	inline const FLinearColor Dim(0.46f, 0.50f, 0.55f, 1.f);
	inline const FLinearColor Ink(0.01f, 0.012f, 0.016f, 1.f);
	/** Cool steel-blue accent for selection and progress. */
	inline const FLinearColor Steel(0.52f, 0.68f, 0.82f, 1.f);
	inline const FLinearColor Good(0.46f, 0.80f, 0.58f, 1.f);
	inline const FLinearColor Alert(0.92f, 0.36f, 0.32f, 1.f);

	inline FSlateFontInfo Font(const char* Face, int32 Size, int32 Spacing = 0)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(Face, Size);
		Info.LetterSpacing = Spacing;
		return Info;
	}

	/** Dark glass panel with a faint bone outline. */
	inline FSlateRoundedBoxBrush Panel(float Opacity = 0.72f, float OutlineOpacity = 0.14f, float Radius = 4.f)
	{
		return FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.01f, 0.014f, Opacity), Radius, Bone.CopyWithNewOpacity(OutlineOpacity), 1.f);
	}

	inline const FSlateBrush* White() { return FCoreStyle::Get().GetBrush("GenericWhiteBox"); }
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
