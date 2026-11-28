#include "SHeistStartScreen.h"

#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "HeistCampaignSubsystem.h"
#include "HeistStyle.h"
#include "SHeistLoadingScreen.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HeistStart"

namespace HeistStart
{
	const TCHAR* TitlePath = TEXT("/Game/Art/UI/T_HeistTitle.T_HeistTitle");
	const TCHAR* VignettePath = TEXT("/Game/Art/UI/T_Vignette.T_Vignette");
	constexpr float TitleWidth = 1180.f;
	constexpr float TitleAspect = 4.f; // T_HeistTitle is 2048 x 512
	constexpr float CardWidth = 620.f;
	constexpr float CardHeight = 392.f;
	const TCHAR* BuildLabel = TEXT("BUILD 0.4  ·  PRE-ALPHA");
}

void SHeistStartScreen::Construct(const FArguments& InArgs)
{
	Campaign = InArgs._Campaign;
	OnLoadingStarted = InArgs._OnLoadingStarted;
	OnEnterWorld = InArgs._OnEnterWorld;
	WorldLoadProgress = InArgs._WorldLoadProgress;
	if (InArgs._VaultDuration > 0.f) { VaultDuration = InArgs._VaultDuration; }

	if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, HeistStart::TitlePath))
	{
		TitleTexture.Reset(Texture);
		TitleBrush.SetResourceObject(Texture);
		TitleBrush.ImageSize = FVector2D(HeistStart::TitleWidth, HeistStart::TitleWidth / HeistStart::TitleAspect);
		TitleBrush.DrawAs = ESlateBrushDrawType::Image;
	}
	if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, HeistStart::VignettePath))
	{
		VignetteTexture.Reset(Texture);
		VignetteBrush.SetResourceObject(Texture);
		VignetteBrush.ImageSize = FVector2D(1024.f, 1024.f);
		VignetteBrush.DrawAs = ESlateBrushDrawType::Image;
	}

	// Buttons draw their own fill (black at rest, white when selected; see MakeButton).
	ButtonStyle = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
	ButtonStyle.SetNormal(*HeistStyle::None());
	ButtonStyle.SetHovered(*HeistStyle::None());
	ButtonStyle.SetPressed(*HeistStyle::None());
	ButtonStyle.SetDisabled(*HeistStyle::None());
	ButtonStyle.SetNormalPadding(FMargin(0.f));
	ButtonStyle.SetPressedPadding(FMargin(0.f));

	// Cards draw their own frame (it changes with selection), so the button itself is invisible.
	CardStyle = ButtonStyle;
	CardStyle.SetNormal(*HeistStyle::None());
	CardStyle.SetHovered(*HeistStyle::None());
	CardStyle.SetPressed(*HeistStyle::None());
	CardBrush = FSlateRoundedBoxBrush(HeistStyle::Black.CopyWithNewOpacity(0.78f), 0.f);
	CardHoverBrush = FSlateRoundedBoxBrush(HeistStyle::Black.CopyWithNewOpacity(0.86f), 0.f, HeistStyle::White.CopyWithNewOpacity(0.5f), 1.f);
	CardSelectedBrush = FSlateRoundedBoxBrush(HeistStyle::Black.CopyWithNewOpacity(0.9f), 0.f, HeistStyle::Turquoise, 3.f);

	TSharedRef<SWidget> VignetteLayer = VignetteTexture.IsValid()
		? StaticCastSharedRef<SWidget>(SNew(SImage).Image(&VignetteBrush).Visibility(EVisibility::HitTestInvisible)
			.ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, Page == EPage::Slots ? 1.f : 0.75f); }))
		: StaticCastSharedRef<SWidget>(SNew(SSpacer));

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[VignetteLayer]
		// Dim the vault behind the slot cards so their text reads cleanly.
		+ SOverlay::Slot()
		[
			SNew(SBorder).Visibility(EVisibility::HitTestInvisible).BorderImage(HeistStyle::Solid())
			.BorderBackgroundColor_Lambda([this]() { return FLinearColor(0.f, 0.f, 0.f, 0.45f * PageAlpha(EPage::Slots)); })
		]
		+ SOverlay::Slot()[MakeTitlePage()]
		+ SOverlay::Slot()[MakeSlotsPage()]
		+ SOverlay::Slot()[MakeDeleteDialog()]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)[MakeFooter()]
		+ SOverlay::Slot()
		[
			SAssignNew(LoadingCard, SHeistLoadingScreen)
			.Visibility_Lambda([this]() { return Page == EPage::Loading ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.Heading(LOCTEXT("City", "PORT ALAMAR"))
			.Subheading_Lambda([this]() { return LoadingSubheading; })
			.Opacity_Lambda([this]() { return Page == EPage::Loading ? FMath::Clamp((PageElapsed - (VaultDuration - 0.7f)) / 0.6f, 0.f, 1.f) : 0.f; })
			.Progress_Lambda([this]() { return LoadingTarget(); })
		]
		// Fade in from black on launch.
		+ SOverlay::Slot()
		[
			SNew(SBorder).Visibility(EVisibility::HitTestInvisible).BorderImage(HeistStyle::Solid())
			.BorderBackgroundColor_Lambda([this]() { return FLinearColor(0.f, 0.f, 0.f, 1.f - FMath::Clamp(Elapsed / 0.8f, 0.f, 1.f)); })
		]
	];
	RebuildCards();
	ShowPage(EPage::Title);
}

