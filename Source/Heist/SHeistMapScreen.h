#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class AHeistPlayerController;
class SHeistMapView;
class SVerticalBox;

/**
 * The pause map: a frosted-glass panel in the middle of the screen (the game stays visible around it)
 * with the city map, a legend you can click to jump to places, and the controls in one line.
 * M or Esc closes it.
 */
class SHeistMapScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistMapScreen) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AHeistPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	TSharedPtr<SHeistMapView> GetView() const { return View; }

private:
	void RebuildLegend();

	TWeakObjectPtr<AHeistPlayerController> Owner;
	TSharedPtr<SHeistMapView> View;
	TSharedPtr<SVerticalBox> Legend;
	float Time = 0.f;
	float LegendAge = 0.f;
	FString LegendKey;
};
