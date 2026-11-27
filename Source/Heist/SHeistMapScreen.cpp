#include "SHeistMapScreen.h"

#include "HeistPlayerController.h"
#include "HeistStyle.h"
#include "SHeistMapView.h"
#include "SHeistPauseMenu.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HeistMapScreen"

void SHeistMapScreen::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	SAssignNew(View, SHeistMapView).Owner(Owner).bMinimap(false);
	TWeakObjectPtr<AHeistPlayerController> PC = Owner;

	auto Hint = [](const FText& Key, const FText& What)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::White).Padding(FMargin(6.f, 1.f))
				[SNew(STextBlock).Text(Key).Font(HeistStyle::Font("Bold", 10, 40)).ColorAndOpacity(HeistStyle::Black)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 18.f, 0.f)
			[SNew(STextBlock).Text(What).Font(HeistStyle::Font("Bold", 11)).ColorAndOpacity(HeistStyle::Grey)];
	};

	ChildSlot
	[
		SNew(SOverlay)
		// The middle of the screen, not all of it: the game shows above, below and at the sides.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.f, 40.f, 0.f, 0.f)
		[
			SNew(SBox).WidthOverride(1320.f).HeightOverride(760.f)
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			.RenderTransform_Lambda([this]() { return FSlateRenderTransform(FScale2D(FMath::Lerp(0.97f, 1.f, HeistStyle::EaseOutCubic(Time / 0.2f)))); })
			[
				SNew(SBackgroundBlur).BlurStrength(10.f).Padding(0.f)
				[
					SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Black.CopyWithNewOpacity(0.45f)).Padding(FMargin(18.f, 14.f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
							[SNew(STextBlock).Text(LOCTEXT("Title", "PORT ALAMAR")).Font(HeistStyle::Font("BlackItalic", 24, 40)).ColorAndOpacity(HeistStyle::White)]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[HeistMenu::MakeSmallButton(LOCTEXT("Close", "CLOSE"), [PC]() { if (PC.IsValid()) { PC->CloseMap(); } }, true, 110.f)]
						]
						+ SVerticalBox::Slot().FillHeight(1.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Black.CopyWithNewOpacity(0.6f)).Padding(1.f)[View.ToSharedRef()]]
							+ SHorizontalBox::Slot().AutoWidth().Padding(14.f, 0.f, 0.f, 0.f)
							[
								SNew(SBox).WidthOverride(270.f)[SAssignNew(Legend, SVerticalBox)]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()[Hint(LOCTEXT("KDrag", "Drag"), LOCTEXT("Pan", "Move the map"))]
							+ SHorizontalBox::Slot().AutoWidth()[Hint(LOCTEXT("KWheel", "Wheel"), LOCTEXT("Zoom", "Zoom"))]
							+ SHorizontalBox::Slot().AutoWidth()[Hint(LOCTEXT("KRight", "Right-click"), LOCTEXT("Way", "Set or remove a waypoint"))]
							+ SHorizontalBox::Slot().AutoWidth()[Hint(LOCTEXT("KM", "M"), LOCTEXT("CloseHint", "Close"))]
						]
					]
				]
			]
		]
	];
	RebuildLegend();
}

void SHeistMapScreen::RebuildLegend()
{
	if (!Legend.IsValid()) { return; }
	Legend->ClearChildren();
	TArray<FHeistMapMarker> Markers;
	HeistMap::CollectMarkers(Owner.Get(), Markers);
	Markers.Sort([](const FHeistMapMarker& A, const FHeistMapMarker& B) { return A.Priority > B.Priority; });
	TWeakPtr<SHeistMapView> WeakView = View;
	TWeakObjectPtr<AHeistPlayerController> PC = Owner;
	FText LastCat;
	for (const FHeistMapMarker& M : Markers)
	{
		if (!M.Category.EqualTo(LastCat))
		{
			LastCat = M.Category;
			Legend->AddSlot().AutoHeight().Padding(0.f, Legend->NumSlots() == 0 ? 0.f : 12.f, 0.f, 4.f)
			[SNew(STextBlock).Text(M.Category.ToUpper()).Font(HeistStyle::Font("Bold", 11, 120)).ColorAndOpacity(HeistStyle::Turquoise)];
		}
		const FVector2D Where = M.World;
		const FLinearColor Dot = M.bHollow ? HeistStyle::Grey : M.Fill;
		Legend->AddSlot().AutoHeight().Padding(0.f, 1.f)
		[
			SNew(SButton).ButtonStyle(&HeistMenu::InvisibleButton())
			.OnClicked_Lambda([WeakView, Where]() { if (TSharedPtr<SHeistMapView> V = WeakView.Pin()) { V->FocusOn(Where); } return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Black.CopyWithNewOpacity(0.55f)).Padding(FMargin(10.f, 7.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
					[SNew(SBox).WidthOverride(10.f).HeightOverride(10.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(Dot)]]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[SNew(STextBlock).Text(M.Label).AutoWrapText(true).Font(HeistStyle::Font("Bold", 12)).ColorAndOpacity(HeistStyle::White)]
				]
			]
		];
	}
	Legend->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[HeistMenu::MakeSmallButton(LOCTEXT("Me", "FIND ME"), [WeakView, PC]()
		{
			if (TSharedPtr<SHeistMapView> V = WeakView.Pin(); V && PC.IsValid() && PC->GetPawn()) { V->FocusOn(FVector2D(PC->GetPawn()->GetActorLocation())); }
		}, true, 126.f)]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[HeistMenu::MakeSmallButton(LOCTEXT("ZoomIn", "IN"), [WeakView]() { if (TSharedPtr<SHeistMapView> V = WeakView.Pin()) { V->Zoom(1.3f); } }, true, 56.f)]
		+ SHorizontalBox::Slot().AutoWidth()[HeistMenu::MakeSmallButton(LOCTEXT("ZoomOut", "OUT"), [WeakView]() { if (TSharedPtr<SHeistMapView> V = WeakView.Pin()) { V->Zoom(1.f / 1.3f); } }, true, 78.f)]
	];
	if (PC.IsValid() && PC->HasWaypoint())
	{
		Legend->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[HeistMenu::MakeSmallButton(LOCTEXT("ClearWay", "REMOVE WAYPOINT"), [PC]() { if (PC.IsValid()) { PC->ClearWaypoint(); } }, true, 196.f)];
	}
}

void SHeistMapScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	Time += InDeltaTime;
	// Rebuild the legend when its contents change (a waypoint set, a mission advanced).
	LegendAge += InDeltaTime;
	if (LegendAge > 0.25f)
	{
		LegendAge = 0.f;
		TArray<FHeistMapMarker> Markers;
		HeistMap::CollectMarkers(Owner.Get(), Markers);
		FString Key;
		for (const FHeistMapMarker& M : Markers) { Key += M.Label.ToString() + TEXT("|"); }
		if (Key != LegendKey) { LegendKey = Key; RebuildLegend(); }
	}
}

FReply SHeistMapScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::M || K == EKeys::Escape || K == EKeys::BackSpace)
	{
		if (Owner.IsValid()) { Owner->CloseMap(); }
		return FReply::Handled();
	}
	if (K == EKeys::Add || K == EKeys::Equals) { View->Zoom(1.25f); return FReply::Handled(); }
	if (K == EKeys::Subtract || K == EKeys::Hyphen) { View->Zoom(0.8f); return FReply::Handled(); }
	return FReply::Unhandled();
}

#undef LOCTEXT_NAMESPACE
