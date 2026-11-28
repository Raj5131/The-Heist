#include "SHeistCarPicker.h"

#include "Framework/Application/SlateApplication.h"
#include "HeistPlayerController.h"
#include "HeistStyle.h"
#include "HeistVehicles.h"
#include "SHeistPauseMenu.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HeistCarPicker"

namespace HeistCarPicker
{
	constexpr int32 Columns = 4;

	const FButtonStyle& PlainButton()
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
}

void SHeistCarPicker::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;

	// Classes in the order they first appear in the catalog, each with its cars.
	TArray<FString> Classes;
	for (const FHeistVehicleSpec& S : HeistVehicles::All()) { Classes.AddUnique(S.Class); }
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (const FString& Class : Classes)
	{
		List->AddSlot().AutoHeight().Padding(0.f, 18.f, 0.f, 8.f)
		[
			SNew(STextBlock).Text(FText::FromString(Class.ToUpper())).Font(HeistStyle::Font("Bold", 12, 260)).ColorAndOpacity(HeistStyle::Turquoise)
		];
		TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(5.f));
		int32 N = 0;
		for (const FHeistVehicleSpec& S : HeistVehicles::All())
		{
			if (S.Class != Class) { continue; }
			Grid->AddSlot(N % HeistCarPicker::Columns, N / HeistCarPicker::Columns)[MakeCard(S.Id)];
			++N;
		}
		for (; N % HeistCarPicker::Columns != 0; ++N) { Grid->AddSlot(N % HeistCarPicker::Columns, N / HeistCarPicker::Columns)[SNew(SBox).WidthOverride(250.f)]; }
		List->AddSlot().AutoHeight()[Grid];
	}

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Black.CopyWithNewOpacity(0.72f))]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Fill).Padding(0.f, 50.f)
		[
			SNew(SBox).WidthOverride(1100.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Bottom)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text(LOCTEXT("Title", "GARAGE")).Font(HeistStyle::Font("BlackItalic", 44, 40)).ColorAndOpacity(HeistStyle::White)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text(FText::Format(LOCTEXT("Sub", "Admin  ·  {0} cars  ·  pick one and it's parked in front of you"), FText::AsNumber(HeistVehicles::All().Num())))
							.Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::Grey)
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
					[
						HeistMenu::MakeSmallButton(LOCTEXT("Close", "CLOSE  (B)"), [this]() { if (Owner.IsValid()) { Owner->CloseCarPicker(); } }, true, 0.f)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 4.f)
				[
					SNew(SBox).WidthOverride(64.f).HeightOverride(4.f).HAlign(HAlign_Left)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(HeistStyle::Turquoise)]
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SScrollBox) + SScrollBox::Slot()[List]
				]
			]
		]
	];
}

TSharedRef<SWidget> SHeistCarPicker::MakeCard(FName ModelId)
{
	const FHeistVehicleSpec* S = HeistVehicles::Find(ModelId);
	const FString Make = S ? S->Make.ToUpper() : FString();
	const FString Model = S ? S->Model : ModelId.ToString();
	const FString Drive = !S ? FString() : (S->Drive == EHeistDrive::AWD ? TEXT("AWD") : (S->Drive == EHeistDrive::FWD ? TEXT("FWD") : TEXT("RWD")));
	const FString Stats = S ? FString::Printf(TEXT("%d km/h  ·  %d kW  ·  %s%s"), S->TopSpeedKmh, S->PowerKW, *Drive, S->bElectric ? TEXT("  ·  EV") : TEXT("")) : FString();

	// Black glass at rest; selected it turns white with black type, a turquoise edge, a small pop.
	TSharedPtr<SButton> Button;
	SAssignNew(Button, SButton).ButtonStyle(&HeistCarPicker::PlainButton())
		.OnClicked_Lambda([this, ModelId]()
		{
			if (Owner.IsValid()) { Owner->SpawnCarInFront(ModelId); Owner->CloseCarPicker(); }
			return FReply::Handled();
		});
	TWeakPtr<SButton> Weak = Button;
	TSharedRef<float> Sel = MakeShared<float>(0.f);
	auto Ink = [Sel](const FLinearColor& Rest) { return [Sel, Rest]() { return FSlateColor(FLinearColor::LerpUsingHSV(Rest, HeistStyle::Black, *Sel)); }; };
	Button->SetContent(
		SNew(SBorder)
		.BorderImage(HeistStyle::Solid())
		.BorderBackgroundColor_Lambda([Sel]() { return FLinearColor::LerpUsingHSV(HeistStyle::Black.CopyWithNewOpacity(0.8f), HeistStyle::White, *Sel); })
		.Padding(0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(4.f)[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor_Lambda([Sel]() { return HeistStyle::Turquoise.CopyWithNewOpacity(*Sel); })]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(14.f, 10.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(FText::FromString(Make)).Font(HeistStyle::Font("Bold", 10, 160)).ColorAndOpacity_Lambda(Ink(HeistStyle::Turquoise))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(FText::FromString(Model)).Font(HeistStyle::Font("Black", 19, 10)).ColorAndOpacity_Lambda(Ink(HeistStyle::White))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text(FText::FromString(Stats)).Font(HeistStyle::Font("Regular", 11)).ColorAndOpacity_Lambda(Ink(HeistStyle::Grey))
				]
			]
		]);
	return SNew(SBox)
		.WidthOverride(250.f)
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		.RenderTransform_Lambda([Weak, Sel]()
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			const bool bOn = B && (B->IsHovered() || B->HasKeyboardFocus());
			const float Dt = FMath::Min(FSlateApplication::Get().GetDeltaTime(), 0.05f);
			*Sel = FMath::Clamp(*Sel + (bOn ? Dt / 0.14f : -Dt / 0.12f), 0.f, 1.f);
			return FSlateRenderTransform(FScale2D(1.f + 0.04f * (*Sel > 0.f ? HeistStyle::EaseOutBack(*Sel) : 0.f)));
		})
		[Button.ToSharedRef()];
}

FReply SHeistCarPicker::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		if (Owner.IsValid()) { Owner->CloseCarPicker(); }
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE
