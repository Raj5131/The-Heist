#include "SHeistMainPanel.h"
#include "Containers/Ticker.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

namespace HeistUI
{
	static const FLinearColor Gold(0.92f, 0.76f, 0.30f, 1.f);
	static const FLinearColor Dim(0.65f, 0.65f, 0.70f, 1.f);
	static const FLinearColor Warn(0.95f, 0.35f, 0.30f, 1.f);
	static const FLinearColor Good(0.45f, 0.85f, 0.50f, 1.f);
	static const FLinearColor Bright(0.95f, 0.95f, 0.97f, 1.f);

	static FString Bar(int32 Value)
	{
		const int32 Filled = FMath::Clamp(Value / 10, 0, 10);
		return FString::Printf(TEXT("[%s%s]"), *FString::ChrN(Filled, TEXT('#')), *FString::ChrN(10 - Filled, TEXT('-')));
	}
}

void SHeistMainPanel::Construct(const FArguments& InArgs)
{
	Campaign = InArgs._Campaign;

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		// The museum remains subtly visible behind the planning interface.
		.BorderBackgroundColor(FLinearColor(0.03f, 0.03f, 0.05f, 0.88f))
		.Padding(20.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
			[
				MakeText(TEXT("THE HEIST"), 32, HeistUI::Gold, true)
			]
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(0.30f).Padding(0.f, 0.f, 14.f, 0.f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot() [ SAssignNew(StatusBox, SVerticalBox) ]
					+ SScrollBox::Slot().Padding(0.f, 16.f, 0.f, 0.f) [ SAssignNew(TeamBox, SVerticalBox) ]
				]
				+ SHorizontalBox::Slot().FillWidth(0.30f).Padding(0.f, 0.f, 14.f, 0.f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot() [ SAssignNew(ActionsBox, SVerticalBox) ]
				]
				+ SHorizontalBox::Slot().FillWidth(0.40f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot() [ SAssignNew(DecisionBox, SVerticalBox) ]
					+ SScrollBox::Slot().Padding(0.f, 16.f, 0.f, 0.f) [ SAssignNew(LogBox, SVerticalBox) ]
				]
			]
		]
	];

	Refresh();
}

TSharedRef<SWidget> SHeistMainPanel::MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold)
{
	return SNew(STextBlock)
		.Text(FText::FromString(Text))
		.Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size))
		.ColorAndOpacity(Color)
		.AutoWrapText(true);
}

TSharedRef<SWidget> SHeistMainPanel::MakeButton(const FString& Label, bool bEnabled, TFunction<void()> OnClick)
{
	return SNew(SButton)
		.IsEnabled(bEnabled)
		.ContentPadding(FMargin(8.f, 6.f))
		.OnClicked_Lambda([this, OnClick]()
		{
			OnClick();
			RequestRefresh();
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text(FText::FromString(Label))
			.AutoWrapText(true)
			.Justification(ETextJustify::Center)
		];
}

void SHeistMainPanel::AddRow(const TSharedPtr<SVerticalBox>& Box, const TSharedRef<SWidget>& Widget, float PadBottom)
{
	Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, PadBottom)
	[
		Widget
	];
}

void SHeistMainPanel::RequestRefresh()
{
	// Deferred one tick so we never rebuild a button while it is still handling its own click.
	TWeakPtr<SHeistMainPanel> WeakThis = SharedThis(this);
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
	{
		if (TSharedPtr<SHeistMainPanel> Pinned = WeakThis.Pin())
		{
			Pinned->Refresh();
		}
		return false;
	}), 0.f);
}

void SHeistMainPanel::Refresh()
{
	const UHeistCampaignSubsystem* C = Campaign.Get();
	if (!C || !StatusBox.IsValid()) { return; }

	StatusBox->ClearChildren();
	TeamBox->ClearChildren();
	ActionsBox->ClearChildren();
	DecisionBox->ClearChildren();
	LogBox->ClearChildren();

	BuildStatus(*C);
	BuildTeam(*C);
	BuildActions(*C);
	BuildDecision(*C);
	BuildLog(*C);
}

