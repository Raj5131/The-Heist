#include "SHeistLoadingScreen.h"

#include "HeistStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HeistLoading"

void SHeistLoadingScreen::Construct(const FArguments& InArgs)
{
	Progress = InArgs._Progress;
	Opacity = InArgs._Opacity;
	Shown = InArgs._StartProgress;

	auto Faded = [this](const FLinearColor& C) { return TAttribute<FSlateColor>::CreateLambda([this, C]() { return FSlateColor(C.CopyWithNewOpacity(C.A * Opacity.Get())); }); };

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(HeistStyle::Solid())
		.BorderBackgroundColor_Lambda([this]() { return HeistStyle::Black.CopyWithNewOpacity(Opacity.Get()); })
		.Padding(0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.f)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(InArgs._Heading).Font(HeistStyle::Font("BlackItalic", 46, 60)).ColorAndOpacity(Faded(HeistStyle::White))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 34.f)
			[
				SNew(STextBlock).Text(InArgs._Subheading).Font(HeistStyle::Font("Bold", 13, 80)).ColorAndOpacity(Faded(HeistStyle::Turquoise))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBox).WidthOverride(BarWidth).HeightOverride(4.f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor_Lambda([this]() { return HeistStyle::White.CopyWithNewOpacity(0.12f * Opacity.Get()); })]
					+ SOverlay::Slot().HAlign(HAlign_Left)
					[
						SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(BarWidth * Shown); })
						[
							SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor_Lambda([this]() { return HeistStyle::Turquoise.CopyWithNewOpacity(Opacity.Get()); })
						]
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(BarWidth)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(STextBlock).Text(LOCTEXT("Loading", "LOADING")).Font(HeistStyle::Font("Bold", 11, 120)).ColorAndOpacity(Faded(HeistStyle::Grey))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock)
						.Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Shown * 100.f))); })
						.Font(HeistStyle::Font("Bold", 11, 120)).ColorAndOpacity(Faded(HeistStyle::Mist))
					]
				]
			]
			+ SVerticalBox::Slot().FillHeight(1.f)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 64.f)
			[
				SNew(SBox).WidthOverride(760.f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return CurrentTip(); })
					.Font(HeistStyle::Font("Italic", 13))
					.ColorAndOpacity(Faded(HeistStyle::Mist))
					.Justification(ETextJustify::Center)
					.AutoWrapText(true)
				]
			]
		]
	];
}

void SHeistLoadingScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	Time += InDeltaTime;
	const float Target = FMath::Clamp(Progress.Get(), 0.f, 1.f);
	// Ease toward the real value, never backwards.
	Shown = FMath::Max(Shown, FMath::FInterpConstantTo(Shown, Target, FMath::Min(InDeltaTime, 0.1f), 0.9f));
}

FText SHeistLoadingScreen::CurrentTip() const
{
	// Overheard Port Alamar: radio, street talk and signs, not instructions.
	static const FText Tips[] = {
		LOCTEXT("Tip1", "WPRT 98.1: \"...and the county says the last of the Delphine tarps come down by spring. They said that last spring, too.\""),
		LOCTEXT("Tip2", "Overheard on Avenida Flores: \"Café Marisol still pours the best colada on the Gulf. Don't let the new places tell you different.\""),
		LOCTEXT("Tip3", "Calusa Transit route 12 runs every forty minutes. Every forty-five, if you ask anyone who rides it."),
		LOCTEXT("Tip4", "Billboard, Avenida Flores: \"Meridian Shores. Rebuilding Port Alamar, together.\" Spray-painted underneath: \"TOGETHER WITH WHO?\""),
		LOCTEXT("Tip5", "Channel 7 First Alert is watching a tropical wave off the Yucatán. Keep one eye on the sky this week."),
		LOCTEXT("Tip6", "Rosa Quintero, to anyone who'll listen: \"Nobody's on a clock in this neighborhood. Except the bank.\""),
	};
	return Tips[FMath::FloorToInt(Time / 6.f) % UE_ARRAY_COUNT(Tips)];
}

#undef LOCTEXT_NAMESPACE
