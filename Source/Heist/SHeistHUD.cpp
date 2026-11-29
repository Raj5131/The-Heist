#include "SHeistHUD.h"

#include "HeistInteractable.h"
#include "HeistPlayerController.h"
#include "HeistStorySubsystem.h"
#include "HeistVehicles.h"
#include "HeistStyle.h"
#include "SHeistLoadingScreen.h"
#include "SHeistMapView.h"
#include "SHeistStartScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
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
		static FSlateRoundedBoxBrush Brush(HeistStyle::White, 2.f);
		return &Brush;
	}

	/** A keycap: white key, black letter. */
	TSharedRef<SWidget> KeyChip(const FText& Key, int32 Size = 11)
	{
		return SNew(SBorder).BorderImage(KeyBrush()).Padding(FMargin(7.f, 1.f)).HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(Key).Font(HeistStyle::Font("Bold", Size, 40)).ColorAndOpacity(HeistStyle::Black)
			];
	}

	const FLinearColor TextShadow(0.f, 0.f, 0.f, 0.75f);
}

const TArray<TPair<FText, FText>>& SHeistHUD::ControlList()
{
	static const TArray<TPair<FText, FText>> List = {
		{ LOCTEXT("KMove", "W A S D"), LOCTEXT("Move", "Move") },
		{ LOCTEXT("KLook", "Mouse"), LOCTEXT("Look", "Look around") },
		{ LOCTEXT("KRun", "Shift"), LOCTEXT("Run", "Run (hold)") },
		{ LOCTEXT("KJump", "Space"), LOCTEXT("Jump", "Jump, vault a railing") },
		{ LOCTEXT("KCrouch", "C"), LOCTEXT("Crouch", "Crouch / stand") },
		{ LOCTEXT("KUse", "E"), LOCTEXT("Use", "Talk, open doors, use objects") },
		{ LOCTEXT("KCar", "E / F"), LOCTEXT("Car", "Get in / out of a car") },
		{ LOCTEXT("KDrive", "W S A D"), LOCTEXT("Drive", "Drive, brake, reverse, steer") },
		{ LOCTEXT("KHand", "Space"), LOCTEXT("Handbrake", "Handbrake (driving)") },
		{ LOCTEXT("KReply", "1 - 5"), LOCTEXT("Reply", "Pick a reply in conversations") },
		{ LOCTEXT("KMap", "M"), LOCTEXT("Map", "Map") },
		{ LOCTEXT("KJournal", "J"), LOCTEXT("Journal", "Journal") },
		{ LOCTEXT("KHelp", "H"), LOCTEXT("Help", "Hide these controls") },
		{ LOCTEXT("KSave", "F5"), LOCTEXT("QuickSave", "Quick save") },
		{ LOCTEXT("KPause", "Esc"), LOCTEXT("Pause", "Pause") },
#if !UE_BUILD_SHIPPING
		{ LOCTEXT("KAdmin", "N"), LOCTEXT("Admin", "Admin fly (dev)") },
		{ LOCTEXT("KGarage", "B"), LOCTEXT("Garage", "Spawn a car (dev)") },
#endif
	};
	return List;
}

bool SHeistHUD::InGame() const
{
	const AHeistPlayerController* PC = Owner.Get();
	return InWorld() && !PC->IsInCutscene() && !PC->IsEndingShowing();
}

