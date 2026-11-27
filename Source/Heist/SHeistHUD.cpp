#include "SHeistHUD.h"

#include "HeistInteractable.h"
#include "HeistPlayerController.h"
#include "HeistStorySubsystem.h"
#include "HeistStyle.h"
#include "SHeistLoadingScreen.h"
#include "SHeistStartScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HeistHUD"

namespace
{
	const FSlateBrush* PanelBrush()
	{
		static FSlateRoundedBoxBrush Brush = HeistStyle::Panel(0.70f, 0.12f, 4.f);
		return &Brush;
	}
	const FSlateBrush* KeyBrush()
	{
		static FSlateRoundedBoxBrush Brush(FLinearColor(0.95f, 0.93f, 0.89f, 0.06f), 3.f, HeistStyle::Bone.CopyWithNewOpacity(0.55f), 1.f);
		return &Brush;
	}

	TSharedRef<SWidget> KeyChip(const FText& Key, int32 Size = 11)
	{
		return SNew(SBorder).BorderImage(KeyBrush()).Padding(FMargin(7.f, 2.f)).HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(Key).Font(HeistStyle::Font("Bold", Size, 60)).ColorAndOpacity(HeistStyle::Bone)
			];
	}
}

const TArray<TPair<FText, FText>>& SHeistHUD::ControlList()
{
	static const TArray<TPair<FText, FText>> List = {
		{ LOCTEXT("KMove", "W A S D"), LOCTEXT("Move", "Move") },
		{ LOCTEXT("KLook", "Mouse"), LOCTEXT("Look", "Look around") },
		{ LOCTEXT("KRun", "Shift"), LOCTEXT("Run", "Run (hold)") },
		{ LOCTEXT("KJump", "Space"), LOCTEXT("Jump", "Jump") },
		{ LOCTEXT("KCrouch", "C"), LOCTEXT("Crouch", "Crouch / stand") },
		{ LOCTEXT("KUse", "E"), LOCTEXT("Use", "Talk, open doors, use objects") },
		{ LOCTEXT("KReply", "1 - 5"), LOCTEXT("Reply", "Pick a reply in conversations") },
		{ LOCTEXT("KJournal", "J"), LOCTEXT("Journal", "Journal: missions, NEXT MISSION, mode") },
		{ LOCTEXT("KHelp", "H"), LOCTEXT("Help", "Show / hide these controls") },
		{ LOCTEXT("KPause", "Esc"), LOCTEXT("Pause", "Pause, save, settings") },
	};
	return List;
}

bool SHeistHUD::InGame() const
{
	const AHeistPlayerController* PC = Owner.Get();
	return PC && PC->IsWorldReady() && !PC->IsMenuOpen();
}

