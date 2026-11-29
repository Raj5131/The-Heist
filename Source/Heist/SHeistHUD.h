#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class AHeistPlayerController;
class SHeistLoadingScreen;
class SVerticalBox;
struct FHeistMissionDef;
struct FHeistChapterDef;

/**
 * In-game HUD: objective box (top left), cash (top right), controls panel (right,
 * toggled with H), interaction prompt, conversation box, toasts, the mission-passed
 * banner and the world's loading cover. Reads everything live from the controller.
 */
class SHeistHUD : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistHUD) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AHeistPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	void ShowToast(const FText& Title, const FText& Body);
	/** Someone speaking out loud (subtitle at the bottom). */
	void ShowSpeech(const FText& Speaker, const FText& Line);
	/** The car you just got into, bottom right (maker small, model large), then it fades. */
	void ShowVehicleName(const FText& Make, const FText& Model);
	void ShowMissionPassed(const FHeistMissionDef& Mission);
	void ShowChapterComplete(const FHeistChapterDef& Chapter);
	/** The ending card: full screen, after the last mission (fades in after a short beat). */
	void ShowEnding(const struct FHeistEnding& Ending);
	void HideEnding();
	static constexpr float EndingDelay = 2.5f;
	float GetLoadingDisplayed() const;

	/** Key / action pairs shown in the controls panel (also used by the pause menu). */
	static const TArray<TPair<FText, FText>>& ControlList();

private:
	TSharedRef<SWidget> MakeObjectiveBox();
	TSharedRef<SWidget> MakeControlsPanel();
	TSharedRef<SWidget> MakePrompt();
	TSharedRef<SWidget> MakeDialogue();
	TSharedRef<SWidget> MakeToast();
	TSharedRef<SWidget> MakeMissionPassed();
	TSharedRef<SWidget> MakeSubtitle();
	TSharedRef<SWidget> MakeAdminBar();
	TSharedRef<SWidget> MakeSpeedometer();
	TSharedRef<SWidget> MakeEnding();
	TSharedRef<SWidget> MakeSafeDial();

	FText ObjectiveTitle() const;
	FText ObjectiveLine() const;
	FText ObjectiveHelp() const;
	bool InGame() const;
	/** In the world with no menu open (a cut-away still counts: the conversation shows over it). */
	bool InWorld() const;

	TWeakObjectPtr<AHeistPlayerController> Owner;
	TSharedPtr<SHeistLoadingScreen> LoadingCover;
	TSharedPtr<SVerticalBox> ChoiceBox;
	int32 ChoiceCount = -1;

	struct FToast { FText Title; FText Body; };
	TArray<FToast> Toasts;
	float ToastTime = 0.f;
	FText PassedTitle;
	FText PassedHeading;
	FText PendingChapterHeading;
	FText PendingChapterTitle;
	float PassedTime = -1.f;
	float CoverFade = 0.f;
	float Time = 0.f;
	float ObjectiveFlash = 0.f;
	FText SubtitleText;
	float SubtitleTime = 100.f;
	FString LastArea;
	float AreaShownTime = 100.f;
	FString LastObjective;
	FText VehicleMake;
	FText VehicleModel;
	float VehicleNameTime = 100.f;
	FText EndingTitle;
	FText EndingSubtitle;
	FText EndingBody;
	float EndingTime = -1.f;
};
