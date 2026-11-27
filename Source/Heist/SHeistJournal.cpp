#include "SHeistJournal.h"

#include "Containers/Ticker.h"
#include "HeistPlayerController.h"
#include "HeistStorySubsystem.h"
#include "HeistStyle.h"
#include "SHeistPauseMenu.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HeistJournal"

namespace
{
	const FSlateBrush* JournalPanel()
	{
		static FSlateRoundedBoxBrush Brush = HeistStyle::Panel(0.8f);
		return &Brush;
	}
	TSharedRef<STextBlock> Heading(const FText& T)
	{
		return SNew(STextBlock).Text(T).Font(HeistStyle::Font("Bold", 12, 120)).ColorAndOpacity(HeistStyle::Turquoise);
	}
}

void SHeistJournal::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SBorder).BorderImage(HeistStyle::Solid()).BorderBackgroundColor(FLinearColor(0.f, 0.005f, 0.01f, 0.74f))]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SAssignNew(Host, SBox).WidthOverride(1320.f).HeightOverride(720.f)]
	];
	Rebuild();
}

void SHeistJournal::Rebuild()
{
	TWeakObjectPtr<AHeistPlayerController> PC = Owner;
	Host->SetContent(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Bottom)
			[
				SNew(STextBlock).Text(LOCTEXT("Journal", "JOURNAL")).Font(HeistStyle::Font("BlackItalic", 44, 60)).ColorAndOpacity(HeistStyle::White)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				HeistMenu::MakeSmallButton(LOCTEXT("Close", "CLOSE"), [PC]() { if (PC.IsValid()) { PC->CloseJournal(); } }, true, 150.f)
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 18.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.15f).Padding(0.f, 0.f, 18.f, 0.f)[MakeStoryColumn()]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 18.f, 0.f)[MakeMissionList()]
			+ SHorizontalBox::Slot().FillWidth(0.9f)[MakePlaces()]
		]);
}

TSharedRef<SWidget> SHeistJournal::MakeStoryColumn()
{
	UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	if (!Story) { return SNew(SBox); }
	const bool bFree = Story->GetPlayMode() == EHeistPlayMode::FreeRoam;
	const FHeistMissionDef* Active = Story->GetState().bMissionActive && Story->GetMissions().IsValidIndex(Story->GetState().MissionIndex)
		? &Story->GetMissions()[Story->GetState().MissionIndex] : nullptr;
	const FHeistMissionDef* Next = Story->GetNextMission();
	FText Why;
	const bool bCanStart = Story->CanStartNextMission(&Why);
	TWeakObjectPtr<AHeistPlayerController> PC = Owner;

	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Box->AddSlot().AutoHeight()[Heading(bFree ? LOCTEXT("ModeFree", "FREE ROAM") : LOCTEXT("ModeStory", "STORY"))];
	Box->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 10.f, 0.f, 26.f)
	[
		HeistMenu::MakeSmallButton(bFree ? LOCTEXT("ToStory", "SWITCH TO STORYLINE") : LOCTEXT("ToFree", "SWITCH TO FREE ROAM"), [this, PC, bFree]()
		{
			if (UHeistStorySubsystem* S = PC.IsValid() ? PC->GetStory() : nullptr)
			{
				S->SetPlayMode(bFree ? EHeistPlayMode::Storyline : EHeistPlayMode::FreeRoam);
				// Rebuild next frame: never destroy a button inside its own click handler.
				TWeakPtr<SWidget> WeakThis = AsShared();
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
				{
					if (TSharedPtr<SWidget> Pinned = WeakThis.Pin()) { StaticCastSharedPtr<SHeistJournal>(Pinned)->Rebuild(); }
					return false;
				}));
			}
		})
	];

	// The chapter: number, title, its line.
	if (const FHeistChapterDef* Ch = Story->GetCurrentChapter())
	{
		Box->AddSlot().AutoHeight()[Heading(FText::Format(LOCTEXT("ChapterHdr", "CHAPTER {0}"), FText::AsNumber(Ch->Number)))];
		Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(Ch->Title).Font(HeistStyle::Font("BlackItalic", 34, 20)).ColorAndOpacity(HeistStyle::White)
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 22.f)
		[
			SNew(STextBlock).Text(Ch->Tagline).AutoWrapText(true).Font(HeistStyle::Font("Italic", 14)).ColorAndOpacity(HeistStyle::Grey)
		];
	}
	const FHeistMissionDef* Shown = Active ? Active : Next;
	Box->AddSlot().AutoHeight()[Heading(Active ? LOCTEXT("Current", "NOW") : LOCTEXT("NextHdr", "NEXT"))];
	if (Shown)
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(Shown->Title).Font(HeistStyle::Font("BlackItalic", 30, 20)).ColorAndOpacity(HeistStyle::White)
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(Shown->Synopsis).AutoWrapText(true).Font(HeistStyle::Font("Regular", 15)).ColorAndOpacity(HeistStyle::Bone)
		];
		if (Active && bFree)
		{
			Box->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(STextBlock).AutoWrapText(true).Font(HeistStyle::Font("Regular", 13)).ColorAndOpacity(HeistStyle::Mist)
				.Text(LOCTEXT("Paused", "On hold. Switch back to pick it up where you left it."))
			];
		}
	}
	if (!Active)
	{
		// Missions start with the people who give them, not from a menu: say who and where.
		Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(bCanStart ? Story->GetNextStepText() : Why).AutoWrapText(true).Font(HeistStyle::Font("Bold", 15)).ColorAndOpacity(bCanStart ? HeistStyle::Turquoise : HeistStyle::Grey)
		];
	}
	return SNew(SBorder).BorderImage(JournalPanel()).Padding(26.f)[Box];
}

