#include "SHeistPauseMenu.h"

#include "Framework/Application/SlateApplication.h"
#include "HeistCampaignSubsystem.h"
#include "HeistPlayerController.h"
#include "HeistStorySubsystem.h"
#include "HeistStyle.h"
#include "SHeistHUD.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HeistPause"

namespace HeistMenu
{
	const FButtonStyle& InvisibleButton()
	{
		static FButtonStyle Style = []()
		{
			FButtonStyle S = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
			S.SetNormal(*HeistStyle::None()); S.SetHovered(*HeistStyle::None()); S.SetPressed(*HeistStyle::None()); S.SetDisabled(*HeistStyle::None());
			S.SetNormalPadding(FMargin(0.f)); S.SetPressedPadding(FMargin(0.f));
			return S;
		}();
		return Style;
	}

	const FButtonStyle& OutlineButton()
	{
		return InvisibleButton();
	}

	/** Shared selection state for a row or button: 0..1 eased, with a short overshoot ("pop") as it
	 *  becomes selected. Hover and keyboard focus both select. */
	struct FSelectAnim
	{
		float T = 0.f;
		float Tick(bool bSelected)
		{
			const float Dt = FMath::Min(FSlateApplication::Get().GetDeltaTime(), 0.05f);
			T = FMath::Clamp(T + (bSelected ? Dt / 0.16f : -Dt / 0.12f), 0.f, 1.f);
			return T;
		}
		float Scale(float Amount) const { return 1.f + Amount * (T > 0.f ? HeistStyle::EaseOutBack(T) : 0.f); }
	};

	TSharedRef<SWidget> MakeEntry(const FText& Label, TFunction<void()> OnClick, TAttribute<bool> Enabled, int32 FontSize)
	{
		// A full-width row: black glass at rest; selected it turns white with black type, grows a
		// little with a quick pop, and shows a turquoise edge.
		TSharedPtr<SButton> Button;
		SAssignNew(Button, SButton).ButtonStyle(&InvisibleButton()).IsEnabled(Enabled)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); });
		TWeakPtr<SButton> Weak = Button;
		TSharedRef<FSelectAnim> Sel = MakeShared<FSelectAnim>();
		const int32 Size = FMath::Clamp(FontSize - 4, 12, 30);
		Button->SetContent(
			SNew(SBorder)
			.BorderImage(HeistStyle::Solid())
			.BorderBackgroundColor_Lambda([Sel]() { return FLinearColor::LerpUsingHSV(HeistStyle::Black.CopyWithNewOpacity(0.62f), HeistStyle::White, Sel->T); })
			.Padding(0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).WidthOverride(5.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor_Lambda([Sel]() { return HeistStyle::Turquoise.CopyWithNewOpacity(Sel->T); })]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(18.f, 11.f, 24.f, 11.f)
				[
					SNew(STextBlock).Text(Label).Font(HeistStyle::Font("Bold", Size, 60))
					.ColorAndOpacity_Lambda([Weak, Sel]()
					{
						const TSharedPtr<SButton> B = Weak.Pin();
						if (B && !B->IsEnabled()) { return FSlateColor(HeistStyle::White.CopyWithNewOpacity(0.3f)); }
						return FSlateColor(FLinearColor::LerpUsingHSV(HeistStyle::White, HeistStyle::Black, Sel->T));
					})
				]
			]);
		return SNew(SBox)
			.WidthOverride(440.f)
			.Padding(FMargin(0.f, 2.f))
			.RenderTransformPivot(FVector2D(0.f, 0.5f))
			.RenderTransform_Lambda([Weak, Sel]()
			{
				const TSharedPtr<SButton> B = Weak.Pin();
				Sel->Tick(B && B->IsEnabled() && (B->IsHovered() || B->HasKeyboardFocus()));
				return FSlateRenderTransform(FScale2D(Sel->Scale(0.035f)));
			})
			[Button.ToSharedRef()];
	}

	TSharedRef<SWidget> MakeSmallButton(const FText& Label, TFunction<void()> OnClick, TAttribute<bool> Enabled, float Width)
	{
		TSharedPtr<SButton> Button;
		SAssignNew(Button, SButton).ButtonStyle(&InvisibleButton()).IsEnabled(Enabled).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); });
		TWeakPtr<SButton> Weak = Button;
		TSharedRef<FSelectAnim> Sel = MakeShared<FSelectAnim>();
		Button->SetContent(
			SNew(SBorder)
			.BorderImage(HeistStyle::Solid())
			.BorderBackgroundColor_Lambda([Sel, Weak]()
			{
				const TSharedPtr<SButton> B = Weak.Pin();
				const FLinearColor Rest = HeistStyle::Black.CopyWithNewOpacity(B && !B->IsEnabled() ? 0.35f : 0.7f);
				return FLinearColor::LerpUsingHSV(Rest, HeistStyle::White, Sel->T);
			})
			.HAlign(HAlign_Center).VAlign(VAlign_Center)
			.Padding(FMargin(16.f, 8.f))
			[
				SNew(STextBlock).Text(Label).Font(HeistStyle::Font("Bold", 13, 120))
				.ColorAndOpacity_Lambda([Weak, Sel]()
				{
					const TSharedPtr<SButton> B = Weak.Pin();
					if (B && !B->IsEnabled()) { return FSlateColor(HeistStyle::DarkGrey); }
					return FSlateColor(FLinearColor::LerpUsingHSV(HeistStyle::White, HeistStyle::Black, Sel->T));
				})
			]);
		TSharedRef<SWidget> Content = SNew(SBox)
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			.RenderTransform_Lambda([Weak, Sel]()
			{
				const TSharedPtr<SButton> B = Weak.Pin();
				Sel->Tick(B && B->IsEnabled() && (B->IsHovered() || B->HasKeyboardFocus()));
				return FSlateRenderTransform(FScale2D(Sel->Scale(0.06f)));
			})
			[Button.ToSharedRef()];
		if (Width <= 0.f) { return Content; }
		return SNew(SBox).WidthOverride(Width)[Content];
	}
}