void SHeistStartScreen::RebuildCards()
{
	if (!CardsHost.IsValid()) { return; }
	CardsHost->SetContent(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 22.f, 0.f)[MakeSlotCard(0)]
		+ SHorizontalBox::Slot().AutoWidth().Padding(22.f, 0.f, 0.f, 0.f)[MakeSlotCard(1)]);
}

bool SHeistStartScreen::CanDeleteSelected() const
{
	const UHeistCampaignSubsystem* C = Campaign.Get();
	return Page == EPage::Slots && SelectedSlot != INDEX_NONE && C && C->GetSlotInfo(SelectedSlot).bUsed;
}

void SHeistStartScreen::AskDelete()
{
	if (CanDeleteSelected()) { bAskDelete = true; }
}

void SHeistStartScreen::DeleteSelected()
{
	UHeistCampaignSubsystem* C = Campaign.Get();
	if (!bAskDelete || !C || !CanDeleteSelected()) { bAskDelete = false; return; }
	bAskDelete = false;
	C->DeleteSlot(SelectedSlot);
	RebuildCards();
}

TSharedRef<SWidget> SHeistStartScreen::MakeDeleteDialog()
{
	// Over the slot cards: dark veil, a black card with a deep red rule, what will be lost, two buttons.
	return SNew(SBorder)
		.Visibility_Lambda([this]() { return bAskDelete && Page == EPage::Slots ? EVisibility::Visible : EVisibility::Collapsed; })
		.BorderImage(HeistStyle::Solid())
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.7f))
		.HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(HeistStyle::Solid())
			.BorderBackgroundColor(HeistStyle::Black.CopyWithNewOpacity(0.96f))
			.Padding(FMargin(44.f, 36.f))
			[
				SNew(SBox).WidthOverride(560.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(HeistStyle::Font("BlackItalic", 30, 40)).ColorAndOpacity(HeistStyle::White)
						.Text_Lambda([this]() { return FText::Format(LOCTEXT("DeleteTitle", "DELETE SLOT {0}?"), FText::FromString(UHeistCampaignSubsystem::SlotLetter(FMath::Max(0, SelectedSlot)))); })
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 10.f, 0.f, 18.f)
					[
						SNew(SBox).WidthOverride(64.f).HeightOverride(4.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::DeepRed)]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(HeistStyle::Font("Regular", 15)).ColorAndOpacity(HeistStyle::Mist).AutoWrapText(true)
						.Text_Lambda([this]()
						{
							const UHeistCampaignSubsystem* C = Campaign.Get();
							const FHeistSlotInfo Info = C && SelectedSlot != INDEX_NONE ? C->GetSlotInfo(SelectedSlot) : FHeistSlotInfo();
							return FText::Format(LOCTEXT("DeleteBody", "{0}, {1} played. This save is gone for good once you delete it. There's no undo."),
								FText::FromString(Info.MissionTitle.IsEmpty() ? FString(TEXT("Your progress")) : Info.MissionTitle),
								FText::FromString(HeistStyle::FormatPlayTime(Info.PlayTimeSeconds)));
						})
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 30.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
						[
							MakeButton(LOCTEXT("Cancel", "CANCEL"), [this]() { bAskDelete = false; }, 170.f, 48.f, 14)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							MakeButton(LOCTEXT("DeleteForGood", "DELETE"), [this]() { DeleteSelected(); }, 170.f, 48.f, 14, true, true)
						]
					]
				]
			]
		];
}

void SHeistStartScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	Elapsed += InDeltaTime;
	PageElapsed += InDeltaTime;
	// Hand off once the vault is open and the bar has reached the front end's share.
	if (Page == EPage::Loading && !bHandedOff && PageElapsed > VaultDuration + 0.3f && LoadingCard.IsValid()
		&& LoadingCard->GetDisplayedProgress() >= HandOffProgress - 0.005f)
	{
		bHandedOff = true;
		OnEnterWorld.ExecuteIfBound();
	}
}

float SHeistStartScreen::LoadingTarget() const
{
	if (Page != EPage::Loading) { return 0.f; }
	// Paced by the vault animation, but never ahead of the real map prefetch.
	const float ByTime = HandOffProgress * FMath::Clamp(PageElapsed / (VaultDuration + 0.3f), 0.f, 1.f);
	const float ByLoad = 0.08f + (HandOffProgress - 0.08f) * FMath::Clamp(WorldLoadProgress.Get(), 0.f, 1.f);
	return FMath::Min(ByTime, ByLoad);
}

FReply SHeistStartScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Page == EPage::Title && (Key == EKeys::Enter || Key == EKeys::SpaceBar))
	{
		ShowPage(EPage::Slots);
		return FReply::Handled();
	}
	if (Page == EPage::Slots)
	{
		if (bAskDelete)
		{
			if (Key == EKeys::Escape || Key == EKeys::BackSpace || Key == EKeys::N) { bAskDelete = false; }
			return FReply::Handled();
		}
		if (Key == EKeys::Delete) { AskDelete(); return FReply::Handled(); }
		if (Key == EKeys::Left || Key == EKeys::A) { SelectSlot(0); return FReply::Handled(); }
		if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::B) { SelectSlot(1); return FReply::Handled(); }
		if (Key == EKeys::Enter && SelectedSlot != INDEX_NONE) { Confirm(); return FReply::Handled(); }
		if (Key == EKeys::Escape || Key == EKeys::BackSpace) { ShowPage(EPage::Title); return FReply::Handled(); }
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

float SHeistStartScreen::PageAlpha(EPage ForPage) const
{
	if (Page == ForPage) { return FMath::Clamp(PageElapsed / 0.3f, 0.f, 1.f); }
	return 0.f;
}

float SHeistStartScreen::TitleAlpha() const
{
	float Alpha = FMath::Clamp((Elapsed - 0.25f) / 0.35f, 0.f, 1.f);
	// A brief glitch every few seconds, like a failing sign.
	if (FMath::Fmod(Elapsed, 4.3f) > 4.18f) { Alpha *= 0.55f; }
	return Alpha;
}

FSlateRenderTransform SHeistStartScreen::TitleTransform() const
{
	// Slams in from the left with a slight overshoot, then holds.
	const float T = FMath::Clamp((Elapsed - 0.25f) / 0.6f, 0.f, 1.f);
	const float Ease = HeistStyle::EaseOutBack(T);
	const float Scale = FMath::Lerp(1.35f, 1.f, Ease);
	float OffsetX = FMath::Lerp(-260.f, 0.f, Ease);
	if (FMath::Fmod(Elapsed, 4.3f) > 4.18f) { OffsetX += 9.f * FMath::Sin(Elapsed * 140.f); }
	return FSlateRenderTransform(FScale2D(Scale), FVector2D(OffsetX, 0.f));
}

TSharedRef<SWidget> SHeistStartScreen::MakeTitle()
{
	TSharedRef<SWidget> Logo = TitleTexture.IsValid()
		? StaticCastSharedRef<SWidget>(SNew(SImage).Image(&TitleBrush).ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, TitleAlpha()); }))
		: StaticCastSharedRef<SWidget>(SNew(STextBlock) // fallback if the texture has not been imported
			.Text(LOCTEXT("TitleFallback", "THE HEIST"))
			.Font(HeistStyle::Font("BlackItalic", 96, 60))
			.ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, TitleAlpha()); }));

	return SNew(SBox)
		.WidthOverride(HeistStart::TitleWidth)
		.HeightOverride(HeistStart::TitleWidth / HeistStart::TitleAspect)
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		.RenderTransform_Lambda([this]() { return TitleTransform(); })
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[Logo]
		];
}