TSharedRef<SWidget> SHeistJournal::MakeMissionList()
{
	UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)[Heading(LOCTEXT("Missions", "MISSIONS"))];
	if (Story)
	{
		const TArray<FHeistMissionDef>& All = Story->GetMissions();
		const int32 ShowChapter = FMath::Clamp(Story->GetState().Chapter, 1, FMath::Max(1, Story->GetChapters().Num()));
		for (const int32 Done : Story->GetState().CompletedChapters)
		{
			if (const FHeistChapterDef* C = Story->GetChapter(Done))
			{
				List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 13)).ColorAndOpacity(HeistStyle::Turquoise)
					.Text(FText::Format(LOCTEXT("ChDoneRow", "Chapter {0}: {1}. Complete."), FText::AsNumber(C->Number), C->Title))
				];
			}
		}
		for (int32 i = 0; i < All.Num(); ++i)
		{
			if (All[i].Chapter != ShowChapter) { continue; }
			const FHeistMissionDef& M = All[i];
			const bool bDone = Story->GetState().CompletedMissions.Contains(M.Id);
			const bool bCurrent = i == Story->GetState().MissionIndex;
			const bool bKnown = bDone || bCurrent;
			// Later missions stay hidden until the story reaches them.
			const FText Label = bKnown ? M.Title : LOCTEXT("Unknown", "· · ·");
			List->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SBorder).BorderImage(HeistStyle::Solid())
				.BorderBackgroundColor(bCurrent ? HeistStyle::White.CopyWithNewOpacity(0.1f) : FLinearColor::Transparent)
				.Padding(FMargin(10.f, 7.f))
				[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)
				[
					SNew(SBox).WidthOverride(26.f)
					[
						SNew(STextBlock).Text(FText::AsNumber(i + 1)).Font(HeistStyle::Font("Bold", 13)).ColorAndOpacity(bKnown ? HeistStyle::Mist : HeistStyle::Dim)
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(STextBlock).Text(Label).Font(HeistStyle::Font(bCurrent ? "Bold" : "Regular", 14))
					.ColorAndOpacity(bCurrent ? HeistStyle::Bone : (bDone ? HeistStyle::Mist : HeistStyle::Dim))
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(STextBlock).Font(HeistStyle::Font("Bold", 10, 200))
					.Text(bDone ? LOCTEXT("Done", "PASSED") : (bCurrent ? (Story->GetState().bMissionActive ? LOCTEXT("Active", "ACTIVE") : LOCTEXT("Ready", "NEXT")) : FText::GetEmpty()))
					.ColorAndOpacity(bDone ? HeistStyle::Turquoise : HeistStyle::White)
				]
				]
			];
		}
	}
	return SNew(SBorder).BorderImage(JournalPanel()).Padding(26.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
}

