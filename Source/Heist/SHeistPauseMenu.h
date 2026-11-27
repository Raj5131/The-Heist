#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class AHeistPlayerController;
class SBox;

namespace HeistMenu
{
	/** Large left-aligned menu entry: zooms and gains a bone bar on hover. */
	TSharedRef<SWidget> MakeEntry(const FText& Label, TFunction<void()> OnClick, TAttribute<bool> Enabled = true, int32 FontSize = 22);
	/** A button with no visuals of its own (rows draw their own). */
	const FButtonStyle& InvisibleButton();
	/** Small outlined button used for dialogs and steppers. */
	TSharedRef<SWidget> MakeSmallButton(const FText& Label, TFunction<void()> OnClick, TAttribute<bool> Enabled = true, float Width = 0.f);
}

/** Pause menu: Resume, Save Game, Settings, Controls, Return to Main Menu. */
class SHeistPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistPauseMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AHeistPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	/** Dev check only: open the Settings page (or the HIGH confirmation) directly. */
	void DevShowSettings(bool bConfirmHigh) { ShowPage(bConfirmHigh ? EPage::ConfirmHigh : EPage::Settings); }

private:
	enum class EPage : uint8 { Main, Settings, Controls, ConfirmQuit, ConfirmHigh };
	void ShowPage(EPage NewPage);
	TSharedRef<SWidget> MakeMain();
	TSharedRef<SWidget> MakeSettings();
	TSharedRef<SWidget> MakeControls();
	TSharedRef<SWidget> MakeConfirmQuit();
	TSharedRef<SWidget> MakeConfirmHigh();
	TSharedRef<SWidget> MakeStatus();

	TWeakObjectPtr<AHeistPlayerController> Owner;
	TSharedPtr<SBox> PageHost;
	EPage Page = EPage::Main;
	float Time = 0.f;
	float LastSaveTime = -100.f;
	bool bLastSaveOk = false;
};