TSharedRef<SWidget> SHeistStartScreen::MakeButton(const FText& Label, TFunction<void()> Action, float Width, float Height, int32 FontSize, TAttribute<bool> Enabled, bool bDanger)
{
	// bDanger: deep red edge and fill when selected, white type (for DELETE).
	const FLinearColor Fill = bDanger ? HeistStyle::DeepRed : HeistStyle::White;
	const FLinearColor Edge = bDanger ? HeistStyle::White : HeistStyle::Turquoise;
	const FLinearColor TypeOn = bDanger ? HeistStyle::White : HeistStyle::Black;
	// Black box with white type; selected (hover or keyboard focus) it fills white with black type,
	// a turquoise edge slides in and it grows a little with a short pop.
	TSharedPtr<SButton> Button;
	SAssignNew(Button, SButton)
		.ButtonStyle(&ButtonStyle)
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		.IsEnabled(Enabled)
		.OnClicked_Lambda([Action]() { Action(); return FReply::Handled(); });
	TWeakPtr<SButton> Weak = Button;
	TSharedRef<float> Sel = MakeShared<float>(0.f);
	Button->SetContent(
		SNew(SBorder)
		.BorderImage(HeistStyle::Solid())
		.BorderBackgroundColor_Lambda([Weak, Sel, Fill]()
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			const FLinearColor Rest = HeistStyle::Black.CopyWithNewOpacity(B && !B->IsEnabled() ? 0.4f : 0.8f);
			return FLinearColor::LerpUsingHSV(Rest, Fill, *Sel);
		})
		.Padding(0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(5.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor_Lambda([Sel, Edge]() { return Edge.CopyWithNewOpacity(*Sel); })]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.f, 0.f, 5.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(HeistStyle::Font("Bold", FontSize, 80))
				.ColorAndOpacity_Lambda([Weak, Sel, TypeOn, bDanger]()
				{
					const TSharedPtr<SButton> B = Weak.Pin();
					if (B && !B->IsEnabled()) { return FSlateColor(HeistStyle::White.CopyWithNewOpacity(0.3f)); }
					const FLinearColor Rest = bDanger ? FLinearColor::LerpUsingHSV(HeistStyle::DeepRed, HeistStyle::White, 0.35f) : HeistStyle::White;
					return FSlateColor(FLinearColor::LerpUsingHSV(Rest, TypeOn, *Sel));
				})
			]
		]);

	return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		.RenderTransform_Lambda([Weak, Sel]()
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			const bool bOn = B && B->IsEnabled() && (B->IsHovered() || B->HasKeyboardFocus());
			const float Dt = FMath::Min(FSlateApplication::Get().GetDeltaTime(), 0.05f);
			*Sel = FMath::Clamp(*Sel + (bOn ? Dt / 0.16f : -Dt / 0.12f), 0.f, 1.f);
			const float Pop = *Sel > 0.f ? HeistStyle::EaseOutBack(*Sel) : 0.f;
			return FSlateRenderTransform(FScale2D((B && B->IsPressed() ? 0.98f : 1.f) * (1.f + 0.06f * Pop)));
		})
		[Button.ToSharedRef()];
}

TSharedRef<SWidget> SHeistStartScreen::MakeTitlePage()
{
	TSharedRef<SWidget> Play = MakeButton(LOCTEXT("Play", "PLAY"), [this]() { ShowPage(EPage::Slots); }, 280.f, 64.f, 22);
	PlayButton = Play;
	return SNew(SBox)
		.Visibility_Lambda([this]() { return Page == EPage::Title ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SSpacer)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[MakeTitle()]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 18.f, 0.f, 0.f)
			[
				SNew(SBorder).BorderImage(HeistStyle::None()).Padding(0.f)
				// PLAY waits for the title to land.
				.ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp((Elapsed - 0.75f) / 0.35f, 0.f, 1.f) * PageAlpha(EPage::Title)); })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Play]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 0.f)
					[
						MakeButton(LOCTEXT("Quit", "QUIT"), []() { FPlatformMisc::RequestExit(false); }, 180.f, 44.f, 14)
					]
				]
			]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SSpacer)]
		];
}

