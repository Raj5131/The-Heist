#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class AHeistPlayerController;
class SBox;

/**
 * Journal (J): the current or next mission with the NEXT MISSION button, the
 * Storyline / Free Roam switch, the mission list and the places discovered so far.
 */
class SHeistJournal : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistJournal) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AHeistPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }

	void Rebuild();

private:
	TSharedRef<SWidget> MakeStoryColumn();
	TSharedRef<SWidget> MakeMissionList();
	TSharedRef<SWidget> MakePlaces();

	TWeakObjectPtr<AHeistPlayerController> Owner;
	TSharedPtr<SBox> Host;
};