void SHeistPauseMenu::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(HeistStyle::Solid())
			.BorderBackgroundColor_Lambda([this]() { return HeistStyle::Black.CopyWithNewOpacity(0.62f * FMath::Clamp(Time / 0.2f, 0.f, 1.f)); })
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(110.f, 0.f, 0.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(0.6f)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(LOCTEXT("Paused", "PAUSED")).Font(HeistStyle::Font("BlackItalic", 52, 40)).ColorAndOpacity(HeistStyle::White)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(64.f).HeightOverride(4.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Turquoise)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 36.f)[MakeStatus()]
			+ SVerticalBox::Slot().AutoHeight()[SAssignNew(PageHost, SBox).MinDesiredWidth(560.f)]
			+ SVerticalBox::Slot().FillHeight(1.f)
		]
	];
	ShowPage(EPage::Main);
}

void SHeistPauseMenu::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	Time += InDeltaTime;
}

FReply SHeistPauseMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if ((InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::BackSpace) && Page != EPage::Main)
	{
		ShowPage(Page == EPage::ConfirmHigh ? EPage::Settings : EPage::Main);
		return FReply::Handled();
	}
	// On the main page Esc falls through to the game's Pause action, which resumes.
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

TSharedRef<SWidget> SHeistPauseMenu::MakeStatus()
{
	return SNew(STextBlock).Font(HeistStyle::Font("Bold", 12, 200)).ColorAndOpacity(HeistStyle::Mist)
		.Text_Lambda([this]()
		{
			const AHeistPlayerController* PC = Owner.Get();
			const UHeistStorySubsystem* Story = PC ? PC->GetStory() : nullptr;
			const UGameInstance* GI = PC ? PC->GetGameInstance() : nullptr;
			const UHeistCampaignSubsystem* C = GI ? GI->GetSubsystem<UHeistCampaignSubsystem>() : nullptr;
			if (!Story || !C) { return FText::GetEmpty(); }
			return FText::FromString(FString::Printf(TEXT("SLOT %s   ·   %s   ·   %s"),
				*UHeistCampaignSubsystem::SlotLetter(C->GetActiveSlot()), *Story->GetProgressTitle().ToUpper(),
				*HeistStyle::FormatPlayTime(Story->GetState().PlayTimeSeconds)));
		});
}

