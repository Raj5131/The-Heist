#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

/**
 * Full-screen loading card shared by the front end and the world: location name,
 * a line about the slot, a progress bar and a rotating tip. The front end shows it for
 * the first part of the bar, the world's loading cover finishes it while cells stream in,
 * so it reads as one continuous loading screen.
 */
class SHeistLoadingScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistLoadingScreen) : _Progress(0.f), _Opacity(1.f) {}
		/** 0-1. The bar eases toward it, so jumps never look jerky. */
		SLATE_ATTRIBUTE(float, Progress)
		SLATE_ATTRIBUTE(float, Opacity)
		SLATE_ATTRIBUTE(FText, Heading)
		SLATE_ATTRIBUTE(FText, Subheading)
		/** Bar value to start from (the world cover continues where the menu stopped). */
		SLATE_ARGUMENT(float, StartProgress)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	float GetDisplayedProgress() const { return Shown; }

	static constexpr float BarWidth = 640.f;

private:
	FText CurrentTip() const;

	TAttribute<float> Progress;
	TAttribute<float> Opacity;
	float Shown = 0.f;
	float Time = 0.f;
};