void SHeistMainPanel::BuildStatus(const UHeistCampaignSubsystem& C)
{
	using namespace HeistUI;

	AddRow(StatusBox, MakeText(TEXT("STATUS"), 16, Gold, true), 4.f);
	AddRow(StatusBox, MakeText(FString::Printf(TEXT("Day %d     Money: $%d"), C.Day, C.Money), 15, Bright), 2.f);
	AddRow(StatusBox, MakeText(FString::Printf(TEXT("Heat  %s %d"), *Bar(C.Heat), C.Heat), 15, C.Heat >= 60 ? Warn : Bright), 2.f);
	AddRow(StatusBox, MakeText(FString::Printf(TEXT("Plan  %s %d"), *Bar(C.PlanQuality), C.PlanQuality), 15, Bright), 2.f);
	AddRow(StatusBox, MakeText(FString::Printf(TEXT("Estimated success: %d%%"), FMath::RoundToInt(C.ComputeSuccessChance(false) * 100.f)), 15, Gold), 8.f);

	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 4.f, 0.f)
		[
			MakeButton(TEXT("Save A"), true, [this]() { if (UHeistCampaignSubsystem* S = Campaign.Get()) { S->SaveCampaignToSlot(0); } })
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 4.f, 0.f)
		[
			MakeButton(TEXT("Save B"), true, [this]() { if (UHeistCampaignSubsystem* S = Campaign.Get()) { S->SaveCampaignToSlot(1); } })
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			MakeButton(TEXT("Load A"), C.HasSaveSlot(0), [this]() { if (UHeistCampaignSubsystem* S = Campaign.Get()) { S->LoadCampaignFromSlot(0); } })
		];
	AddRow(StatusBox, Row, 0.f);
	AddRow(StatusBox, MakeButton(TEXT("Load B"), C.HasSaveSlot(1), [this]() { if (UHeistCampaignSubsystem* S = Campaign.Get()) { S->LoadCampaignFromSlot(1); } }), 0.f);
}

void SHeistMainPanel::BuildTeam(const UHeistCampaignSubsystem& C)
{
	using namespace HeistUI;

	AddRow(TeamBox, MakeText(TEXT("YOUR CREW"), 16, Gold, true), 4.f);

	for (const FName& Id : C.GetRosterOrder())
	{
		const FHeistMemberState* S = C.FindState(Id);
		const FHeistMemberRow* R = C.FindRow(Id);
		if (!S || !R || !S->bRecruited) { continue; }

		AddRow(TeamBox, MakeText(FString::Printf(TEXT("%s  (%s, skill %d)"), *R->DisplayName.ToString(), HeistRoleName(R->Role), R->Skill), 15, Bright, true), 0.f);
		AddRow(TeamBox, MakeText(FString::Printf(TEXT("Trust %s %d"), *Bar(S->Trust), S->Trust), 13, Dim), 0.f);

		FString Motives = FString::Printf(TEXT("Says they want: %s.  Truly wants: %s"),
			HeistMotiveName(R->PublicMotive),
			S->bSecretRevealed ? HeistMotiveName(R->SecretMotive) : TEXT("???"));
		AddRow(TeamBox, MakeText(Motives, 13, Dim), 0.f);

		// Relationship summary: who they clash with and who they are close to.
		FString Tension, Close;
		for (const TPair<FName, int32>& Rap : S->Rapport)
		{
			const FHeistMemberRow* Other = C.FindRow(Rap.Key);
			const FHeistMemberState* OtherState = C.FindState(Rap.Key);
			if (!Other || !OtherState || !OtherState->bRecruited) { continue; }
			if (Rap.Value <= 35) { Tension += FString::Printf(TEXT("%s "), *Other->DisplayName.ToString().Left(Other->DisplayName.ToString().Find(TEXT(" ")))); }
			if (Rap.Value >= 65) { Close += FString::Printf(TEXT("%s "), *Other->DisplayName.ToString().Left(Other->DisplayName.ToString().Find(TEXT(" ")))); }
		}
		if (!Tension.IsEmpty()) { AddRow(TeamBox, MakeText(TEXT("Tension with: ") + Tension, 13, Warn), 0.f); }
		if (!Close.IsEmpty())   { AddRow(TeamBox, MakeText(TEXT("Close to: ") + Close, 13, Good), 0.f); }

		if (S->bBetrayalKnown && S->bBetrayer)
		{
			AddRow(TeamBox, MakeText(TEXT("COMPROMISED. They have turned on you."), 13, Warn, true), 0.f);
		}
		else if (S->bBetrayalKnown)
		{
			AddRow(TeamBox, MakeText(TEXT("Checked: loyal for now."), 13, Good), 0.f);
		}
		AddRow(TeamBox, SNew(SBox).HeightOverride(10.f), 0.f);
	}
}