void SHeistPauseMenu::ShowPage(EPage NewPage)
{
	Page = NewPage;
	if (!PageHost.IsValid()) { return; }
	switch (Page)
	{
	case EPage::Settings: PageHost->SetContent(MakeSettings()); break;
	case EPage::Controls: PageHost->SetContent(MakeControls()); break;
	case EPage::ConfirmQuit: PageHost->SetContent(MakeConfirmQuit()); break;
	case EPage::ConfirmHigh: PageHost->SetContent(MakeConfirmHigh()); break;
	default: PageHost->SetContent(MakeMain()); break;
	}
}

TSharedRef<SWidget> SHeistPauseMenu::MakeMain()
{
	TWeakObjectPtr<AHeistPlayerController> PC = Owner;
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[HeistMenu::MakeEntry(LOCTEXT("Resume", "RESUME"), [PC]() { if (PC.IsValid()) { PC->ClosePauseMenu(); } })]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				HeistMenu::MakeEntry(LOCTEXT("Save", "SAVE GAME"), [this]()
				{
					if (Owner.IsValid()) { bLastSaveOk = Owner->SaveGame(); LastSaveTime = Time; }
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Bold", 12, 160))
				.ColorAndOpacity_Lambda([this]() { return FSlateColor((bLastSaveOk ? HeistStyle::Good : HeistStyle::Alert).CopyWithNewOpacity(FMath::Clamp(1.f - (Time - LastSaveTime - 2.5f), 0.f, 1.f))); })
				.Text_Lambda([this]() { return bLastSaveOk ? LOCTEXT("SavedOk", "SAVED") : LOCTEXT("SaveFail", "SAVE FAILED"); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[HeistMenu::MakeEntry(LOCTEXT("Settings", "SETTINGS"), [this]() { ShowPage(EPage::Settings); })]
		+ SVerticalBox::Slot().AutoHeight()[HeistMenu::MakeEntry(LOCTEXT("Controls", "CONTROLS"), [this]() { ShowPage(EPage::Controls); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)[HeistMenu::MakeEntry(LOCTEXT("MainMenu", "RETURN TO MAIN MENU"), [this]() { ShowPage(EPage::ConfirmQuit); })];
}

TSharedRef<SWidget> SHeistPauseMenu::MakeSettings()
{
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto AddRow = [this, &Rows](const FText& Label, TFunction<FText()> Value, TFunction<void(FHeistSettings&, int32)> Change)
	{
		TWeakObjectPtr<AHeistPlayerController> PC = Owner;
		auto Step = [PC, Change](int32 Dir)
		{
			if (!PC.IsValid()) { return; }
			FHeistSettings S = PC->GetSettings();
			Change(S, Dir);
			PC->ApplySettings(S);
		};
		Rows->AddSlot().AutoHeight().Padding(0.f, 5.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(Label).Font(HeistStyle::Font("Bold", 15)).ColorAndOpacity(HeistStyle::Bone)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[HeistMenu::MakeSmallButton(LOCTEXT("Prev", "<"), [Step]() { Step(-1); }, true, 44.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(170.f).HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 14, 60)).ColorAndOpacity(HeistStyle::Bone).Text_Lambda([Value]() { return Value(); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[HeistMenu::MakeSmallButton(LOCTEXT("Next", ">"), [Step]() { Step(1); }, true, 44.f)]
		];
	};
	auto S = [this]() { return Owner.IsValid() ? Owner->GetSettings() : FHeistSettings(); };
	auto OnOff = [](bool b) { return b ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); };

	// Graphics: LOW applies at once; HIGH asks first (it can cost a lot of frame rate).
	{
		TWeakObjectPtr<AHeistPlayerController> PC = Owner;
		auto Toggle = [this, PC](int32)
		{
			if (!PC.IsValid()) { return; }
			if (PC->GetSettings().Graphics == EHeistGraphics::High)
			{
				FHeistSettings X = PC->GetSettings();
				X.Graphics = EHeistGraphics::Low;
				PC->ApplySettings(X);
			}
			else { ShowPage(EPage::ConfirmHigh); }
		};
		Rows->AddSlot().AutoHeight().Padding(0.f, 5.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(LOCTEXT("Graphics", "Graphics")).Font(HeistStyle::Font("Bold", 15)).ColorAndOpacity(HeistStyle::Bone)]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(HeistStyle::Font("Regular", 12)).ColorAndOpacity(HeistStyle::Dim)
					.Text_Lambda([S]() { return S().Graphics == EHeistGraphics::High ? LOCTEXT("HighSub", "Enhanced lighting, shadows and reflections") : LOCTEXT("LowSub", "Optimized for a steady frame rate"); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[HeistMenu::MakeSmallButton(LOCTEXT("Prev", "<"), [Toggle]() { Toggle(-1); }, true, 44.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(170.f).HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 14, 60)).ColorAndOpacity(HeistStyle::Bone).Text_Lambda([S]() { return FHeistSettings::GraphicsName(S().Graphics); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[HeistMenu::MakeSmallButton(LOCTEXT("Next", ">"), [Toggle]() { Toggle(1); }, true, 44.f)]
		];
	}
	AddRow(LOCTEXT("FrameCap", "Frame rate limit"), [S]() { return FText::FromString(FHeistSettings::FrameLimitName(S().FrameLimit)); },
		[](FHeistSettings& X, int32 D) { X.FrameLimit = FMath::Clamp(X.FrameLimit + D, 0, 3); });
	AddRow(LOCTEXT("VSync", "V-Sync"), [S, OnOff]() { return OnOff(S().bVSync); }, [](FHeistSettings& X, int32) { X.bVSync = !X.bVSync; });
	AddRow(LOCTEXT("Sens", "Mouse sensitivity"), [S]() { return FText::AsNumber(S().MouseSensitivity, &FNumberFormattingOptions().SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1)); },
		[](FHeistSettings& X, int32 D) { X.MouseSensitivity = FMath::Clamp(FMath::RoundToFloat((X.MouseSensitivity + 0.1f * D) * 10.f) / 10.f, 0.2f, 3.f); });
	AddRow(LOCTEXT("Invert", "Invert vertical look"), [S, OnOff]() { return OnOff(S().bInvertY); }, [](FHeistSettings& X, int32) { X.bInvertY = !X.bInvertY; });
	AddRow(LOCTEXT("Fov", "Field of view"), [S]() { return FText::FromString(FString::Printf(TEXT("%.0f°"), S().FieldOfView)); },
		[](FHeistSettings& X, int32 D) { X.FieldOfView = FMath::Clamp(X.FieldOfView + 5.f * D, 60.f, 110.f); });
	AddRow(LOCTEXT("ShowCtl", "Show controls panel"), [S, OnOff]() { return OnOff(S().bShowControls); }, [](FHeistSettings& X, int32) { X.bShowControls = !X.bShowControls; });
	AddRow(LOCTEXT("ShowFps", "Show frame rate"), [S, OnOff]() { return OnOff(S().bShowFps); }, [](FHeistSettings& X, int32) { X.bShowFps = !X.bShowFps; });

	return SNew(SBox).WidthOverride(640.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
			[
				SNew(STextBlock).Text(LOCTEXT("SettingsHdr", "SETTINGS")).Font(HeistStyle::Font("Bold", 13, 120)).ColorAndOpacity(HeistStyle::Turquoise)
			]
			+ SVerticalBox::Slot().AutoHeight()[Rows]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(LOCTEXT("SettingsNote", "Changes apply right away and count for both save slots."))
				.Font(HeistStyle::Font("Regular", 12)).ColorAndOpacity(HeistStyle::Dim)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 22.f, 0.f, 0.f)
			[
				HeistMenu::MakeSmallButton(LOCTEXT("Back", "BACK"), [this]() { ShowPage(EPage::Main); }, true, 140.f)
			]
		];
}

TSharedRef<SWidget> SHeistPauseMenu::MakeControls()
{
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (const TPair<FText, FText>& Pair : SHeistHUD::ControlList())
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(130.f)[SNew(STextBlock).Text(Pair.Key).Font(HeistStyle::Font("Bold", 15, 80)).ColorAndOpacity(HeistStyle::Bone)]]
			+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Text(Pair.Value).Font(HeistStyle::Font("Regular", 15)).ColorAndOpacity(HeistStyle::Mist)]
		];
	}
	return SNew(SBox).WidthOverride(640.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
			[
				SNew(STextBlock).Text(LOCTEXT("ControlsHdr", "CONTROLS  ·  KEYBOARD AND MOUSE")).Font(HeistStyle::Font("Bold", 12, 300)).ColorAndOpacity(HeistStyle::Steel)
			]
			+ SVerticalBox::Slot().AutoHeight()[Rows]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(LOCTEXT("PadNote", "A gamepad also works: left stick moves, right stick looks, A jumps, X interacts, Start pauses, Back opens the Journal."))
				.Font(HeistStyle::Font("Regular", 12)).ColorAndOpacity(HeistStyle::Dim).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 22.f, 0.f, 0.f)
			[
				HeistMenu::MakeSmallButton(LOCTEXT("Back2", "BACK"), [this]() { ShowPage(EPage::Main); }, true, 140.f)
			]
		];
}

TSharedRef<SWidget> SHeistPauseMenu::MakeConfirmHigh()
{
	TWeakObjectPtr<AHeistPlayerController> PC = Owner;
	const bool bLumen = FHeistSettings::SupportsLumen();
	const bool bRT = FHeistSettings::SupportsHardwareRayTracing();
	const FText Detail = bRT ? LOCTEXT("HighRT", "This machine supports hardware ray tracing, so High uses it for lighting and reflections.")
		: (bLumen ? LOCTEXT("HighLumen", "Lighting and reflections switch to Lumen. Hardware ray tracing isn't available on this machine, so it stays off.")
			: LOCTEXT("HighNoLumen", "This machine can't run Lumen, so High improves shadows, reflections and draw distance only."));
	return SNew(SBox).WidthOverride(640.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(LOCTEXT("HighQ", "Switch to High?")).Font(HeistStyle::Font("Bold", 22)).ColorAndOpacity(HeistStyle::Bone)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 6.f)
			[
				SNew(STextBlock).Text(LOCTEXT("HighBody", "High needs a powerful graphics card. Expect a much lower frame rate on laptops and older machines. You can switch back here at any time."))
				.Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::Mist).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 22.f)
			[
				SNew(STextBlock).Text(Detail).Font(HeistStyle::Font("Regular", 12)).ColorAndOpacity(HeistStyle::Dim).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)[HeistMenu::MakeSmallButton(LOCTEXT("UseHigh", "USE HIGH"), [this, PC]()
				{
					if (PC.IsValid())
					{
						FHeistSettings X = PC->GetSettings();
						X.Graphics = EHeistGraphics::High;
						PC->ApplySettings(X);
					}
					ShowPage(EPage::Settings);
				})]
				+ SHorizontalBox::Slot().AutoWidth()[HeistMenu::MakeSmallButton(LOCTEXT("KeepLow", "KEEP LOW"), [this]() { ShowPage(EPage::Settings); })]
			]
		];
}

TSharedRef<SWidget> SHeistPauseMenu::MakeConfirmQuit()
{
	TWeakObjectPtr<AHeistPlayerController> PC = Owner;
	return SNew(SBox).WidthOverride(640.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(LOCTEXT("QuitQ", "Return to the main menu?")).Font(HeistStyle::Font("Bold", 22)).ColorAndOpacity(HeistStyle::Bone)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 22.f)
			[
				SNew(STextBlock).Text(LOCTEXT("QuitBody", "Anything since your last save or autosave will be lost unless you save now."))
				.Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::Mist).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)[HeistMenu::MakeSmallButton(LOCTEXT("SaveQuit", "SAVE AND QUIT"), [PC]() { if (PC.IsValid()) { PC->ReturnToMainMenu(true); } })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)[HeistMenu::MakeSmallButton(LOCTEXT("JustQuit", "QUIT WITHOUT SAVING"), [PC]() { if (PC.IsValid()) { PC->ReturnToMainMenu(false); } })]
				+ SHorizontalBox::Slot().AutoWidth()[HeistMenu::MakeSmallButton(LOCTEXT("Cancel", "CANCEL"), [this]() { ShowPage(EPage::Main); })]
			]
		];
}

#undef LOCTEXT_NAMESPACE