void SHeistHUD::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(36.f, 32.f)[MakeObjectiveBox()]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(36.f, 32.f)
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([this]() { return InGame() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(STextBlock).Font(HeistStyle::Font("BlackItalic", 24, 60)).ColorAndOpacity(HeistStyle::Bone).ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f))
				.Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("$%d"), Owner.IsValid() ? Owner->GetCash() : 0)); })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 2.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Bold", 11, 200)).ColorAndOpacity(HeistStyle::Mist).ShadowOffset(FVector2D(1.f, 1.f))
				.Text_Lambda([this]()
				{
					const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
					return Story ? FText::FromString(Story->GetState().AreaName.ToUpper()) : FText::GetEmpty();
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Mono", 11)).ColorAndOpacity(HeistStyle::Mist)
				.Visibility_Lambda([this]() { return Owner.IsValid() && Owner->GetSettings().bShowFps ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				.Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("%.0f FPS"), Owner.IsValid() ? Owner->GetFps() : 0.f)); })
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(36.f, 0.f)[MakeControlsPanel()]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(36.f, 30.f)
		[
			SNew(SHorizontalBox)
			.Visibility_Lambda([this]() { return InGame() && !Owner->GetSettings().bShowControls ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(LOCTEXT("H", "H"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(LOCTEXT("ShowControls", "Controls")).Font(HeistStyle::Font("Bold", 11, 120)).ColorAndOpacity(HeistStyle::Mist).ShadowOffset(FVector2D(1.f, 1.f))
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 36.f)[MakeToast()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.f, 0.f, 0.f, 180.f)[MakeMissionPassed()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 210.f)[MakePrompt()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 48.f)[MakeDialogue()]
		+ SOverlay::Slot()
		[
			SAssignNew(LoadingCover, SHeistLoadingScreen)
			.Visibility_Lambda([this]() { return CoverFade < 1.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.Heading(LOCTEXT("City", "PORT ALAMAR"))
			.Subheading_Lambda([this]()
			{
				const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
				return Story ? FText::FromString(Story->GetState().AreaName.ToUpper()) : FText::GetEmpty();
			})
			.StartProgress(SHeistStartScreen::HandOffProgress)
			.Progress_Lambda([this]() { return Owner.IsValid() ? Owner->GetLoadingProgress() : 0.f; })
			.Opacity_Lambda([this]() { return 1.f - HeistStyle::EaseOutCubic(CoverFade); })
		]
	];
}

float SHeistHUD::GetLoadingDisplayed() const
{
	return LoadingCover.IsValid() ? LoadingCover->GetDisplayedProgress() : 1.f;
}

void SHeistHUD::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	Time += InDeltaTime;
	const AHeistPlayerController* PC = Owner.Get();
	if (PC && PC->IsWorldReady()) { CoverFade = FMath::Min(1.f, CoverFade + InDeltaTime / 0.9f); }

	if (Toasts.Num() > 0)
	{
		ToastTime += InDeltaTime;
		if (ToastTime > 4.2f) { Toasts.RemoveAt(0); ToastTime = 0.f; }
	}
	if (PassedTime >= 0.f)
	{
		PassedTime += InDeltaTime;
		if (PassedTime > 7.f) { PassedTime = -1.f; }
	}
	// Flash the objective box whenever the objective changes.
	const FString Current = ObjectiveLine().ToString();
	if (Current != LastObjective) { LastObjective = Current; ObjectiveFlash = 1.f; }
	ObjectiveFlash = FMath::Max(0.f, ObjectiveFlash - InDeltaTime / 1.2f);

	// Rebuild the reply list when the choices change.
	const int32 Count = PC ? PC->GetDialogueView().Choices.Num() : 0;
	if (ChoiceBox.IsValid() && Count != ChoiceCount)
	{
		ChoiceCount = Count;
		ChoiceBox->ClearChildren();
		for (int32 i = 0; i < Count; ++i)
		{
			ChoiceBox->AddSlot().AutoHeight().Padding(0.f, 3.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(FText::AsNumber(i + 1), 12)]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text(PC->GetDialogueView().Choices[i]).Font(HeistStyle::Font("Regular", 16)).ColorAndOpacity(HeistStyle::Bone)
				]
			];
		}
	}
}

void SHeistHUD::ShowToast(const FText& Title, const FText& Body)
{
	if (Toasts.Num() == 0) { ToastTime = 0.f; }
	Toasts.Add({ Title, Body });
}

void SHeistHUD::ShowMissionPassed(const FHeistMissionDef& Mission)
{
	PassedTitle = Mission.Title;
	PassedTime = 0.f;
}

// ---------------------------------------------------------------- objective box

FText SHeistHUD::ObjectiveHeader() const
{
	const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	if (!Story) { return FText::GetEmpty(); }
	if (Story->GetPlayMode() == EHeistPlayMode::FreeRoam) { return LOCTEXT("FreeRoamHdr", "FREE ROAM"); }
	if (const FHeistMissionDef* M = Story->GetActiveMission())
	{
		return FText::Format(LOCTEXT("StoryHdr", "STORYLINE  ·  {0}"), M->Act).ToUpper();
	}
	return LOCTEXT("StoryIdle", "STORYLINE");
}

FText SHeistHUD::ObjectiveTitle() const
{
	const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	if (!Story) { return FText::GetEmpty(); }
	if (Story->GetPlayMode() == EHeistPlayMode::FreeRoam) { return LOCTEXT("Explore", "Off the clock"); }
	if (const FHeistMissionDef* M = Story->GetActiveMission()) { return M->Title; }
	if (const FHeistMissionDef* Next = Story->GetNextMission())
	{
		return FText::Format(LOCTEXT("NextTitle", "Up next: {0}"), Next->Title);
	}
	return LOCTEXT("StoryDone", "That's the story, for now");
}

FText SHeistHUD::ObjectiveLine() const
{
	const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	if (!Story) { return FText::GetEmpty(); }
	if (Story->GetPlayMode() == EHeistPlayMode::FreeRoam)
	{
		return FText::Format(LOCTEXT("FreeLine", "No jobs, no deadlines. Places you've found: {0}"), Story->GetState().DiscoveredPlaces.Num());
	}
	if (const FHeistObjectiveStep* S = Story->GetActiveStep()) { return S->Objective; }
	FText Why;
	if (Story->CanStartNextMission(&Why)) { return LOCTEXT("ReadyLine", "The next job's waiting in your Journal whenever you are."); }
	return LOCTEXT("FreeTime", "Get to know the neighborhood again.");
}

FText SHeistHUD::ObjectiveHelp() const
{
	const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	if (!Story) { return FText::GetEmpty(); }
	if (Story->GetPlayMode() == EHeistPlayMode::FreeRoam)
	{
		return LOCTEXT("FreeHelp", "The plan keeps. Pick it back up from your Journal (J) whenever you like.");
	}
	if (const FHeistObjectiveStep* S = Story->GetActiveStep()) { return S->Help; }
	FText Why;
	if (!Story->CanStartNextMission(&Why))
	{
		return FText::Format(LOCTEXT("NotReadyHelp", "Rosa: \"That truck's been sitting four years. It can sit a little longer.\"\n{0}"), Why);
	}
	return LOCTEXT("ReadyHelp", "Rosa: \"Nobody's on a clock here, mijo.\"");
}

TSharedRef<SWidget> SHeistHUD::MakeObjectiveBox()
{
	return SNew(SBox)
		.WidthOverride(440.f)
		.Visibility_Lambda([this]() { return InGame() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SBorder)
			.BorderImage(PanelBrush())
			.BorderBackgroundColor_Lambda([this]() { return FLinearColor::LerpUsingHSV(FLinearColor::White, FLinearColor(1.4f, 1.5f, 1.7f), ObjectiveFlash * 0.6f); })
			.Padding(FMargin(20.f, 16.f, 20.f, 18.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 10, 260)).ColorAndOpacity(HeistStyle::Steel).Text_Lambda([this]() { return ObjectiveHeader(); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(HeistStyle::Font("BlackItalic", 20, 40)).ColorAndOpacity(HeistStyle::Bone).Text_Lambda([this]() { return ObjectiveTitle(); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 6.f, 10.f, 0.f)
					[
						SNew(SBox).WidthOverride(8.f).HeightOverride(8.f)[SNew(SBorder).BorderImage(HeistStyle::White()).BorderBackgroundColor(HeistStyle::Bone)]
					]
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(STextBlock).Font(HeistStyle::Font("Bold", 15)).ColorAndOpacity(HeistStyle::Bone).AutoWrapText(true).Text_Lambda([this]() { return ObjectiveLine(); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(18.f, 6.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Regular", 12)).ColorAndOpacity(HeistStyle::Mist).AutoWrapText(true).Text_Lambda([this]() { return ObjectiveHelp(); })
				]
			]
		];
}

// ---------------------------------------------------------------- controls panel

TSharedRef<SWidget> SHeistHUD::MakeControlsPanel()
{
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Text(LOCTEXT("Controls", "CONTROLS")).Font(HeistStyle::Font("Bold", 10, 260)).ColorAndOpacity(HeistStyle::Steel)]
		+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(LOCTEXT("HideHint", "H to hide")).Font(HeistStyle::Font("Regular", 10)).ColorAndOpacity(HeistStyle::Dim)]
	];
	for (const TPair<FText, FText>& Pair : ControlList())
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(74.f).HAlign(HAlign_Left)[KeyChip(Pair.Key)]]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(Pair.Value).Font(HeistStyle::Font("Regular", 12)).ColorAndOpacity(HeistStyle::Bone)
			]
		];
	}
	return SNew(SBox)
		.WidthOverride(330.f)
		.Visibility_Lambda([this]()
		{
			const AHeistPlayerController* PC = Owner.Get();
			return InGame() && PC->GetSettings().bShowControls && !PC->GetDialogueView().bActive ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SBorder).BorderImage(PanelBrush()).Padding(FMargin(18.f, 14.f))[Rows]
		];
}