bool SHeistHUD::InWorld() const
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
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(40.f, 30.f)[MakeObjectiveBox()]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(40.f, 30.f)
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([this]() { return InGame() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Black", 26, 20)).ColorAndOpacity(HeistStyle::White).ShadowOffset(FVector2D(1.5f, 1.5f)).ShadowColorAndOpacity(TextShadow)
				.Text_Lambda([this]() { return FText::FromString(HeistStyle::FormatMoney(Owner.IsValid() ? Owner->GetCash() : 0)); })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Mono", 11)).ColorAndOpacity(HeistStyle::Grey).ShadowOffset(FVector2D(1.f, 1.f))
				.Visibility_Lambda([this]() { return Owner.IsValid() && Owner->GetSettings().bShowFps ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				.Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("%.0f FPS"), Owner.IsValid() ? Owner->GetFps() : 0.f)); })
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(40.f, 0.f)[MakeControlsPanel()]
		// The area you just walked into, bottom right, then it fades (it comes back when you enter another).
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
		.Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(40.f, 0.f, 40.f, Owner.IsValid() && Owner->GetDrivenVehicle() ? 112.f : 66.f); }))
		[
			SNew(STextBlock).Font(HeistStyle::Font("Bold", 20, 40)).ColorAndOpacity(HeistStyle::White).ShadowOffset(FVector2D(1.5f, 1.5f)).ShadowColorAndOpacity(TextShadow)
			.Visibility_Lambda([this]() { return InGame() && AreaShownTime < 6.f && VehicleNameTime > 4.5f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(AreaShownTime / 0.4f, 0.f, 1.f) * FMath::Clamp((6.f - AreaShownTime) / 0.8f, 0.f, 1.f)); })
			.Text_Lambda([this]() { return FText::FromString(LastArea); })
		]
		// The car you just got into: maker small, model large.
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(40.f, 0.f, 40.f, 112.f)
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([this]() { return InGame() && VehicleNameTime < 4.5f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Bold", 13, 160)).ColorAndOpacity_Lambda([this]() { return FLinearColor(HeistStyle::Turquoise.R, HeistStyle::Turquoise.G, HeistStyle::Turquoise.B, FMath::Clamp(VehicleNameTime / 0.3f, 0.f, 1.f) * FMath::Clamp((4.5f - VehicleNameTime) / 0.7f, 0.f, 1.f)); })
				.ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(TextShadow)
				.Text_Lambda([this]() { return FText::FromString(VehicleMake.ToString().ToUpper()); })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Black", 30, 10)).ShadowOffset(FVector2D(1.5f, 1.5f)).ShadowColorAndOpacity(TextShadow)
				.ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(VehicleNameTime / 0.3f, 0.f, 1.f) * FMath::Clamp((4.5f - VehicleNameTime) / 0.7f, 0.f, 1.f)); })
				.Text_Lambda([this]() { return VehicleModel; })
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(40.f, 0.f, 40.f, 30.f)[MakeSpeedometer()]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(40.f, 30.f)
		[
			SNew(SHorizontalBox)
			.Visibility_Lambda([this]() { return InGame() && !Owner->GetSettings().bShowControls && !Owner->GetDrivenVehicle() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(LOCTEXT("H", "H"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(LOCTEXT("ShowControls", "Controls")).Font(HeistStyle::Font("Bold", 11, 60)).ColorAndOpacity(HeistStyle::White).ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(TextShadow)
			]
		]
		// Minimap, bottom left.
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(40.f, 0.f, 0.f, 34.f)
		[
			SNew(SBox).WidthOverride(320.f).HeightOverride(200.f)
			.Visibility_Lambda([this]() { return InGame() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Black.CopyWithNewOpacity(0.85f)).Padding(3.f)
				[
					SNew(SHeistMapView).Owner(Owner).bMinimap(true)
				]
			]
		]
		// Subtitles: what someone just said about the job, under the action (GTA-style).
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 120.f)[MakeSubtitle()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 36.f)[MakeToast()]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Center).Padding(0.f, 0.f, 0.f, 160.f)[MakeMissionPassed()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 200.f)[MakePrompt()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 64.f)[MakeDialogue()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 34.f)[MakeAdminBar()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakeSafeDial()]
		+ SOverlay::Slot()[MakeEnding()]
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

	if (EndingTime >= 0.f) { EndingTime += InDeltaTime; }
	if (Toasts.Num() > 0)
	{
		ToastTime += InDeltaTime;
		if (ToastTime > 4.2f) { Toasts.RemoveAt(0); ToastTime = 0.f; }
	}
	if (PassedTime >= 0.f)
	{
		PassedTime += InDeltaTime;
		if (PassedTime > 6.f)
		{
			PassedTime = -1.f;
			if (!PendingChapterTitle.IsEmpty())
			{
				PassedHeading = PendingChapterHeading;
				PassedTitle = PendingChapterTitle;
				PendingChapterTitle = FText::GetEmpty();
				PassedTime = 0.f;
			}
		}
	}
	// Flash the objective box and show the line that goes with it as a subtitle when it changes.
	const FString Current = ObjectiveLine().ToString();
	if (Current != LastObjective)
	{
		LastObjective = Current;
		ObjectiveFlash = 1.f;
		SubtitleText = ObjectiveHelp();
		SubtitleTime = SubtitleText.IsEmpty() ? 100.f : 0.f;
	}
	ObjectiveFlash = FMath::Max(0.f, ObjectiveFlash - InDeltaTime / 1.2f);
	if (InGame()) { SubtitleTime += InDeltaTime; }
	// Area name: shown when it changes.
	const UHeistStorySubsystem* AreaStory = PC ? PC->GetStory() : nullptr;
	const FString Area = AreaStory ? AreaStory->GetState().AreaName : FString();
	if (Area != LastArea) { LastArea = Area; AreaShownTime = Area.IsEmpty() ? 100.f : 0.f; }
	if (InGame()) { AreaShownTime += InDeltaTime; VehicleNameTime += InDeltaTime; }

	// Rebuild the reply list when the choices change.
	const int32 Count = PC ? PC->GetDialogueView().Choices.Num() : 0;
	if (ChoiceBox.IsValid() && Count != ChoiceCount)
	{
		ChoiceCount = Count;
		ChoiceBox->ClearChildren();
		for (int32 i = 0; i < Count; ++i)
		{
			ChoiceBox->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SBorder).BorderImage(PanelBrush()).Padding(FMargin(12.f, 7.f, 18.f, 7.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(FText::AsNumber(i + 1), 12)]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
					[
						SNew(STextBlock).Text(PC->GetDialogueView().Choices[i]).Font(HeistStyle::Font("Regular", 16)).ColorAndOpacity(HeistStyle::White)
					]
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

void SHeistHUD::ShowSpeech(const FText& Speaker, const FText& Line)
{
	SubtitleText = FText::Format(LOCTEXT("Speech", "{0}: \"{1}\""), Speaker, Line);
	SubtitleTime = 0.f;
}

void SHeistHUD::ShowVehicleName(const FText& Make, const FText& Model)
{
	VehicleMake = Make;
	VehicleModel = Model;
	VehicleNameTime = 0.f;
}

TSharedRef<SWidget> SHeistHUD::MakeSpeedometer()
{
	// Speed, bottom right while driving: big white digits, the unit in turquoise.
	return SNew(SHorizontalBox)
		.Visibility_Lambda([this]() { return InGame() && Owner->GetDrivenVehicle() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
		[
			SNew(STextBlock).Font(HeistStyle::Font("Black", 40, 0)).ColorAndOpacity(HeistStyle::White).ShadowOffset(FVector2D(1.5f, 1.5f)).ShadowColorAndOpacity(TextShadow)
			.Text_Lambda([this]()
			{
				const AHeistVehicle* V = Owner.IsValid() ? Owner->GetDrivenVehicle() : nullptr;
				return FText::AsNumber(V ? FMath::RoundToInt(V->GetSpeedKmh()) : 0);
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8.f, 0.f, 0.f, 9.f)
		[
			SNew(STextBlock).Text(LOCTEXT("Kmh", "KM/H")).Font(HeistStyle::Font("Bold", 12, 120)).ColorAndOpacity(HeistStyle::Turquoise).ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(TextShadow)
		];
}

void SHeistHUD::ShowMissionPassed(const FHeistMissionDef& Mission)
{
	PassedHeading = LOCTEXT("Passed", "MISSION PASSED");
	PassedTitle = Mission.Title;
	PassedTime = 0.f;
}

void SHeistHUD::ShowChapterComplete(const FHeistChapterDef& Chapter)
{
	// After the mission banner, if one is showing.
	PendingChapterHeading = FText::Format(LOCTEXT("ChapterDone", "CHAPTER {0} COMPLETE"), FText::AsNumber(Chapter.Number));
	PendingChapterTitle = Chapter.Title;
	if (PassedTime < 0.f) { PassedHeading = PendingChapterHeading; PassedTitle = PendingChapterTitle; PendingChapterTitle = FText::GetEmpty(); PassedTime = 0.f; }
}

namespace HeistDial
{
	/** The vault's dial: tick marks, the lit notch to hit, and the sweeping needle. */
	class SDial : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SDial) {}
			SLATE_ARGUMENT(TWeakObjectPtr<AHeistPlayerController>, Owner)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs) { Owner = InArgs._Owner; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(300.f, 300.f); }
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Clip, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
		{
			const AHeistPlayerController* PC = Owner.Get();
			if (!PC) { return Layer; }
			const FVector2D C = G.GetLocalSize() * 0.5f;
			const float R = 130.f;
			auto P = [C](float Deg, float Rad) { const float A = FMath::DegreesToRadians(Deg - 90.f); return FVector2D(C.X + Rad * FMath::Cos(A), C.Y + Rad * FMath::Sin(A)); };
			const FPaintGeometry PG = G.ToPaintGeometry();
			// The dial face.
			TArray<FVector2D> Ring;
			for (int32 i = 0; i <= 72; ++i) { Ring.Add(P(i * 5.f, R)); }
			FSlateDrawElement::MakeLines(Out, Layer, PG, Ring, ESlateDrawEffect::None, HeistStyle::White.CopyWithNewOpacity(0.35f), true, 2.f);
			for (int32 i = 0; i < 60; ++i)
			{
				const float Len = i % 5 == 0 ? 16.f : 8.f;
				FSlateDrawElement::MakeLines(Out, Layer, PG, { P(i * 6.f, R - 4.f), P(i * 6.f, R - 4.f - Len) }, ESlateDrawEffect::None, HeistStyle::White.CopyWithNewOpacity(0.55f), true, i % 5 == 0 ? 2.f : 1.f);
			}
			// The notch: where this tumbler drops.
			TArray<FVector2D> Arc;
			for (float a = PC->GetDialTarget() - PC->GetDialZone(); a <= PC->GetDialTarget() + PC->GetDialZone() + 0.01f; a += 1.f) { Arc.Add(P(a, R + 10.f)); }
			const bool bFlash = PC->GetDialFeedbackAge() < 0.25f;
			const FLinearColor Notch = bFlash ? (PC->WasDialHit() ? HeistStyle::White : HeistStyle::DeepRed) : HeistStyle::Turquoise;
			FSlateDrawElement::MakeLines(Out, Layer + 1, PG, Arc, ESlateDrawEffect::None, Notch, true, 10.f);
			// The needle.
			FSlateDrawElement::MakeLines(Out, Layer + 2, PG, { P(PC->GetDialNeedle() + 180.f, 18.f), P(PC->GetDialNeedle(), R + 14.f) }, ESlateDrawEffect::None, HeistStyle::White, true, 4.f);
			TArray<FVector2D> Hub;
			for (int32 i = 0; i <= 24; ++i) { Hub.Add(P(i * 15.f, 12.f)); }
			FSlateDrawElement::MakeLines(Out, Layer + 2, PG, Hub, ESlateDrawEffect::None, HeistStyle::DeepRed, true, 5.f);
			return Layer + 3;
		}
	private:
		TWeakObjectPtr<AHeistPlayerController> Owner;
	};
}

TSharedRef<SWidget> SHeistHUD::MakeSafeDial()
{
	TSharedRef<SHorizontalBox> Pips = SNew(SHorizontalBox);
	for (int32 i = 0; i < AHeistPlayerController::TumblerCount; ++i)
	{
		Pips->AddSlot().AutoWidth().Padding(5.f, 0.f)
		[
			SNew(SBox).WidthOverride(34.f).HeightOverride(6.f)
			[
				SNew(SBorder).BorderImage(HeistStyle::Solid())
				.BorderBackgroundColor_Lambda([this, i]() { return Owner.IsValid() && Owner->GetTumblersSet() > i ? HeistStyle::Turquoise : HeistStyle::White.CopyWithNewOpacity(0.25f); })
			]
		];
	}
	return SNew(SBorder)
		.Visibility_Lambda([this]() { return Owner.IsValid() && Owner->IsCracking() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		.BorderImage(HeistStyle::Solid())
		.BorderBackgroundColor(HeistStyle::Black.CopyWithNewOpacity(0.72f))
		.Padding(FMargin(40.f, 26.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(LOCTEXT("CrackTitle", "CRACK THE VAULT")).Font(HeistStyle::Font("BlackItalic", 26, 40)).ColorAndOpacity(HeistStyle::White)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 10.f)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::Grey)
				.Text_Lambda([this]()
				{
					if (Owner.IsValid() && Owner->GetDialFeedbackAge() < 0.8f) { return Owner->WasDialHit() ? LOCTEXT("CrackClick", "Click. That one's set.") : LOCTEXT("CrackSlip", "Slipped. Wait for it to come round."); }
					return LOCTEXT("CrackHint", "Feel for the tumbler: press E as the needle crosses the notch.");
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(HeistDial::SDial).Owner(Owner)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 0.f)[Pips]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(LOCTEXT("CrackKey", "E"))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 18.f, 0.f)
				[SNew(STextBlock).Text(LOCTEXT("CrackSet", "Set tumbler")).Font(HeistStyle::Font("Bold", 12, 60)).ColorAndOpacity(HeistStyle::White)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(LOCTEXT("CrackEsc", "Esc"))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
				[SNew(STextBlock).Text(LOCTEXT("CrackLeave", "Step back")).Font(HeistStyle::Font("Bold", 12, 60)).ColorAndOpacity(HeistStyle::White)]
			]
		];
}

void SHeistHUD::ShowEnding(const FHeistEnding& Ending)
{
	EndingTitle = FText::FromString(Ending.Title.ToString().ToUpper());
	EndingSubtitle = Ending.Subtitle;
	FString Body;
	for (const FText& P : Ending.Paragraphs) { Body += (Body.IsEmpty() ? TEXT("") : TEXT("\n\n")) + P.ToString(); }
	EndingBody = FText::FromString(Body);
	EndingTime = 0.f;
}

void SHeistHUD::HideEnding()
{
	EndingTime = -1.f;
}

TSharedRef<SWidget> SHeistHUD::MakeEnding()
{
	// Black, the title in white, a deep red rule, the epilogue, and "E  Continue" once it's been read.
	auto Fade = [this]() { return EndingTime < 0.f ? 0.f : HeistStyle::EaseOutCubic((EndingTime - EndingDelay) / 1.6f); };
	return SNew(SBorder)
		.BorderImage(HeistStyle::Solid())
		.Visibility_Lambda([this]() { return EndingTime >= EndingDelay ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		.BorderBackgroundColor_Lambda([Fade]() { return HeistStyle::Black.CopyWithNewOpacity(Fade()); })
		.ColorAndOpacity_Lambda([Fade]() { return FLinearColor(1.f, 1.f, 1.f, Fade()); })
		.HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(860.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(LOCTEXT("EndingKicker", "THE END")).Font(HeistStyle::Font("Bold", 13, 400)).ColorAndOpacity(HeistStyle::Turquoise)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text_Lambda([this]() { return EndingTitle; }).Font(HeistStyle::Font("Black", 60, 30)).ColorAndOpacity(HeistStyle::White)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text_Lambda([this]() { return EndingSubtitle; }).Font(HeistStyle::Font("Italic", 19)).ColorAndOpacity(HeistStyle::Grey)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 22.f, 0.f, 22.f)
				[
					SNew(SBox).WidthOverride(72.f).HeightOverride(3.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::DeepRed)]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text_Lambda([this]() { return EndingBody; }).Font(HeistStyle::Font("Regular", 16)).ColorAndOpacity(HeistStyle::White)
					.AutoWrapText(true).LineHeightPercentage(1.18f)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 34.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([this]() { return EndingTime > EndingDelay + 4.f ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(LOCTEXT("EndingKey", "E"))]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
					[
						SNew(STextBlock).Text(LOCTEXT("EndingContinue", "Back to Port Alamar")).Font(HeistStyle::Font("Bold", 12, 60)).ColorAndOpacity(HeistStyle::White)
					]
				]
			]
		];
}

// ---------------------------------------------------------------- objective box

FText SHeistHUD::ObjectiveTitle() const
{
	const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	if (!Story) { return FText::GetEmpty(); }
	if (Story->GetPlayMode() == EHeistPlayMode::FreeRoam) { return LOCTEXT("Explore", "Off the clock"); }
	if (const FHeistMissionDef* M = Story->GetActiveMission()) { return M->Title; }
	if (const FHeistMissionDef* Next = Story->GetNextMission())
	{
		if (Next->bPlayable) { return FText::Format(LOCTEXT("NextTitle", "Up next: {0}"), Next->Title); }
		if (const FHeistChapterDef* C = Story->GetChapter(Next->Chapter)) { return FText::Format(LOCTEXT("ChapterTitle", "Chapter {0}: {1}"), FText::AsNumber(C->Number), C->Title); }
	}
	if (Story->IsStoryFinished())
	{
		const FName End = Story->GetDecision(TEXT("Ending"));
		return End == TEXT("Daylight") ? LOCTEXT("EndedB", "Daylight") : LOCTEXT("EndedA", "Open Water");
	}
	return LOCTEXT("StoryDone", "That's the story, for now");
}

FText SHeistHUD::ObjectiveLine() const
{
	const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	if (!Story) { return FText::GetEmpty(); }
	if (Story->GetPlayMode() == EHeistPlayMode::FreeRoam)
	{
		return LOCTEXT("FreeLine", "No job today. Go wherever you like.");
	}
	if (const FHeistObjectiveStep* S = Story->GetActiveStep()) { return S->Objective; }
	FText Why;
	if (Story->CanStartNextMission(&Why)) { return Story->GetNextStepText(); }
	return Why;
}

FText SHeistHUD::ObjectiveHelp() const
{
	const UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	if (!Story) { return FText::GetEmpty(); }
	if (Story->GetPlayMode() == EHeistPlayMode::FreeRoam)
	{
		return FText::GetEmpty();
	}
	if (const FHeistObjectiveStep* S = Story->GetActiveStep()) { return S->Help; }
	return FText::GetEmpty();
}

TSharedRef<SWidget> SHeistHUD::MakeObjectiveBox()
{
	// The job and what to do now. Nothing else: the people talking show up as subtitles.
	return SNew(SBox)
		.MaxDesiredWidth(420.f)
		.Visibility_Lambda([this]() { return InGame() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(4.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor_Lambda([this]() { return FLinearColor::LerpUsingHSV(HeistStyle::Turquoise, HeistStyle::White, ObjectiveFlash * 0.7f); })]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBorder)
				.BorderImage(PanelBrush())
				.Padding(FMargin(16.f, 11.f, 20.f, 13.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(HeistStyle::Font("Bold", 12, 80)).ColorAndOpacity(HeistStyle::Turquoise).Text_Lambda([this]() { return ObjectiveTitle().ToUpper(); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
					[
						// Fixed wrap width (auto-wrap inside an auto-sized box collapses to a narrow column).
						SNew(STextBlock).Font(HeistStyle::Font("Bold", 16)).ColorAndOpacity(HeistStyle::White).WrapTextAt(360.f).Text_Lambda([this]() { return ObjectiveLine(); })
					]
					// A timed step: the clock, red in the last ten seconds.
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
					[
						SNew(STextBlock).Font(HeistStyle::Font("Bold", 20, 40))
						.Visibility_Lambda([this]() { const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr; return S && S->GetStepTimeLeft() >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						.ColorAndOpacity_Lambda([this]()
						{
							const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr;
							return FSlateColor(S && S->GetStepTimeLeft() < 10.f ? HeistStyle::DeepRed : HeistStyle::Turquoise);
						})
						.Text_Lambda([this]()
						{
							const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr;
							const int32 T = S ? FMath::CeilToInt(FMath::Max(0.f, S->GetStepTimeLeft())) : 0;
							return FText::FromString(FString::Printf(TEXT("%d:%02d"), T / 60, T % 60));
						})
					]
					// Tailing someone: how close you are; a deep red badge when it's going wrong.
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 8.f, 0.f, 0.f)
					[
						SNew(SBorder)
						.BorderImage(HeistStyle::Solid())
						.Padding(FMargin(6.f, 2.f))
						.Visibility_Lambda([this]() { const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr; return S && S->GetTailDistance() >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						.BorderBackgroundColor_Lambda([this]()
						{
							const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr;
							const bool bWarn = S && (S->IsTailTargetLookingBack() || S->GetTailDistance() < 9.f || S->GetTailDistance() > 40.f);
							return bWarn ? HeistStyle::DeepRed : FLinearColor::Transparent;
						})
						[
							SNew(STextBlock).Font(HeistStyle::Font("Bold", 12, 40))
							.ColorAndOpacity_Lambda([this]()
							{
								const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr;
								const bool bWarn = S && (S->IsTailTargetLookingBack() || S->GetTailDistance() < 9.f || S->GetTailDistance() > 40.f);
								return FSlateColor(bWarn ? HeistStyle::White : HeistStyle::Turquoise);
							})
							.Text_Lambda([this]()
							{
								const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr;
								if (!S) { return FText::GetEmpty(); }
								const float D = S->GetTailDistance();
								if (S->IsTailTargetLookingBack()) { return LOCTEXT("TailLook", "HE'S LOOKING BACK"); }
								if (D < 9.f) { return FText::Format(LOCTEXT("TailClose", "TOO CLOSE  ·  {0} M"), FText::AsNumber(FMath::RoundToInt(D))); }
								if (D > 40.f) { return FText::Format(LOCTEXT("TailFar", "LOSING HIM  ·  {0} M"), FText::AsNumber(FMath::RoundToInt(D))); }
								return FText::Format(LOCTEXT("TailOk", "GOOD DISTANCE  ·  {0} M"), FText::AsNumber(FMath::RoundToInt(D)));
							})
						]
					]
					// A side job running alongside: one smaller line.
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
					[
						SNew(STextBlock).Font(HeistStyle::Font("Bold", 12)).ColorAndOpacity(HeistStyle::Grey).WrapTextAt(360.f)
						.Visibility_Lambda([this]() { const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr; return S && S->GetActiveSideStep() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						.Text_Lambda([this]()
						{
							const UHeistStorySubsystem* S = Owner.IsValid() ? Owner->GetStory() : nullptr;
							const FHeistObjectiveStep* Step = S ? S->GetActiveSideStep() : nullptr;
							return Step ? FText::Format(LOCTEXT("SideLine", "SIDE JOB  ·  {0}"), Step->Objective) : FText::GetEmpty();
						})
					]
				]
			]
		];
}

TSharedRef<SWidget> SHeistHUD::MakeSubtitle()
{
	return SNew(SBox)
		.MaxDesiredWidth(900.f)
		.Visibility_Lambda([this]()
		{
			const AHeistPlayerController* PC = Owner.Get();
			return InGame() && SubtitleTime < 7.f && !PC->GetDialogueView().bActive ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(STextBlock).Font(HeistStyle::Font("Bold", 17)).ColorAndOpacity(HeistStyle::White).Justification(ETextJustify::Center).AutoWrapText(true)
			.ShadowOffset(FVector2D(1.5f, 1.5f)).ShadowColorAndOpacity(TextShadow)
			.ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(SubtitleTime / 0.3f, 0.f, 1.f) * FMath::Clamp((7.f - SubtitleTime) / 0.6f, 0.f, 1.f)); })
			.Text_Lambda([this]() { return SubtitleText; })
		];
}

// ---------------------------------------------------------------- admin mode

TSharedRef<SWidget> SHeistHUD::MakeAdminBar()
{
	auto Hint = [](const FText& Key, const FText& What)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(Key, 10)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 16.f, 0.f)
			[
				SNew(STextBlock).Text(What).Font(HeistStyle::Font("Regular", 12)).ColorAndOpacity(HeistStyle::White)
			];
	};
	return SNew(SBorder)
		.BorderImage(PanelBrush())
		.Padding(FMargin(0.f, 0.f, 6.f, 0.f))
		.Visibility_Lambda([this]() { return InGame() && Owner->IsAdminMode() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::DeepRed).Padding(FMargin(12.f, 8.f)).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(LOCTEXT("AdminTag", "ADMIN")).Font(HeistStyle::Font("Black", 12, 160)).ColorAndOpacity(HeistStyle::White)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 18.f, 0.f)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Mono", 13)).ColorAndOpacity(HeistStyle::Turquoise)
				.Text_Lambda([this]()
				{
					const float Ms = Owner.IsValid() ? Owner->GetAdminSpeed() / 100.f : 0.f;
					return FText::FromString(FString::Printf(TEXT("%.0f m/s  ·  %.0f km/h"), Ms, Ms * 3.6f));
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Hint(LOCTEXT("AWheel", "Wheel"), LOCTEXT("ASpeed", "Speed"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Hint(LOCTEXT("AShift", "Shift"), LOCTEXT("AFast", "x4"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Hint(LOCTEXT("AUp", "Space / E"), LOCTEXT("AUpT", "Up"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Hint(LOCTEXT("ADown", "Ctrl / Q"), LOCTEXT("ADownT", "Down"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Hint(LOCTEXT("ALand", "N"), LOCTEXT("ALandT", "Land"))]
		];
}

// ---------------------------------------------------------------- controls panel

TSharedRef<SWidget> SHeistHUD::MakeControlsPanel()
{
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Text(LOCTEXT("Controls", "CONTROLS")).Font(HeistStyle::Font("Bold", 11, 120)).ColorAndOpacity(HeistStyle::Turquoise)]
	];
	for (const TPair<FText, FText>& Pair : ControlList())
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(74.f).HAlign(HAlign_Left)[KeyChip(Pair.Key)]]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(Pair.Value).Font(HeistStyle::Font("Regular", 13)).ColorAndOpacity(HeistStyle::White)
			]
		];
	}
	return SNew(SBox)
		.WidthOverride(300.f)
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
	// Conversations read like subtitles: the speaker's name in turquoise, the line in white, a soft
	// shadow and no box. Your replies stack above as numbered rows.
	auto View = [this]() -> const FHeistDialogueView* { return Owner.IsValid() ? &Owner->GetDialogueView() : nullptr; };
	return SNew(SBox)
		.WidthOverride(900.f)
		.Visibility_Lambda([this, View]() { return InWorld() && View() && View()->bActive ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).WidthOverride(560.f)[SAssignNew(ChoiceBox, SVerticalBox)]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				.Visibility_Lambda([View]() { return View() && View()->Choices.Num() == 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 18)).ShadowOffset(FVector2D(1.5f, 1.5f)).ShadowColorAndOpacity(TextShadow)
					.Text_Lambda([View]() { return View() ? FText::Format(LOCTEXT("SpeakerFmt", "{0}:  "), View()->Speaker) : FText::GetEmpty(); })
					.ColorAndOpacity_Lambda([View]() { return FSlateColor(HeistStyle::Turquoise); })
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 18)).ColorAndOpacity(HeistStyle::White).AutoWrapText(true).WrapTextAt(760.f).LineHeightPercentage(1.08f)
					.ShadowOffset(FVector2D(1.5f, 1.5f)).ShadowColorAndOpacity(TextShadow)
					.Text_Lambda([View]() { return View() ? View()->Text : FText::GetEmpty(); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				.Visibility_Lambda([View]() { return View() && View()->Choices.Num() == 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyChip(LOCTEXT("E2", "E"), 10)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text(LOCTEXT("Continue", "Continue")).Font(HeistStyle::Font("Bold", 11, 40)).ColorAndOpacity(HeistStyle::Grey).ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(TextShadow)
				]
			]
		];
}

TSharedRef<SWidget> SHeistHUD::MakeToast()
{
	// Fixed width: auto-wrapping text inside an auto-sized box collapses to its narrowest width.
	return SNew(SBox)
		.WidthOverride(440.f)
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
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 12, 100)).ColorAndOpacity(HeistStyle::Turquoise)
					.Text_Lambda([this]() { return Toasts.Num() > 0 ? Toasts[0].Title.ToUpper() : FText::GetEmpty(); })
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Fill).Padding(0.f, 4.f, 0.f, 0.f)
				[
					SNew(SBox)
					[
						SNew(STextBlock).Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::White).AutoWrapText(true).Justification(ETextJustify::Center)
						.Text_Lambda([this]() { return Toasts.Num() > 0 ? Toasts[0].Body : FText::GetEmpty(); })
					]
				]
			]
		];
}

TSharedRef<SWidget> SHeistHUD::MakeMissionPassed()
{
	// A black band across the screen; the words land with a small settle.
	return SNew(SBorder)
		.BorderImage(HeistStyle::Solid())
		.BorderBackgroundColor(HeistStyle::Black.CopyWithNewOpacity(0.55f))
		.Padding(FMargin(0.f, 22.f))
		.Visibility_Lambda([this]() { return PassedTime >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		.ColorAndOpacity_Lambda([this]()
		{
			return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(PassedTime / 0.35f, 0.f, 1.f) * FMath::Clamp((6.f - PassedTime) / 0.7f, 0.f, 1.f));
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBox)
				.RenderTransformPivot(FVector2D(0.5f, 0.5f))
				.RenderTransform_Lambda([this]() { return FSlateRenderTransform(FScale2D(FMath::Lerp(1.15f, 1.f, HeistStyle::EaseOutCubic(PassedTime / 0.45f)))); })
				[
					SNew(STextBlock).Text_Lambda([this]() { return PassedHeading; }).Font(HeistStyle::Font("BlackItalic", 50, 60)).ColorAndOpacity(HeistStyle::Turquoise)
					.ShadowOffset(FVector2D(2.f, 2.f)).ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text_Lambda([this]() { return PassedTitle; }).Font(HeistStyle::Font("Bold", 20, 40)).ColorAndOpacity(HeistStyle::White)
			]
		];
}

#undef LOCTEXT_NAMESPACE
