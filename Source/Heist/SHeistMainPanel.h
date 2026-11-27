#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SBoxPanel.h"
#include "HeistCampaignSubsystem.h"

/** The whole game UI: status, crew, actions, decisions and the event log. Pure Slate, no Blueprints. */
class SHeistMainPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistMainPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UHeistCampaignSubsystem>, Campaign)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Rebuilds every section from the current campaign state. */
	void Refresh();

private:
	void RequestRefresh();

	void BuildStatus(const UHeistCampaignSubsystem& C);
	void BuildTeam(const UHeistCampaignSubsystem& C);
	void BuildActions(const UHeistCampaignSubsystem& C);
	void BuildDecision(const UHeistCampaignSubsystem& C);
	void BuildLog(const UHeistCampaignSubsystem& C);

	static TSharedRef<SWidget> MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold = false);
	TSharedRef<SWidget> MakeButton(const FString& Label, bool bEnabled, TFunction<void()> OnClick);
	static void AddRow(const TSharedPtr<SVerticalBox>& Box, const TSharedRef<SWidget>& Widget, float PadBottom);

	TWeakObjectPtr<UHeistCampaignSubsystem> Campaign;
	TSharedPtr<SVerticalBox> StatusBox;
	TSharedPtr<SVerticalBox> TeamBox;
	TSharedPtr<SVerticalBox> ActionsBox;
	TSharedPtr<SVerticalBox> DecisionBox;
	TSharedPtr<SVerticalBox> LogBox;
};