TSharedRef<SWidget> SHeistJournal::MakePlaces()
{
	UHeistStorySubsystem* Story = Owner.IsValid() ? Owner->GetStory() : nullptr;
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	// Crew: who's in, who's out, who you've met.
	List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)[Heading(LOCTEXT("CrewHdr", "CREW"))];
	int32 Known = 0;
	if (Story)
	{
		for (const FHeistCrewDef& D : Story->GetCrewDefs())
		{
			const EHeistCrewStatus St = Story->GetCrewStatus(D.Id);
			if (St == EHeistCrewStatus::Unmet) { continue; }
			++Known;
			const FText Tag = St == EHeistCrewStatus::Recruited ? LOCTEXT("In", "IN") : (St == EHeistCrewStatus::Lost ? LOCTEXT("Out", "OUT") : LOCTEXT("Maybe", "MAYBE"));
			const FLinearColor TagColor = St == EHeistCrewStatus::Recruited ? HeistStyle::Turquoise : (St == EHeistCrewStatus::Lost ? HeistStyle::DeepRed : HeistStyle::Grey);
			List->AddSlot().AutoHeight().Padding(0.f, 3.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Text(FText::Format(LOCTEXT("CrewRow", "{0}  ·  {1}"), D.Name, D.Role)).Font(HeistStyle::Font("Bold", 14)).ColorAndOpacity(HeistStyle::White)]
					+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(Tag).Font(HeistStyle::Font("Bold", 11, 80)).ColorAndOpacity(TagColor)]
				]
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(D.Want).AutoWrapText(true).Font(HeistStyle::Font("Regular", 12)).ColorAndOpacity(HeistStyle::Grey)]
			];
		}
	}
	if (Known == 0)
	{
		List->AddSlot().AutoHeight()[SNew(STextBlock).Text(LOCTEXT("NoCrew", "Nobody yet.")).Font(HeistStyle::Font("Regular", 13)).ColorAndOpacity(HeistStyle::Grey)];
	}
	List->AddSlot().AutoHeight().Padding(0.f, 22.f, 0.f, 12.f)[Heading(LOCTEXT("Places", "PLACES DISCOVERED"))];
	const int32 Count = Story ? Story->GetState().DiscoveredPlaces.Num() : 0;
	if (Count == 0)
	{
		List->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("NoPlaces", "Nowhere yet. Walk around and see what's changed."))
			.AutoWrapText(true).Font(HeistStyle::Font("Regular", 13)).ColorAndOpacity(HeistStyle::Mist)
		];
	}
	else
	{
		const FHeistWorldState& W = Story->GetState();
		for (int32 i = 0; i < W.DiscoveredPlaces.Num(); ++i)
		{
			FString Pretty;
			if (W.DiscoveredPlaceNames.IsValidIndex(i)) { Pretty = W.DiscoveredPlaceNames[i]; }
			else
			{
				// Older saves only kept ids ("QuinteroPawn"): spell them out.
				const FString Name = W.DiscoveredPlaces[i].ToString();
				for (int32 c = 0; c < Name.Len(); ++c)
				{
					if (c > 0 && FChar::IsUpper(Name[c]) && !FChar::IsUpper(Name[c - 1])) { Pretty.AppendChar(TEXT(' ')); }
					Pretty.AppendChar(Name[c]);
				}
			}
			List->AddSlot().AutoHeight().Padding(0.f, 3.f)
			[
				SNew(STextBlock).Text(FText::FromString(Pretty)).Font(HeistStyle::Font("Regular", 14)).ColorAndOpacity(HeistStyle::Bone).AutoWrapText(true)
			];
		}
	}
	return SNew(SBorder).BorderImage(JournalPanel()).Padding(26.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
}

#undef LOCTEXT_NAMESPACE