void SHeistMainPanel::BuildActions(const UHeistCampaignSubsystem& C)
{
	using namespace HeistUI;
	const bool bOpen = !C.bHeistResolved;

	// Recruit
	AddRow(ActionsBox, MakeText(TEXT("RECRUIT"), 16, Gold, true), 4.f);
	bool bAnyRecruitable = false;
	for (const FName& Id : C.GetRosterOrder())
	{
		const FHeistMemberState* S = C.FindState(Id);
		const FHeistMemberRow* R = C.FindRow(Id);
		if (!S || !R || S->bRecruited) { continue; }
		bAnyRecruitable = true;
		AddRow(ActionsBox, MakeText(FString::Printf(TEXT("%s: %s, skill %d. Says they want: %s."),
			*R->DisplayName.ToString(), HeistRoleName(R->Role), R->Skill, HeistMotiveName(R->PublicMotive)), 13, Dim), 2.f);
		const FName MemberId = Id;
		AddRow(ActionsBox, MakeButton(FString::Printf(TEXT("Recruit  ($%d)"), R->Cost), bOpen && C.Money >= R->Cost,
			[this, MemberId]() { if (UHeistCampaignSubsystem* Sys = Campaign.Get()) { Sys->RecruitMember(MemberId); } }), 8.f);
	}
	if (!bAnyRecruitable) { AddRow(ActionsBox, MakeText(TEXT("Everyone is on the crew."), 13, Dim), 8.f); }

	// Scout
	AddRow(ActionsBox, MakeText(TEXT("SCOUT THE MUSEUM"), 16, Gold, true), 4.f);
	for (const FHeistLocation& Loc : C.GetLocations())
	{
		if (C.IsScouted(Loc.Id))
		{
			AddRow(ActionsBox, MakeText(FString::Printf(TEXT("Scouted: %s"), *Loc.Name.ToString()), 13, Good), 4.f);
			continue;
		}
		AddRow(ActionsBox, MakeText(Loc.Description.ToString(), 13, Dim), 2.f);
		const FName LocId = Loc.Id;
		AddRow(ActionsBox, MakeButton(FString::Printf(TEXT("Scout: %s  ($%d)"), *Loc.Name.ToString(), Loc.ScoutCost), bOpen && C.Money >= Loc.ScoutCost,
			[this, LocId]() { if (UHeistCampaignSubsystem* Sys = Campaign.Get()) { Sys->ScoutLocation(LocId); } }), 8.f);
	}

	// Investigate
	AddRow(ActionsBox, MakeText(TEXT("INVESTIGATE A CREW MEMBER"), 16, Gold, true), 4.f);
	AddRow(ActionsBox, MakeText(TEXT("Reveals their real motive and whether they have turned on you."), 13, Dim), 2.f);
	for (const FName& Id : C.GetRosterOrder())
	{
		const FHeistMemberState* S = C.FindState(Id);
		const FHeistMemberRow* R = C.FindRow(Id);
		if (!S || !R || !S->bRecruited || (S->bSecretRevealed && S->bBetrayalKnown)) { continue; }
		const FName MemberId = Id;
		AddRow(ActionsBox, MakeButton(FString::Printf(TEXT("Investigate %s  ($%d)"), *R->DisplayName.ToString(), UHeistCampaignSubsystem::InvestigateCost),
			bOpen && C.Money >= UHeistCampaignSubsystem::InvestigateCost,
			[this, MemberId]() { if (UHeistCampaignSubsystem* Sys = Campaign.Get()) { Sys->InvestigateMember(MemberId); } }), 6.f);
	}
}