TSharedRef<SWidget> SHeistStartScreen::MakeSlotsPage()
{
	FSlateBrush* SmallTitle = &TitleBrush;
	return SNew(SBorder)
		.BorderImage(HeistStyle::None())
		.Padding(0.f)
		.Visibility_Lambda([this]() { return Page == EPage::Slots ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		.ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, PageAlpha(EPage::Slots)); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SSpacer)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				TitleTexture.IsValid()
					? StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(440.f).HeightOverride(110.f)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SImage).Image(SmallTitle)]])
					: StaticCastSharedRef<SWidget>(SNew(SSpacer))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 30.f)
			[
				SNew(STextBlock).Text(LOCTEXT("SelectSlot", "CHOOSE A SAVE SLOT")).Font(HeistStyle::Font("Bold", 15, 140)).ColorAndOpacity(HeistStyle::Mist)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SAssignNew(CardsHost, SBox)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 40.f, 0.f, 0.f)
			[
				MakeButton(LOCTEXT("Confirm", "CONFIRM"), [this]() { Confirm(); }, 340.f, 66.f, 22,
					TAttribute<bool>::CreateLambda([this]() { return SelectedSlot != INDEX_NONE; }))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Font(HeistStyle::Font("Regular", 13, 60))
				.ColorAndOpacity(HeistStyle::Mist)
				.Text_Lambda([this]()
				{
					if (SelectedSlot == INDEX_NONE) { return LOCTEXT("PickFirst", "Select a slot to continue"); }
					const UHeistCampaignSubsystem* C = Campaign.Get();
					const bool bUsed = C && C->GetSlotInfo(SelectedSlot).bUsed;
					return FText::Format(bUsed ? LOCTEXT("WillLoad", "Continue the game saved in Slot {0}") : LOCTEXT("WillStart", "Start a new game in Slot {0}"),
						FText::FromString(UHeistCampaignSubsystem::SlotLetter(SelectedSlot)));
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 18.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
				[
					MakeButton(LOCTEXT("Back", "BACK"), [this]() { ShowPage(EPage::Title); }, 150.f, 40.f, 12)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
				[
					MakeButton(LOCTEXT("DeleteSave", "DELETE SAVE"), [this]() { AskDelete(); }, 190.f, 40.f, 12,
						TAttribute<bool>::CreateLambda([this]() { return CanDeleteSelected(); }), true)
				]
			]
			+ SVerticalBox::Slot().FillHeight(1.2f)[SNew(SSpacer)]
		];
}

TSharedRef<SWidget> SHeistStartScreen::MakeSlotCard(int32 SlotIndex)
{
	const UHeistCampaignSubsystem* C = Campaign.Get();
	const FHeistSlotInfo Info = C ? C->GetSlotInfo(SlotIndex) : FHeistSlotInfo();
	const FText Letter = FText::FromString(UHeistCampaignSubsystem::SlotLetter(SlotIndex));
	auto Text = [](const FText& T, const char* Face, int32 Size, const FLinearColor& Color, int32 Spacing = 0)
	{
		return SNew(STextBlock).Text(T).Font(HeistStyle::Font(Face, Size, Spacing)).ColorAndOpacity(Color);
	};
	auto Stat = [&Text](const FText& Label, const FText& Value)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Text(Label, "Bold", 10, HeistStyle::Grey, 120)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[Text(Value, "Bold", 19, HeistStyle::Bone)];
	};

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	if (Info.bUsed && Info.bReadable)
	{
		Body->AddSlot().AutoHeight()[Text(FText::FromString(Info.MissionTitle), "Bold", 24, HeistStyle::Bone)];
		Body->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			Text(FText::FromString(FString::Printf(TEXT("%s  ·  %s"), *Info.ModeName, *Info.AreaName)), "Regular", 14, HeistStyle::Mist)
		];
		Body->AddSlot().FillHeight(1.f)[SNew(SSpacer)];
		Body->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[Stat(LOCTEXT("Cash", "CASH"), FText::FromString(HeistStyle::FormatMoney(Info.Cash)))]
			+ SHorizontalBox::Slot().FillWidth(1.f)[Stat(LOCTEXT("PlayTime", "PLAY TIME"), FText::FromString(Info.bLegacy ? TEXT("—") : HeistStyle::FormatPlayTime(Info.PlayTimeSeconds)))]
			+ SHorizontalBox::Slot().FillWidth(1.f)[Stat(LOCTEXT("Story", "STORY"), FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Info.StoryProgress * 100.f))))]
		];
		Body->AddSlot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(4.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Bone.CopyWithNewOpacity(0.1f))]
				+ SOverlay::Slot().HAlign(HAlign_Left)
				[
					SNew(SBox).WidthOverride(FMath::Max(4.f, (HeistStart::CardWidth - 68.f) * Info.StoryProgress))
					[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Steel)]
				]
			]
		];
		Body->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
		[
			Text(FText::FromString(Info.SavedAt.IsEmpty() ? FString(TEXT("Saved by an earlier build")) : FString::Printf(TEXT("Last saved  %s"), *Info.SavedAt)), "Regular", 12, HeistStyle::Dim)
		];
	}
	else
	{
		const bool bBroken = Info.bUsed && !Info.bReadable;
		Body->AddSlot().AutoHeight()[Text(bBroken ? LOCTEXT("Unreadable", "SAVE UNREADABLE") : LOCTEXT("Empty", "EMPTY SLOT"), "Bold", 24, HeistStyle::Bone)];
		Body->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text(bBroken ? LOCTEXT("UnreadableBody", "This file could not be read. Confirming starts a new game in this slot.")
				: LOCTEXT("EmptyBody", "Four years inside. One bus ride home. Port Alamar didn't wait for Eli Navarro."))
			.Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::Mist).AutoWrapText(true)
		];
		Body->AddSlot().FillHeight(1.f)[SNew(SSpacer)];
		Body->AddSlot().AutoHeight()[Text(LOCTEXT("NewGame", "NEW GAME"), "Bold", 15, HeistStyle::Turquoise, 120)];
	}

	TSharedPtr<SButton> Button;
	SAssignNew(Button, SButton)
		.ButtonStyle(&CardStyle)
		.ContentPadding(0.f)
		.OnClicked_Lambda([this, SlotIndex]() { SelectSlot(SlotIndex); return FReply::Handled(); });
	TWeakPtr<SButton> Weak = Button;
	const bool bUsed = Info.bUsed;
	Button->SetContent(
		SNew(SBox).WidthOverride(HeistStart::CardWidth).HeightOverride(HeistStart::CardHeight)
		[
			SNew(SBorder)
			.BorderImage_Lambda([this, SlotIndex, Weak]()
			{
				if (SelectedSlot == SlotIndex) { return &CardSelectedBrush; }
				const TSharedPtr<SButton> B = Weak.Pin();
				return B && B->IsHovered() ? &CardHoverBrush : &CardBrush;
			})
			.Padding(FMargin(34.f, 28.f))
			[
				SNew(SOverlay)
				// Oversized slot letter as a watermark.
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.f, 0.f, -6.f, -58.f)
				[
					SNew(STextBlock).Text(Letter).Font(HeistStyle::Font("BlackItalic", 210))
					.ColorAndOpacity_Lambda([this, SlotIndex]() { return FSlateColor(HeistStyle::Bone.CopyWithNewOpacity(SelectedSlot == SlotIndex ? 0.10f : 0.045f)); })
				]
				+ SOverlay::Slot()
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							Text(FText::Format(LOCTEXT("SlotName", "SLOT {0}"), Letter), "BlackItalic", 26, HeistStyle::White, 60)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock).Font(HeistStyle::Font("Bold", 11, 260))
							.Text_Lambda([this, SlotIndex, bUsed]()
							{
								if (SelectedSlot == SlotIndex) { return LOCTEXT("Selected", "SELECTED"); }
								return bUsed ? LOCTEXT("Saved", "SAVED GAME") : LOCTEXT("Free", "EMPTY");
							})
							.ColorAndOpacity_Lambda([this, SlotIndex]() { return FSlateColor(SelectedSlot == SlotIndex ? HeistStyle::Turquoise : HeistStyle::Grey); })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 22.f)
					[
						SNew(SBox).HeightOverride(1.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Bone.CopyWithNewOpacity(0.12f))]
					]
					+ SVerticalBox::Slot().FillHeight(1.f)[Body]
				]
			]
		]);

	TSharedRef<float> Scale = MakeShared<float>(0.f);
	return SNew(SBox)
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		.RenderTransform_Lambda([this, Weak, Scale, SlotIndex]()
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			// Selected: grows with a short pop (eased overshoot); hovered: a slight lift.
			const float Dt = FMath::Min(FSlateApplication::Get().GetDeltaTime(), 0.05f);
			const bool bSel = SelectedSlot == SlotIndex;
			*Scale = FMath::Clamp(*Scale + (bSel ? Dt / 0.2f : -Dt / 0.15f), 0.f, 1.f);
			const float Hover = B && B->IsHovered() && !bSel ? 0.012f : 0.f;
			return FSlateRenderTransform(FScale2D(1.f + Hover + 0.035f * (*Scale > 0.f ? HeistStyle::EaseOutBack(*Scale) : 0.f)));
		})
		[Button.ToSharedRef()];
}