// ---------------------------------------------------------------- prompt, dialogue, toasts

TSharedRef<SWidget> SHeistHUD::MakePrompt()
{
	return SNew(SBorder)
		.BorderImage(PanelBrush())
		.Padding(FMargin(14.f, 9.f, 18.f, 9.f))
		.Visibility_Lambda([this]()
		{
			const AHeistPlayerController* PC = Owner.Get();
			return InGame() && !PC->GetDialogueView().bActive && PC->GetFocusedInteractable() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(LOCTEXT("E", "E"), 13)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Bold", 15))
				.Text_Lambda([this]()
				{
					const AHeistPlayerController* PC = Owner.Get();
					const IHeistInteractable* I = PC ? PC->GetFocusedInteractable() : nullptr;
					return I ? I->GetInteractPrompt(PC) : FText::GetEmpty();
				})
				.ColorAndOpacity_Lambda([this]()
				{
					const AHeistPlayerController* PC = Owner.Get();
					const IHeistInteractable* I = PC ? PC->GetFocusedInteractable() : nullptr;
					return FSlateColor(I && I->CanInteract(PC) ? HeistStyle::Bone : HeistStyle::Dim);
				})
			]
		];
}

TSharedRef<SWidget> SHeistHUD::MakeDialogue()
{
	auto View = [this]() -> const FHeistDialogueView* { return Owner.IsValid() ? &Owner->GetDialogueView() : nullptr; };
	return SNew(SBox)
		.WidthOverride(940.f)
		.Visibility_Lambda([this, View]() { return InGame() && View() && View()->bActive ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SBorder)
			.BorderImage(PanelBrush())
			.Padding(FMargin(28.f, 20.f, 28.f, 18.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(HeistStyle::Font("BlackItalic", 15, 160))
					.Text_Lambda([View]() { return View() && View()->Choices.Num() == 0 ? View()->Speaker.ToUpper() : LOCTEXT("Reply", "ELI"); })
					.ColorAndOpacity_Lambda([View]() { return FSlateColor(View() && View()->bIsTip ? HeistStyle::Steel : HeistStyle::Bone); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Regular", 18)).ColorAndOpacity(HeistStyle::Bone).AutoWrapText(true).LineHeightPercentage(1.1f)
					.Visibility_Lambda([View]() { return View() && View()->Choices.Num() == 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
					.Text_Lambda([View]() { return View() ? View()->Text : FText::GetEmpty(); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[SAssignNew(ChoiceBox, SVerticalBox)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 10, 200)).ColorAndOpacity(HeistStyle::Dim)
					.Text_Lambda([View]() { return View() && View()->Choices.Num() > 0 ? FText::GetEmpty() : LOCTEXT("NextHint", "E"); })
				]
			]
		];
}

TSharedRef<SWidget> SHeistHUD::MakeToast()
{
	// Fixed width: auto-wrapping text inside an auto-sized box collapses to its narrowest width.
	return SNew(SBox)
		.WidthOverride(520.f)
		.Visibility_Lambda([this]() { return Toasts.Num() > 0 && Owner.IsValid() && Owner->IsWorldReady() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		.RenderTransform_Lambda([this]()
		{
			const float In = HeistStyle::EaseOutCubic(ToastTime / 0.35f);
			return FSlateRenderTransform(FVector2D(0.f, -24.f * (1.f - In)));
		})
		[
			SNew(SBorder)
			.BorderImage(PanelBrush())
			.Padding(FMargin(24.f, 12.f))
			.ColorAndOpacity_Lambda([this]()
			{
				const float A = FMath::Clamp(ToastTime / 0.3f, 0.f, 1.f) * FMath::Clamp((4.2f - ToastTime) / 0.4f, 0.f, 1.f);
				return FLinearColor(1.f, 1.f, 1.f, A);
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 11, 260)).ColorAndOpacity(HeistStyle::Steel)
					.Text_Lambda([this]() { return Toasts.Num() > 0 ? Toasts[0].Title.ToUpper() : FText::GetEmpty(); })
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)
				[
					SNew(SBox)
					[
						SNew(STextBlock).Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::Bone).AutoWrapText(true).Justification(ETextJustify::Center)
						.Text_Lambda([this]() { return Toasts.Num() > 0 ? Toasts[0].Body : FText::GetEmpty(); })
					]
				]
			]
		];
}

TSharedRef<SWidget> SHeistHUD::MakeMissionPassed()
{
	return SNew(SBorder)
		.BorderImage(HeistStyle::None())
		.Visibility_Lambda([this]() { return PassedTime >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		.ColorAndOpacity_Lambda([this]()
		{
			return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(PassedTime / 0.4f, 0.f, 1.f) * FMath::Clamp((7.f - PassedTime) / 0.8f, 0.f, 1.f));
		})
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		.RenderTransform_Lambda([this]() { return FSlateRenderTransform(FScale2D(FMath::Lerp(1.12f, 1.f, HeistStyle::EaseOutCubic(PassedTime / 0.5f)))); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(LOCTEXT("Passed", "MISSION PASSED")).Font(HeistStyle::Font("BlackItalic", 54, 200)).ColorAndOpacity(HeistStyle::Bone)
				.ShadowOffset(FVector2D(2.f, 2.f)).ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text_Lambda([this]() { return PassedTitle.ToUpper(); }).Font(HeistStyle::Font("Bold", 18, 300)).ColorAndOpacity(HeistStyle::Mist)
				.ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(LOCTEXT("PassedHint", "Saved. The next job's in your Journal (J) whenever you're ready for it."))
				.Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::Bone)
				.ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f))
			]
		];
}

#undef LOCTEXT_NAMESPACE