void SHeistMainPanel::BuildDecision(const UHeistCampaignSubsystem& C)
{
	using namespace HeistUI;

	if (C.bHeistResolved)
	{
		AddRow(DecisionBox, MakeText(C.Outcome.Title, 26, C.Outcome.bSuccess ? Good : Warn, true), 8.f);
		AddRow(DecisionBox, MakeText(C.Outcome.Body, 15, Bright), 12.f);
		AddRow(DecisionBox, MakeButton(TEXT("Start a new game"), true,
			[this]() { if (UHeistCampaignSubsystem* Sys = Campaign.Get()) { Sys->StartNewCampaign(); } }), 0.f);
		return;
	}

	if (C.bHeistInProgress)
	{
		static const TCHAR* Titles[] = { TEXT("INFILTRATION"), TEXT("VAULT BREACH"), TEXT("THE GETAWAY") };
		static const TCHAR* Prompts[] = {
			TEXT("The gallery lasers sweep across the marble. Kenji has a six-second camera loop; Alex can force the service door now."),
			TEXT("Dominic is on the lock. A sensor begins to wake behind the inner vault door."),
			TEXT("The Crown is free. Police traffic is closing around the museum district.")
		};
		const int32 Step = FMath::Clamp(C.ExecutionStep, 0, 2);
		AddRow(DecisionBox, MakeText(FString::Printf(TEXT("OPERATION LIVE  //  %s"), Titles[Step]), 20, Warn, true), 6.f);
		AddRow(DecisionBox, MakeText(Prompts[Step], 15, Bright), 12.f);
		AddRow(DecisionBox, MakeButton(TEXT("TAKE THE QUIET ROUTE  —  safer, slower"), true,
			[this]() { if (UHeistCampaignSubsystem* Sys = Campaign.Get()) { Sys->ChooseExecutionApproach(0); } }), 7.f);
		AddRow(DecisionBox, MakeButton(TEXT("MOVE FAST  —  stronger payoff, more heat"), true,
			[this]() { if (UHeistCampaignSubsystem* Sys = Campaign.Get()) { Sys->ChooseExecutionApproach(1); } }), 0.f);
		return;
	}

	if (const FHeistDecisionRow* D = C.GetCurrentDecision())
	{
		AddRow(DecisionBox, MakeText(FString::Printf(TEXT("DECISION %d OF %d: %s"), C.DecisionIndex + 1, C.GetNumDecisions(), *D->Title.ToString()), 16, Gold, true), 4.f);
		AddRow(DecisionBox, MakeText(D->Prompt.ToString(), 15, Bright), 10.f);
		for (int32 i = 0; i < D->Choices.Num(); ++i)
		{
			const FHeistChoice& Choice = D->Choices[i];
			FString Label = Choice.Label.ToString();
			if (Choice.MoneyCost > 0) { Label += FString::Printf(TEXT("  ($%d)"), Choice.MoneyCost); }
			AddRow(DecisionBox, MakeButton(Label, C.Money >= Choice.MoneyCost,
				[this, i]() { if (UHeistCampaignSubsystem* Sys = Campaign.Get()) { Sys->ChooseOption(i); } }), 6.f);
		}
		return;
	}

	AddRow(DecisionBox, MakeText(TEXT("THE PLAN IS SET"), 16, Gold, true), 4.f);
	AddRow(DecisionBox, MakeText(TEXT("Every decision has been made. Recruit, scout, and investigate until you are ready. Then go."), 15, Bright), 8.f);
	if (C.GetTeamSize() < UHeistCampaignSubsystem::MinTeamSize)
	{
		AddRow(DecisionBox, MakeText(FString::Printf(TEXT("You need at least %d crew members to launch."), UHeistCampaignSubsystem::MinTeamSize), 13, Warn), 8.f);
	}
	AddRow(DecisionBox, MakeButton(TEXT("LAUNCH THE HEIST"), C.CanLaunchHeist(),
		[this]() { if (UHeistCampaignSubsystem* Sys = Campaign.Get()) { Sys->BeginHeist(); } }), 0.f);
}

void SHeistMainPanel::BuildLog(const UHeistCampaignSubsystem& C)
{
	using namespace HeistUI;

	AddRow(LogBox, MakeText(TEXT("LOG"), 16, Gold, true), 4.f);
	const TArray<FString>& Log = C.GetEventLog();
	int32 Shown = 0;
	for (int32 i = Log.Num() - 1; i >= 0 && Shown < 14; --i, ++Shown)
	{
		AddRow(LogBox, MakeText(Log[i], 13, Shown == 0 ? Bright : Dim), 4.f);
	}
}