TSharedRef<SWidget> SHeistStartScreen::MakeFooter()
{
	return SNew(SBorder)
		.BorderImage(HeistStyle::None())
		.Padding(FMargin(40.f, 0.f, 40.f, 28.f))
		.Visibility_Lambda([this]() { return Page == EPage::Loading ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		.ColorAndOpacity_Lambda([this]() { return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp((Elapsed - 1.f) / 0.6f, 0.f, 1.f)); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)
			[
				SNew(STextBlock).Text(FText::FromString(HeistStart::BuildLabel)).Font(HeistStyle::Font("Bold", 10, 240)).ColorAndOpacity(HeistStyle::Dim)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(HeistStyle::Font("Bold", 10, 240)).ColorAndOpacity(HeistStyle::Mist)
				.Text_Lambda([this]()
				{
					return Page == EPage::Slots
						? LOCTEXT("SlotHints", "←  →   SELECT        ENTER   CONFIRM        DEL   DELETE SAVE        ESC   BACK")
						: LOCTEXT("TitleHints", "ENTER   PLAY");
				})
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right)
			[
				SNew(STextBlock).Text(LOCTEXT("Where", "PORT ALAMAR  ·  CALUSA COUNTY, FLORIDA")).Font(HeistStyle::Font("Bold", 10, 240)).ColorAndOpacity(HeistStyle::Dim)
			]
		];
}

#if !UE_BUILD_SHIPPING
TOptional<FVector2D> SHeistStartScreen::DevPlayButtonCenter() const
{
	const TSharedPtr<SWidget> Play = PlayButton.Pin();
	if (Page != EPage::Title || !Play.IsValid()) { return {}; }
	return FVector2D(Play->GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f)));
}
#endif

