#include "HeistStorySubsystem.h"

#include "HeistCampaignSubsystem.h"
#include "Engine/GameInstance.h"

#define LOCTEXT_NAMESPACE "HeistStory"

namespace HeistStoryIds
{
	const FName Rosa(TEXT("Rosa"));
	const FName Lockbox(TEXT("Lockbox"));
	const FName AvenidaFlores(TEXT("AvenidaFlores"));
}

namespace
{
	FHeistObjectiveStep Step(EHeistObjectiveType Type, const TCHAR* Target, const FText& Objective, const FText& Help)
	{
		FHeistObjectiveStep S;
		S.Type = Type;
		S.TargetId = FName(Target);
		S.Objective = Objective;
		S.Help = Help;
		return S;
	}

	FHeistDialogueLine Line(const FText& Speaker, const FText& Text) { return { Speaker, Text }; }
}

void UHeistStorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	BuildMissions();
	ResetForNewGame();
}

void UHeistStorySubsystem::BuildMissions()
{
	Missions.Reset();
	Chapters.Reset();
	CrewDefs.Reset();
	auto Chapter = [this](const FText& Title, const FText& Tagline, bool bPlayable)
	{
		FHeistChapterDef C;
		C.Number = Chapters.Num() + 1;
		C.Title = Title;
		C.Tagline = Tagline;
		C.bPlayable = bPlayable;
		Chapters.Add(C);
	};
	auto Add = [this](const TCHAR* Id, int32 ChapterNumber, const TCHAR* Giver, const FText& GiverPlace, const FText& Title, const FText& Synopsis, int32 Reward, TArray<FHeistObjectiveStep> Steps)
	{
		FHeistMissionDef M;
		M.Id = FName(Id);
		M.Chapter = ChapterNumber;
		M.GiverId = Giver ? FName(Giver) : NAME_None;
		M.GiverPlace = GiverPlace;
		M.Title = Title;
		M.Synopsis = Synopsis;
		M.CashReward = Reward;
		M.Steps = MoveTemp(Steps);
		M.bPlayable = M.Steps.Num() > 0;
		Missions.Add(M);
	};
	auto Crew = [this](const TCHAR* Id, const FText& Name, const FText& Role, const FText& Want, int32 ChapterNumber)
	{
		FHeistCrewDef D;
		D.Id = FName(Id);
		D.Name = Name;
		D.Role = Role;
		D.Want = Want;
		D.Chapter = ChapterNumber;
		CrewDefs.Add(D);
	};

	// The story (Docs/STORY.md): Eli Navarro put everything he had, his savings and his father's life
	// insurance, down on a condo at Meridian Shores. After Hurricane Delphine the sales company folded
	// and the deposits vanished into Celeste Varga's foundation. He's broke, behind on rent, and done
	// with Port Alamar. The Meridian job is his ticket out of the country, for good.
	Chapter(LOCTEXT("Ch1", "Underwater"), LOCTEXT("Ch1T", "Thirty-eight thousand dollars, gone into a hole in the bay."), true);
	Chapter(LOCTEXT("Ch2", "Phase Two"), LOCTEXT("Ch2T", "Everyone in this town is selling something."), false);
	Chapter(LOCTEXT("Ch3", "Storm Season"), LOCTEXT("Ch3T", "The gala goes on, rain or shine."), false);
	Chapter(LOCTEXT("Ch4", "The Meridian Job"), LOCTEXT("Ch4T", "One night. One vault. No second tries."), false);
	Chapter(LOCTEXT("Ch5", "Open Water"), LOCTEXT("Ch5T", "A new name, a long way from here."), false);

	Crew(TEXT("June"), LOCTEXT("CrJune", "June Lindquist"), LOCTEXT("CrJuneR", "Planner"),
		LOCTEXT("CrJuneW", "Used to check claims for Varga's foundation. Wants her name cleared, and the money."), 1);
	Crew(TEXT("Kenji"), LOCTEXT("CrKenji", "Kenji Mori"), LOCTEXT("CrKenjiR", "Hacker"),
		LOCTEXT("CrKenjiW", "Fixes phones on Avenida Flores. Owes the wrong people for the stall."), 1);
	Crew(TEXT("Dominic"), LOCTEXT("CrDominic", "Dominic Reyes"), LOCTEXT("CrDominicR", "Safecracker"),
		LOCTEXT("CrDominicW", "Third-generation locksmith. Built half the safes downtown, owes Benny Salas for the rest."), 1);
	Crew(TEXT("Benny"), LOCTEXT("CrBenny", "Benny Salas"), LOCTEXT("CrBennyR", "Fixer"),
		LOCTEXT("CrBennyW", "Lends money on Avenida Flores. Knows a buyer for anything, at a price."), 1);
	Crew(TEXT("Mara"), LOCTEXT("CrMara", "Mara Okafor"), LOCTEXT("CrMaraR", "Inside woman"),
		LOCTEXT("CrMaraW", "Plans parties for people with money. Her family's motel was one of Varga's buyouts."), 2);
	Crew(TEXT("Alex"), LOCTEXT("CrAlex", "Alex Kessler"), LOCTEXT("CrAlexR", "Boat"),
		LOCTEXT("CrAlexW", "Runs charters out of the marina. Knows the channels at night."), 3);

	const FText Shop = LOCTEXT("PlShop", "Quintero Pawn & Loan");
	const FText Cafe = LOCTEXT("PlCafe", "Café Marisol, Avenida Flores");
	const FText Stall = LOCTEXT("PlStall", "Fix-It Cell, Avenida Flores");
	const FText Taller = LOCTEXT("PlTaller", "Taller Mecánico Ruiz, Avenida Flores");

	// ---- Chapter 1: Underwater (playable)
	Add(TEXT("M01_FreshAir"), 1, TEXT("Rosa"), Shop, LOCTEXT("M01", "Overdue"),
		LOCTEXT("M01S", "Another shift at Rosa's counter. Your mail's been piling up in her lockbox."), 0,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("Rosa"), LOCTEXT("M01a", "Say hello to Rosa."),
				LOCTEXT("M01ah", "Rosa: \"You're late. And you slept in that shirt. Come here.\"")),
			Step(EHeistObjectiveType::Interact, TEXT("Lockbox"), LOCTEXT("M01b", "Get your mail from Rosa's office."),
				LOCTEXT("M01bh", "Rosa: \"Your mail's in the lockbox in my office. Some of it looks expensive.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("Rosa"), LOCTEXT("M01c", "Show Rosa the letter."),
				LOCTEXT("M01ch", "Rosa: \"Well? Don't make that face at me. Bring it here.\"")),
			Step(EHeistObjectiveType::ReachArea, TEXT("AvenidaFlores"), LOCTEXT("M01d", "Get some air on Avenida Flores."),
				LOCTEXT("M01dh", "Rosa: \"Go walk it off. Then go see that woman at Café Marisol.\"")),
		});
	Add(TEXT("C1_Ventanita"), 1, TEXT("June"), Cafe, LOCTEXT("C1a", "Ventanita"),
		LOCTEXT("C1aS", "June Lindquist says your deposit wasn't the only one. Not by six hundred."), 150,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("June"), LOCTEXT("C1a0", "Meet June at Café Marisol."),
				LOCTEXT("C1a0h", "Rosa: \"Blonde, careful, drinks her coffee black. She'll be at the ventanita.\"")),
			Step(EHeistObjectiveType::ReachArea, TEXT("VargaPlaza"), LOCTEXT("C1a1", "Go to the Meridian Tower on Calusa Boulevard."),
				LOCTEXT("C1a1h", "June: \"They still have a sales table in the lobby. Ask them about Phase Two.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("SalesRep"), LOCTEXT("C1a2", "Ask the sales rep about Phase Two."),
				LOCTEXT("C1a2h", "June: \"Smile. Look like money. You'd be surprised what they tell you.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("June"), LOCTEXT("C1a3", "Tell June what you heard."),
				LOCTEXT("C1a3h", "June: \"I'll be at the ventanita. I'm not hard to find.\"")),
		});
	Add(TEXT("C1_Unlocked"), 1, TEXT("Kenji"), Stall, LOCTEXT("C1b", "Unlocked"),
		LOCTEXT("C1bS", "Your old phone has every email Meridian Shores ever sent you. Kenji Mori can open it."), 0,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("Kenji"), LOCTEXT("C1b0", "Take your dead phone to Kenji at the Fix-It Cell."),
				LOCTEXT("C1b0h", "June: \"The kid at the phone stall by Ninth Street. He's better than he looks.\"")),
			Step(EHeistObjectiveType::ReachArea, TEXT("Bodega"), LOCTEXT("C1b1", "Get Kenji a coffee from Bodega La Esquina."),
				LOCTEXT("C1b1h", "Kenji: \"Café con leche, two sugars. I work for coffee. I don't work for free.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("Kenji"), LOCTEXT("C1b2", "Bring Kenji his coffee."),
				LOCTEXT("C1b2h", "Kenji: \"Phone's almost done. Don't let it get cold.\"")),
		});
	Add(TEXT("C1_OldDebts"), 1, TEXT("Dominic"), Taller, LOCTEXT("C1c", "Old Debts"),
		LOCTEXT("C1cS", "Dominic Reyes built the vault doors downtown. Benny Salas says he owns him."), 0,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("Dominic"), LOCTEXT("C1c0", "Find Dominic Reyes at Taller Ruiz."),
				LOCTEXT("C1c0h", "June: \"If anybody knows the Pavilion's locks, it's Dominic Reyes. He's hiding at his cousin's garage.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("Benny"), LOCTEXT("C1c1", "Talk to Benny Salas outside Bodega La Esquina."),
				LOCTEXT("C1c1h", "Dominic: \"Benny's always outside the bodega. Don't let him buy you anything.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("Dominic"), LOCTEXT("C1c2", "Go back to Dominic."),
				LOCTEXT("C1c2h", "Benny: \"Tell Dominic I said hi. He'll know what that means.\"")),
		});

	// ---- Side jobs: givers around the city, available alongside the story (Chapter = first chapter offered).
	{
		FHeistMissionDef Q;
		Q.Id = TEXT("S_OrtegasLetter");
		Q.Chapter = 1;
		Q.GiverId = TEXT("Ortega");
		Q.GiverPlace = LOCTEXT("PlPark", "Parque Delphine, Las Palmas");
		Q.Title = LOCTEXT("SQ1", "Mrs. Ortega's Letter");
		Q.Synopsis = LOCTEXT("SQ1S", "A letter for the priest at the Iglesia de la Caridad, and Mrs. Ortega's knees aren't what they were.");
		Q.CashReward = 60;
		Q.Steps = {
			Step(EHeistObjectiveType::TalkTo, TEXT("Ortega"), LOCTEXT("SQ1a", "Talk to Mrs. Ortega in Parque Delphine."), FText::GetEmpty()),
			Step(EHeistObjectiveType::ReachArea, TEXT("Iglesia"), LOCTEXT("SQ1b", "Drop the letter at the Iglesia de la Caridad."),
				LOCTEXT("SQ1bh", "Mrs. Ortega: \"Father Ruiz. Hand it to him, not the secretary. She reads everything.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("Ortega"), LOCTEXT("SQ1c", "Tell Mrs. Ortega it's delivered."), FText::GetEmpty()),
		};
		Q.bPlayable = true;
		SideQuests.Add(Q);
	}

	// ---- Chapters 2-5: outlined, built one chapter at a time.
	Add(TEXT("C2_GalaSeason"), 2, nullptr, FText::GetEmpty(), LOCTEXT("C2a", "Gala Season"), LOCTEXT("C2aS", "Mara Okafor can get two people inside the Meridian Gala."), 0, {});
	Add(TEXT("C2_OpenHouse"), 2, nullptr, FText::GetEmpty(), LOCTEXT("C2b", "Open House"), LOCTEXT("C2bS", "Walk the Meridian Pavilion as a visitor. Count the cameras."), 0, {});
	Add(TEXT("C2_Sentinel"), 2, nullptr, FText::GetEmpty(), LOCTEXT("C2c", "Sentinel"), LOCTEXT("C2cS", "Follow Varga's head of security through the harbor."), 0, {});
	Add(TEXT("C3_Saltgrass"), 3, nullptr, FText::GetEmpty(), LOCTEXT("C3a", "Saltgrass"), LOCTEXT("C3aS", "A boat, a channel, and a way out nobody's watching."), 0, {});
	Add(TEXT("C3_FaultLines"), 3, nullptr, FText::GetEmpty(), LOCTEXT("C3b", "Fault Lines"), LOCTEXT("C3bS", "The crew argues about the split. Hold it together."), 0, {});
	Add(TEXT("C3_DryRun"), 3, nullptr, FText::GetEmpty(), LOCTEXT("C3c", "Dry Run"), LOCTEXT("C3cS", "Rehearse the whole night, end to end."), 0, {});
	Add(TEXT("C4_MeridianJob"), 4, nullptr, FText::GetEmpty(), LOCTEXT("C4a", "The Meridian Job"), LOCTEXT("C4aS", "Tropical Storm Ines closes the city. The gala goes on."), 0, {});
	Add(TEXT("C5_OpenWater"), 5, nullptr, FText::GetEmpty(), LOCTEXT("C5a", "Open Water"), LOCTEXT("C5aS", "Get out with what you took."), 0, {});
}

TArray<int32> UHeistStorySubsystem::GetChapterMissionIndices(int32 Number) const
{
	TArray<int32> Out;
	for (int32 i = 0; i < Missions.Num(); ++i) { if (Missions[i].Chapter == Number) { Out.Add(i); } }
	return Out;
}

void UHeistStorySubsystem::ResetForNewGame()
{
	State = FHeistWorldState();
	State.PlayMode = EHeistPlayMode::Storyline;
	State.MissionIndex = 0;
	State.bMissionActive = true;
	State.MissionStep = 0;
	State.AreaName = TEXT("Quintero Pawn & Loan, Las Palmas");
	OnObjectiveChanged.Broadcast();
}

void UHeistStorySubsystem::SetState(const FHeistWorldState& InState)
{
	State = InState;
	State.MissionIndex = FMath::Clamp(State.MissionIndex, 0, Missions.Num());
	if (const FHeistMissionDef* M = Missions.IsValidIndex(State.MissionIndex) ? &Missions[State.MissionIndex] : nullptr)
	{
		State.MissionStep = FMath::Clamp(State.MissionStep, 0, FMath::Max(0, M->Steps.Num() - 1));
		if (!M->bPlayable) { State.bMissionActive = false; }
	}
	else
	{
		State.bMissionActive = false;
	}
	// Saves from before chapters: the chapter follows from the mission reached.
	if (Missions.IsValidIndex(State.MissionIndex)) { State.Chapter = FMath::Max(State.Chapter, Missions[State.MissionIndex].Chapter); }
	OnObjectiveChanged.Broadcast();
}

void UHeistStorySubsystem::CapturePlayerTransform(const FVector& Location, const FRotator& Rotation, const FString& AreaName)
{
	State.bHasPlayerTransform = true;
	State.PlayerLocation = Location;
	State.PlayerRotation = FRotator(0.f, Rotation.Yaw, 0.f);
	if (!AreaName.IsEmpty()) { State.AreaName = AreaName; }
}

const FHeistMissionDef* UHeistStorySubsystem::GetActiveMission() const
{
	if (State.PlayMode != EHeistPlayMode::Storyline || !State.bMissionActive) { return nullptr; }
	return Missions.IsValidIndex(State.MissionIndex) ? &Missions[State.MissionIndex] : nullptr;
}

const FHeistObjectiveStep* UHeistStorySubsystem::GetActiveStep() const
{
	const FHeistMissionDef* M = GetActiveMission();
	return M && M->Steps.IsValidIndex(State.MissionStep) ? &M->Steps[State.MissionStep] : nullptr;
}

const FHeistMissionDef* UHeistStorySubsystem::GetNextMission() const
{
	if (State.bMissionActive) { return nullptr; }
	return Missions.IsValidIndex(State.MissionIndex) ? &Missions[State.MissionIndex] : nullptr;
}

bool UHeistStorySubsystem::CanStartNextMission(FText* OutReason) const
{
	auto Fail = [OutReason](const FText& Why) { if (OutReason) { *OutReason = Why; } return false; };
	if (State.bMissionActive && Missions.IsValidIndex(State.MissionIndex))
	{
		return Fail(LOCTEXT("Busy", "One thing at a time. Finish what you started."));
	}
	const FHeistMissionDef* Next = GetNextMission();
	if (!Next) { return Fail(LOCTEXT("Done", "That's the whole story. For now.")); }
	if (!Next->bPlayable)
	{
		const FHeistChapterDef* C = GetChapter(Next->Chapter);
		return Fail(FText::Format(LOCTEXT("NotBuilt", "Chapter {0}, {1}, isn't out yet. Port Alamar is yours until it is."),
			FText::AsNumber(Next->Chapter), C ? C->Title : FText::GetEmpty()));
	}
	return true;
}

bool UHeistStorySubsystem::StartNextMission()
{
	if (!CanStartNextMission()) { return false; }
	State.PlayMode = EHeistPlayMode::Storyline;
	State.bMissionActive = true;
	State.MissionStep = 0;
	State.Chapter = Missions[State.MissionIndex].Chapter;
	OnToast.Broadcast(FText::Format(LOCTEXT("ChapterToast", "Chapter {0}"), FText::AsNumber(State.Chapter)), Missions[State.MissionIndex].Title);
	OnObjectiveChanged.Broadcast();
	return true;
}

FName UHeistStorySubsystem::GetAvailableGiver() const
{
	FText Why;
	if (!CanStartNextMission(&Why)) { return NAME_None; }
	const FHeistMissionDef* Next = GetNextMission();
	return Next ? Next->GiverId : NAME_None;
}

bool UHeistStorySubsystem::IsMissionGiver(FName NpcId) const
{
	return !NpcId.IsNone() && Missions.ContainsByPredicate([NpcId](const FHeistMissionDef& M) { return M.GiverId == NpcId; });
}

FText UHeistStorySubsystem::GetNextStepText() const
{
	FText Why;
	if (!CanStartNextMission(&Why)) { return Why; }
	const FHeistMissionDef* Next = GetNextMission();
	const FHeistCrewDef* Who = Next ? CrewDefs.FindByPredicate([Next](const FHeistCrewDef& D) { return D.Id == Next->GiverId; }) : nullptr;
	const FText Name = Who ? Who->Name : (Next ? FText::FromName(Next->GiverId) : FText::GetEmpty());
	return FText::Format(LOCTEXT("NextStep", "Find {0}: {1}."), Name, Next ? Next->GiverPlace : FText::GetEmpty());
}

float UHeistStorySubsystem::GetStoryProgress() const
{
	return Missions.Num() > 0 ? float(State.CompletedMissions.Num()) / float(Missions.Num()) : 0.f;
}

FString UHeistStorySubsystem::GetProgressTitle() const
{
	if (Missions.IsValidIndex(State.MissionIndex))
	{
		const FHeistMissionDef& M = Missions[State.MissionIndex];
		return FString::Printf(TEXT("Chapter %d  ·  %s"), M.Chapter, *M.Title.ToString());
	}
	return TEXT("Story complete");
}

const FHeistMissionDef* UHeistStorySubsystem::GetActiveSideQuest() const
{
	return State.ActiveSideQuest.IsNone() ? nullptr : SideQuests.FindByPredicate([this](const FHeistMissionDef& Q) { return Q.Id == State.ActiveSideQuest; });
}

const FHeistObjectiveStep* UHeistStorySubsystem::GetActiveSideStep() const
{
	const FHeistMissionDef* Q = GetActiveSideQuest();
	return Q && Q->Steps.IsValidIndex(State.SideQuestStep) ? &Q->Steps[State.SideQuestStep] : nullptr;
}

bool UHeistStorySubsystem::IsSideQuestAvailable(FName QuestId) const
{
	const FHeistMissionDef* Q = SideQuests.FindByPredicate([QuestId](const FHeistMissionDef& D) { return D.Id == QuestId; });
	return Q && State.ActiveSideQuest.IsNone() && !State.CompletedSideQuests.Contains(QuestId) && State.Chapter >= Q->Chapter
		&& HasFlag(TEXT("Rosa_Briefing"));   // after the first morning at the shop
}

bool UHeistStorySubsystem::SideStepMatches(EHeistObjectiveType Type, FName Id) const
{
	const FHeistObjectiveStep* S = GetActiveSideStep();
	return S && S->Type == Type && S->TargetId == Id;
}

void UHeistStorySubsystem::AdvanceSideStep()
{
	const FHeistMissionDef* Q = GetActiveSideQuest();
	if (!Q) { return; }
	if (State.SideQuestStep + 1 >= Q->Steps.Num())
	{
		State.CompletedSideQuests.AddUnique(Q->Id);
		if (UHeistCampaignSubsystem* Campaign = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>()) { Campaign->Money += Q->CashReward; }
		OnToast.Broadcast(LOCTEXT("SideDone", "Side job done"), FText::Format(LOCTEXT("SideDoneB", "{0}  ·  +${1}"), Q->Title, FText::AsNumber(Q->CashReward)));
		State.ActiveSideQuest = NAME_None;
		State.SideQuestStep = 0;
	}
	else
	{
		++State.SideQuestStep;
	}
	OnObjectiveChanged.Broadcast();
}

bool UHeistStorySubsystem::IsObjectiveTarget(FName Id) const
{
	const FHeistObjectiveStep* S = GetActiveStep();
	return S && S->TargetId == Id;
}

void UHeistStorySubsystem::SetPlayMode(EHeistPlayMode Mode)
{
	if (State.PlayMode == Mode) { return; }
	State.PlayMode = Mode;
	OnToast.Broadcast(Mode == EHeistPlayMode::FreeRoam ? LOCTEXT("FreeRoam", "Off the clock") : LOCTEXT("Storyline", "Back to business"),
		Mode == EHeistPlayMode::FreeRoam
			? LOCTEXT("FreeRoamBody", "No jobs, no deadlines. Port Alamar's yours for a while.")
			: LOCTEXT("StorylineBody", "The plan picks up where you left it."));
	OnObjectiveChanged.Broadcast();
}

bool UHeistStorySubsystem::StepMatches(EHeistObjectiveType Type, FName Id) const
{
	const FHeistObjectiveStep* S = GetActiveStep();
	return S && S->Type == Type && S->TargetId == Id;
}

void UHeistStorySubsystem::NotifyConversationFinished(FName NpcId)
{
	// The giver of the next mission starts it by talking (that talk is the mission's first step).
	if (!State.bMissionActive && !NpcId.IsNone() && GetAvailableGiver() == NpcId)
	{
		if (StartNextMission() && StepMatches(EHeistObjectiveType::TalkTo, NpcId)) { AdvanceStep(); }
		return;
	}
	if (StepMatches(EHeistObjectiveType::TalkTo, NpcId)) { AdvanceStep(); }
	// Side jobs: a free giver starts one; the running one advances like a mission.
	if (State.ActiveSideQuest.IsNone())
	{
		for (const FHeistMissionDef& Q : SideQuests)
		{
			if (Q.GiverId == NpcId && IsSideQuestAvailable(Q.Id))
			{
				State.ActiveSideQuest = Q.Id;
				State.SideQuestStep = 0;
				OnToast.Broadcast(LOCTEXT("SideStart", "Side job"), Q.Title);
				AdvanceSideStep();   // the first step was talking to the giver
				return;
			}
		}
	}
	else if (SideStepMatches(EHeistObjectiveType::TalkTo, NpcId)) { AdvanceSideStep(); }
}

void UHeistStorySubsystem::NotifyInteracted(FName ObjectId)
{
	if (ObjectId == HeistStoryIds::Lockbox && !HasFlag(TEXT("Item_TruckKeys")))
	{
		SetFlag(TEXT("Item_DiveWatch"));
		SetFlag(TEXT("Item_Phone"));
		SetFlag(TEXT("Item_TruckKeys"));
		if (UHeistCampaignSubsystem* Campaign = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>())
		{
			Campaign->Money += 400;
		}
		OnToast.Broadcast(LOCTEXT("Collected", "Your mail"),
			LOCTEXT("CollectedBody", "A final notice from your landlord. Your old phone, dead since the storm. A letter from Meridian Shores Sales. And your pay, $400, with a note from Rosa: \"Eat something.\""));
	}
	if (StepMatches(EHeistObjectiveType::Interact, ObjectId)) { AdvanceStep(); }
	if (SideStepMatches(EHeistObjectiveType::Interact, ObjectId)) { AdvanceSideStep(); }
}

void UHeistStorySubsystem::NotifyReachedArea(FName AreaId)
{
	if (StepMatches(EHeistObjectiveType::ReachArea, AreaId)) { AdvanceStep(); }
	if (SideStepMatches(EHeistObjectiveType::ReachArea, AreaId)) { AdvanceSideStep(); }
}

bool UHeistStorySubsystem::DiscoverPlace(FName PlaceId, const FText& DisplayName)
{
	if (PlaceId.IsNone() || State.DiscoveredPlaces.Contains(PlaceId)) { return false; }
	State.DiscoveredPlaces.Add(PlaceId);
	State.DiscoveredPlaceNames.Add(DisplayName.ToString());
	State.AreaName = DisplayName.ToString();
	OnToast.Broadcast(LOCTEXT("Discovered", "New place"), DisplayName);
	return true;
}

void UHeistStorySubsystem::AdvanceStep()
{
	const FHeistMissionDef* M = GetActiveMission();
	if (!M) { return; }
	if (State.MissionStep + 1 >= M->Steps.Num())
	{
		CompleteActiveMission();
		return;
	}
	++State.MissionStep;
	OnObjectiveChanged.Broadcast();
}

void UHeistStorySubsystem::CompleteActiveMission()
{
	const FHeistMissionDef* M = GetActiveMission();
	if (!M) { return; }
	const FHeistMissionDef Done = *M;
	State.CompletedMissions.AddUnique(Done.Id);
	State.bMissionActive = false;
	State.MissionStep = 0;
	++State.MissionIndex;
	if (Done.CashReward > 0)
	{
		if (UHeistCampaignSubsystem* Campaign = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>())
		{
			Campaign->Money += Done.CashReward;
		}
	}
	OnMissionCompleted.Broadcast(Done);
	// The last mission of a chapter closes it and opens the next.
	const TArray<int32> InChapter = GetChapterMissionIndices(Done.Chapter);
	const bool bChapterDone = InChapter.Num() > 0 && InChapter.Last() == State.MissionIndex - 1;
	if (bChapterDone && !State.CompletedChapters.Contains(Done.Chapter))
	{
		State.CompletedChapters.Add(Done.Chapter);
		State.Chapter = Done.Chapter + 1;
		if (const FHeistChapterDef* C = GetChapter(Done.Chapter)) { OnChapterCompleted.Broadcast(*C); }
	}
	OnObjectiveChanged.Broadcast();
}

bool UHeistStorySubsystem::IsTalkStep(FName NpcId) const
{
	return StepMatches(EHeistObjectiveType::TalkTo, NpcId);
}

FHeistConversation UHeistStorySubsystem::GetConversation(FName NpcId) const
{
	if (NpcId == TEXT("Rosa")) { return RosaConversation(); }
	if (NpcId == TEXT("June")) { return JuneConversation(); }
	if (NpcId == TEXT("SalesRep")) { return SalesRepConversation(); }
	if (NpcId == TEXT("Kenji")) { return KenjiConversation(); }
	if (NpcId == TEXT("Dominic")) { return DominicConversation(); }
	if (NpcId == TEXT("Benny")) { return BennyConversation(); }
	if (NpcId == TEXT("Ortega")) { return OrtegaConversation(); }
	return FHeistConversation();
}

namespace
{
	const FText SpkEli() { return NSLOCTEXT("HeistStory", "SpkEli", "Eli"); }

	FHeistDialogueChoice Choice(const FText& Label, TArray<FHeistDialogueLine> Response, bool bEnds = false, const TCHAR* Flag = nullptr)
	{
		FHeistDialogueChoice C;
		C.Label = Label;
		C.Response = MoveTemp(Response);
		C.bEndsConversation = bEnds;
		if (Flag) { C.Flag = FName(Flag); }
		return C;
	}

	FHeistDialogueChoice Decide(const FText& Label, const TCHAR* Decision, const TCHAR* Value, TArray<FHeistDialogueLine> Response, int32 Cost = 0)
	{
		FHeistDialogueChoice C = Choice(Label, MoveTemp(Response), true);
		C.DecisionId = FName(Decision);
		C.DecisionValue = FName(Value);
		C.CostsCash = Cost;
		return C;
	}
}

FHeistConversation UHeistStorySubsystem::RosaConversation() const
{
	FHeistConversation C;
	const FText Rosa = LOCTEXT("SpkRosa", "Rosa");
	const FText Eli = SpkEli();
	const bool bFirst = IsTalkStep(TEXT("Rosa")) && State.MissionIndex == 0 && State.MissionStep == 0;
	const bool bLetter = IsTalkStep(TEXT("Rosa")) && State.MissionIndex == 0 && State.MissionStep == 2;
	if (bFirst)
	{
		C.Lines = {
			Line(Rosa, LOCTEXT("R1", "There he is. Forty minutes late.")),
			Line(Eli, LOCTEXT("E1", "Bus didn't come.")),
			Line(Rosa, LOCTEXT("R2", "The bus came, Eli. You didn't.")),
			Line(Rosa, LOCTEXT("R3", "Your mail's been piling up in my lockbox. Three letters this week. One has a lawyer's name on it.")),
		};
		C.Choices = {
			Choice(LOCTEXT("RC1", "How's business?"), {
				Line(Rosa, LOCTEXT("RC1a", "Everybody's selling, nobody's buying. Half of Las Palmas is in my display case.")),
				Line(Rosa, LOCTEXT("RC1b", "Since the storm, people pawn whatever they can't carry when they leave.")) }, false, TEXT("Rosa_AskedBusiness")),
			Choice(LOCTEXT("RC2", "I'm thinking about leaving."), {
				Line(Rosa, LOCTEXT("RC2a", "Leaving the shop?")),
				Line(Eli, LOCTEXT("RC2b", "Leaving the country.")),
				Line(Rosa, LOCTEXT("RC2c", "With what? You owe me lunch money.")),
				Line(Rosa, LOCTEXT("RC2d", "...Where would you even go?")),
				Line(Eli, LOCTEXT("RC2e", "Somewhere nobody's ever heard of Meridian Shores.")) }, false, TEXT("Rosa_AskedLeave")),
			Choice(LOCTEXT("RC3", "Any news about my deposit?"), {
				Line(Rosa, LOCTEXT("RC3a", "You put your father's insurance money on a hole in the ground, mijo. I told you. Everybody told you.")),
				Line(Rosa, LOCTEXT("RC3b", "Read your mail. Then we'll talk.")) }, false, TEXT("Rosa_AskedDeposit")),
			Choice(LOCTEXT("RC4", "I'll get the mail."), {
				Line(Rosa, LOCTEXT("RC4a", "Office, end of the hall. The key's in it.")) }, true),
		};
		C.CompletionFlag = TEXT("Rosa_Intro");
		return C;
	}
	if (bLetter)
	{
		C.Lines = {
			Line(Eli, LOCTEXT("L1", "\"Your deposit is non-refundable under Section 14(c) of your purchase agreement.\"")),
			Line(Eli, LOCTEXT("L2", "Thirty-eight thousand dollars, Rosa.")),
			Line(Rosa, LOCTEXT("L3", "I'm sorry, Eli.")),
			Line(Rosa, LOCTEXT("L4", "Listen. A woman came by last week asking about you. Blonde, careful. Said she knows where the Meridian money went.")),
			Line(Rosa, LOCTEXT("L5", "June Lindquist. She drinks her coffee at the ventanita at Café Marisol. Hear her out before you do anything stupid.")),
		};
		C.Choices = {
			Choice(LOCTEXT("LC1", "Who is she?"), {
				Line(Rosa, LOCTEXT("LC1a", "Says she used to check insurance claims for Varga's foundation. Got fired for checking too hard.")) }, false, TEXT("Rosa_AskedJune")),
			Choice(LOCTEXT("LC2", "I'll go see her."), {
				Line(Rosa, LOCTEXT("LC2a", "Go. And eat something on the way.")) }, true),
		};
		C.CompletionFlag = TEXT("Rosa_Briefing");
		return C;
	}
	// Outside her steps, Rosa points at whoever is waiting.
	const FName Giver = GetAvailableGiver();
	if (!HasFlag(TEXT("Item_TruckKeys")) && HasFlag(TEXT("Rosa_Intro")))
	{
		C.Lines = { Line(Rosa, LOCTEXT("A1", "Lockbox. Office. End of the hall. Go.")) };
	}
	else if (Giver == TEXT("June"))
	{
		C.Lines = { Line(Rosa, LOCTEXT("A2", "Café Marisol. The ventanita. She won't wait all day.")) };
	}
	else if (GetCrewStatus(TEXT("June")) == EHeistCrewStatus::Recruited)
	{
		C.Lines = { Line(Rosa, LOCTEXT("A3", "You and that June woman. I don't want to know. I mean it, Eli. I don't want to know.")) };
	}
	else
	{
		C.Lines = { Line(Rosa, LOCTEXT("A4", "I'm open till nine. Don't make me close early.")) };
	}
	return C;
}

FHeistConversation UHeistStorySubsystem::JuneConversation() const
{
	FHeistConversation C;
	const FText June = LOCTEXT("SpkJune", "June");
	const FText Eli = SpkEli();
	if (GetAvailableGiver() == TEXT("June"))
	{
		C.Lines = {
			Line(June, LOCTEXT("J1", "Eli Navarro. Unit 14C, Meridian Shores. Thirty-eight thousand down.")),
			Line(Eli, LOCTEXT("J2", "And you are?")),
			Line(June, LOCTEXT("J3", "June Lindquist. I used to sign off on claims for the Meridian Foundation. Until I read one too closely.")),
			Line(June, LOCTEXT("J4", "Six hundred deposits. The sales company folded a week after Delphine. The money didn't. It went to the foundation.")),
			Line(June, LOCTEXT("J5", "Don't take my word for it. They're still selling Phase Two from the lobby of Varga's tower. Go and ask.")),
		};
		C.Choices = {
			Choice(LOCTEXT("JC1", "Why tell me?"), {
				Line(June, LOCTEXT("JC1a", "Because you're angry and you're broke, and angry broke people are useful. That's not an insult.")) }, false, TEXT("June_AskedWhy")),
			Choice(LOCTEXT("JC2", "Fine. I'll go and ask."), {
				Line(June, LOCTEXT("JC2a", "Meridian Tower, on Calusa Boulevard. Ask for Phase Two.")) }, true),
		};
		return C;
	}
	if (IsTalkStep(TEXT("June")))
	{
		C.Lines = {
			Line(June, LOCTEXT("J6", "Well?")),
			Line(Eli, LOCTEXT("J7", "Section 14(c). He had it memorized. Phase Two is \"fully funded.\"")),
			Line(June, LOCTEXT("J8", "By you. And six hundred other people.")),
			Line(June, LOCTEXT("J9", "Here's what I didn't tell you. Once a year, on gala night, everything the foundation's taken in sits in one vault under the Pavilion.")),
			Line(June, LOCTEXT("J10", "I'm putting a crew together. Not to get your deposit back. To take all of it.")),
		};
		C.Choices = {
			Decide(LOCTEXT("JD1", "I'm in. All the way."), TEXT("June_Offer"), TEXT("In"), {
				Line(June, LOCTEXT("JD1a", "Good. First thing: that dead phone of yours. Kenji Mori, the stall by Ninth Street. He can open it.")) }),
			Decide(LOCTEXT("JD2", "I just want my thirty-eight thousand back."), TEXT("June_Offer"), TEXT("Refund"), {
				Line(June, LOCTEXT("JD2a", "Then you'll be back. Meanwhile, the kid at the phone stall by Ninth Street can open that dead phone of yours.")) }),
		};
		return C;
	}
	if (GetCrewStatus(TEXT("June")) == EHeistCrewStatus::Recruited)
	{
		C.Lines = { Line(June, LOCTEXT("J11", "Keep your head down and your phone charged. I'll find you.")) };
	}
	else
	{
		C.Lines = { Line(June, LOCTEXT("J12", "Café con leche's better than it looks here. Everything is, in this neighborhood.")) };
	}
	return C;
}

FHeistConversation UHeistStorySubsystem::SalesRepConversation() const
{
	FHeistConversation C;
	const FText Brent = LOCTEXT("SpkBrent", "Brent, Meridian Shores");
	const FText Eli = SpkEli();
	if (IsTalkStep(TEXT("SalesRep")))
	{
		C.Lines = {
			Line(Brent, LOCTEXT("B1", "Welcome to Meridian Shores. Are we investing today, or living the dream?")),
			Line(Eli, LOCTEXT("B2", "I'm asking about Phase Two.")),
			Line(Brent, LOCTEXT("B3", "Fully funded and breaking ground this spring. Ocean views from every unit.")),
			Line(Eli, LOCTEXT("B4", "What happened to Phase One?")),
			Line(Brent, LOCTEXT("B5", "Phase One was... impacted by Delphine. Purchasers were protected under Section 14(c).")),
			Line(Eli, LOCTEXT("B6", "Protected.")),
			Line(Brent, LOCTEXT("B7", "Can I get you a brochure?")),
		};
		return C;
	}
	C.Lines = { Line(Brent, LOCTEXT("B8", "Can I interest you in a brochure? Phase Two is going fast.")) };
	return C;
}

FHeistConversation UHeistStorySubsystem::KenjiConversation() const
{
	FHeistConversation C;
	const FText Kenji = LOCTEXT("SpkKenji", "Kenji");
	const FText Eli = SpkEli();
	if (GetAvailableGiver() == TEXT("Kenji"))
	{
		C.Lines = {
			Line(Kenji, LOCTEXT("K1", "Is that from the storm? Man. That phone drowned.")),
			Line(Eli, LOCTEXT("K2", "Everything I ever got from Meridian is on it.")),
			Line(Kenji, LOCTEXT("K3", "Emails, contracts, the sales guy's number. I can pull it. Give me twenty minutes.")),
			Line(Kenji, LOCTEXT("K4", "And a coffee. Bodega La Esquina. Café con leche, two sugars.")),
		};
		return C;
	}
	if (IsTalkStep(TEXT("Kenji")))
	{
		C.Lines = {
			Line(Kenji, LOCTEXT("K5", "Okay. Your phone lives. And this is weird.")),
			Line(Kenji, LOCTEXT("K6", "Every Meridian sales email came off the foundation's own mail server. Same network that runs the Pavilion's cameras.")),
			Line(Kenji, LOCTEXT("K7", "I could get inside that. Not for free, though.")),
		};
		const FText Dominic = LOCTEXT("K8", "Oh, and June called. She says you should talk to Dominic Reyes. He's at his cousin's garage, Taller Ruiz.");
		C.Choices = {
			Decide(LOCTEXT("KD1", "Here's $150. Get in."), TEXT("Kenji_Deal"), TEXT("Paid"), {
				Line(Kenji, LOCTEXT("KD1a", "Now we're talking. I'll start tonight.")), Line(Kenji, Dominic) }, 150),
			Decide(LOCTEXT("KD2", "You'll get a cut when this pays off."), TEXT("Kenji_Deal"), TEXT("Promised"), {
				Line(Kenji, LOCTEXT("KD2a", "A cut of what? ...Fine. Come back when it's real.")), Line(Kenji, Dominic) }),
			Decide(LOCTEXT("KD3", "Just the phone. Stay out of it."), TEXT("Kenji_Deal"), TEXT("Refused"), {
				Line(Kenji, LOCTEXT("KD3a", "Your loss. Good coffee, though.")), Line(Kenji, Dominic) }),
		};
		return C;
	}
	switch (GetCrewStatus(TEXT("Kenji")))
	{
	case EHeistCrewStatus::Recruited: C.Lines = { Line(Kenji, LOCTEXT("K9", "I'm in their mail server. It's like reading someone's diary, if the diary was about tax fraud.")) }; break;
	case EHeistCrewStatus::Lost: C.Lines = { Line(Kenji, LOCTEXT("K10", "Screens, batteries, unlocks. That's all I do now.")) }; break;
	default: C.Lines = { Line(Kenji, LOCTEXT("K11", "Shop's busy. Phones don't fix themselves.")) }; break;
	}
	return C;
}

FHeistConversation UHeistStorySubsystem::DominicConversation() const
{
	FHeistConversation C;
	const FText Dom = LOCTEXT("SpkDominic", "Dominic");
	const FText Eli = SpkEli();
	if (GetAvailableGiver() == TEXT("Dominic"))
	{
		C.Lines = {
			Line(Dom, LOCTEXT("D1", "If Benny sent you, I'm not here.")),
			Line(Eli, LOCTEXT("D2", "June sent me.")),
			Line(Dom, LOCTEXT("D3", "...June. Okay.")),
			Line(Dom, LOCTEXT("D4", "I built the vault door at the Pavilion in ninety-eight. It's a good door. It has one bad habit.")),
			Line(Dom, LOCTEXT("D5", "But I can't think about doors. I owe Benny Salas four thousand dollars, and Benny's started counting my fingers.")),
			Line(Dom, LOCTEXT("D6", "He's outside the bodega every afternoon. Talk to him for me?")),
		};
		return C;
	}
	if (IsTalkStep(TEXT("Dominic")))
	{
		const FName Debt = GetDecision(TEXT("Dominic_Debt"));
		if (Debt == TEXT("Paid"))
		{
			C.Lines = {
				Line(Dom, LOCTEXT("D7", "Three hundred dollars. From you. Nobody's done me a favor since my wife left.")),
				Line(Dom, LOCTEXT("D8", "That door at the Pavilion. When you're ready, I'll tell you about its bad habit.")),
			};
		}
		else if (Debt == TEXT("Told"))
		{
			C.Lines = {
				Line(Dom, LOCTEXT("D9", "You told him. Benny's guys took my tools an hour ago.")),
				Line(Dom, LOCTEXT("D10", "Get away from my cousin's garage, Navarro.")),
			};
		}
		else
		{
			C.Lines = {
				Line(Dom, LOCTEXT("D11", "You didn't sell me out. That's more than most people would do.")),
				Line(Dom, LOCTEXT("D12", "I'm not signing up for anything. But I won't forget it.")),
			};
		}
		return C;
	}
	C.Lines = { Line(Dom, GetCrewStatus(TEXT("Dominic")) == EHeistCrewStatus::Lost
		? LOCTEXT("D13", "We're done talking.")
		: LOCTEXT("D14", "Every lock has a bad habit. People too.")) };
	return C;
}

FHeistConversation UHeistStorySubsystem::BennyConversation() const
{
	FHeistConversation C;
	const FText Benny = LOCTEXT("SpkBenny", "Benny");
	const FText Eli = SpkEli();
	if (IsTalkStep(TEXT("Benny")))
	{
		C.Lines = {
			Line(Benny, LOCTEXT("N1", "Eli Navarro. Rosa's boy. You want something, or do you just like the shade?")),
			Line(Eli, LOCTEXT("N2", "Dominic Reyes.")),
			Line(Benny, LOCTEXT("N3", "Dominic owes me four grand. Dominic has been \"about to pay\" since March.")),
			Line(Benny, LOCTEXT("N4", "Tell you what. You know where he's hiding. Tell me, and I pay you for your time.")),
		};
		C.Choices = {
			Decide(LOCTEXT("ND1", "Here's $300. Take it off his tab."), TEXT("Dominic_Debt"), TEXT("Paid"), {
				Line(Benny, LOCTEXT("ND1a", "Three hundred. That buys him a week. A week is something.")) }, 300),
			Decide(LOCTEXT("ND2", "He's at Taller Ruiz."), TEXT("Dominic_Debt"), TEXT("Told"), {
				Line(Benny, LOCTEXT("ND2a", "See? Easy. Here's two hundred. Smart people get along with me.")) }),
			Decide(LOCTEXT("ND3", "No idea where he is."), TEXT("Dominic_Debt"), TEXT("Lied"), {
				Line(Benny, LOCTEXT("ND3a", "Sure you don't. Go on, then.")) }),
		};
		return C;
	}
	C.Lines = { Line(Benny, GetCrewStatus(TEXT("Benny")) == EHeistCrewStatus::Recruited
		? LOCTEXT("N5", "You need something moved, sold or forgotten, you know where I am.")
		: LOCTEXT("N6", "Nice day for it. Whatever it is.")) };
	return C;
}

FHeistConversation UHeistStorySubsystem::OrtegaConversation() const
{
	FHeistConversation C;
	const FText Ortega = LOCTEXT("SpkOrtega", "Mrs. Ortega");
	const FText Eli = SpkEli();
	if (IsSideQuestAvailable(TEXT("S_OrtegasLetter")))
	{
		C.Lines = {
			Line(Ortega, LOCTEXT("O1", "You're Rosa's boy. The tall one.")),
			Line(Eli, LOCTEXT("O2", "That's me.")),
			Line(Ortega, LOCTEXT("O3", "Take this to Father Ruiz at the Iglesia de la Caridad. My knees and that church don't agree anymore.")),
		};
		return C;
	}
	if (SideStepMatches(EHeistObjectiveType::TalkTo, TEXT("Ortega")))
	{
		C.Lines = {
			Line(Eli, LOCTEXT("O4", "Father Ruiz has your letter.")),
			Line(Ortega, LOCTEXT("O5", "Good. Here, for the bus. Don't argue with me, I was arguing with men before your father was born.")),
		};
		return C;
	}
	C.Lines = { Line(Ortega, State.CompletedSideQuests.Contains(TEXT("S_OrtegasLetter"))
		? LOCTEXT("O6", "The pigeons in this park have better manners than the city council.")
		: LOCTEXT("O7", "Not now, mijo. I'm counting pigeons.")) };
	return C;
}

void UHeistStorySubsystem::ApplyChoice(const FHeistDialogueChoice& Choice)
{
	SetFlag(Choice.Flag);
	if (!Choice.DecisionId.IsNone()) { ApplyDecision(Choice.DecisionId, Choice.DecisionValue); }
}

void UHeistStorySubsystem::ApplyDecision(FName DecisionId, FName Value)
{
	if (State.Decisions.Contains(DecisionId)) { return; }   // decided once, for good
	State.Decisions.Add(DecisionId, Value);
	UHeistCampaignSubsystem* Campaign = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>();
	auto Cash = [Campaign](int32 Delta) { if (Campaign) { Campaign->Money = FMath::Max(0, Campaign->Money + Delta); } };

	if (DecisionId == TEXT("June_Offer"))
	{
		SetCrewStatus(TEXT("June"), Value == TEXT("In") ? EHeistCrewStatus::Recruited : EHeistCrewStatus::Met);
	}
	else if (DecisionId == TEXT("Kenji_Deal"))
	{
		if (Value == TEXT("Paid")) { Cash(-150); SetCrewStatus(TEXT("Kenji"), EHeistCrewStatus::Recruited); }
		else if (Value == TEXT("Promised")) { SetCrewStatus(TEXT("Kenji"), EHeistCrewStatus::Met); }
		else { SetCrewStatus(TEXT("Kenji"), EHeistCrewStatus::Lost); }
	}
	else if (DecisionId == TEXT("Dominic_Debt"))
	{
		if (Value == TEXT("Paid")) { Cash(-300); SetCrewStatus(TEXT("Dominic"), EHeistCrewStatus::Recruited); SetCrewStatus(TEXT("Benny"), EHeistCrewStatus::Met, false); }
		else if (Value == TEXT("Told")) { Cash(200); SetCrewStatus(TEXT("Dominic"), EHeistCrewStatus::Lost); SetCrewStatus(TEXT("Benny"), EHeistCrewStatus::Recruited); }
		else { SetCrewStatus(TEXT("Dominic"), EHeistCrewStatus::Met, false); SetCrewStatus(TEXT("Benny"), EHeistCrewStatus::Met, false); }
	}
	OnObjectiveChanged.Broadcast();
}

void UHeistStorySubsystem::SetCrewStatus(FName Id, EHeistCrewStatus Status, bool bToast)
{
	const EHeistCrewStatus Old = GetCrewStatus(Id);
	if (Old == Status) { return; }
	State.Crew.Add(Id, Status);
	const FHeistCrewDef* Def = CrewDefs.FindByPredicate([Id](const FHeistCrewDef& D) { return D.Id == Id; });
	if (Status == EHeistCrewStatus::Recruited)
	{
		// The planning model (heist odds, trust) knows the same people by the same ids.
		if (UHeistCampaignSubsystem* Campaign = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>()) { Campaign->RecruitFromStory(Id); }
	}
	if (bToast && Def)
	{
		if (Status == EHeistCrewStatus::Recruited) { OnToast.Broadcast(LOCTEXT("CrewIn", "Crew"), FText::Format(LOCTEXT("CrewInB", "{0} is in. ({1})"), Def->Name, Def->Role)); }
		else if (Status == EHeistCrewStatus::Lost) { OnToast.Broadcast(LOCTEXT("CrewOut", "Crew"), FText::Format(LOCTEXT("CrewOutB", "{0} won't work with you now."), Def->Name)); }
	}
}

#undef LOCTEXT_NAMESPACE
