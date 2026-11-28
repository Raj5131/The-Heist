#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class AHeistPlayerController;

/**
 * Admin garage (B, dev builds only): every car in the collection as a card, grouped by class.
 * Picking one spawns it on the road in front of Eli (and lands him by its door if he was flying).
 */
class SHeistCarPicker : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistCarPicker) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AHeistPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedRef<SWidget> MakeCard(FName ModelId);
	TWeakObjectPtr<AHeistPlayerController> Owner;
};