void SHeistStartScreen::ShowPage(EPage NewPage)
{
	if (NewPage == EPage::Slots && Page != EPage::Slots) { SelectedSlot = INDEX_NONE; }
	bAskDelete = false;
	Page = NewPage;
	PageElapsed = 0.f;
}

void SHeistStartScreen::SelectSlot(int32 SlotIndex)
{
	if (Page != EPage::Slots || SlotIndex < 0 || SlotIndex > 1) { return; }
	SelectedSlot = SlotIndex;
}

void SHeistStartScreen::Confirm()
{
	if (Page != EPage::Slots || SelectedSlot == INDEX_NONE) { return; }
	UHeistCampaignSubsystem* C = Campaign.Get();
	if (!C) { return; }
	const bool bContinue = C->GetSlotInfo(SelectedSlot).bUsed;
	if (!C->BeginSessionInSlot(SelectedSlot))
	{
		UE_LOG(LogTemp, Error, TEXT("Heist: could not open Slot %s"), *UHeistCampaignSubsystem::SlotLetter(SelectedSlot));
		return;
	}
	LoadingSubheading = FText::Format(bContinue ? LOCTEXT("Continuing", "CONTINUING  ·  SLOT {0}") : LOCTEXT("NewIn", "NEW GAME  ·  SLOT {0}"),
		FText::FromString(UHeistCampaignSubsystem::SlotLetter(SelectedSlot)));
	ShowPage(EPage::Loading);
	OnLoadingStarted.ExecuteIfBound();
}

#undef LOCTEXT_NAMESPACE
