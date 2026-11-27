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
	auto Add = [this](const TCHAR* Id, const FText& Act, const FText& Title, const FText& Synopsis, int32 Reward, TArray<FHeistObjectiveStep> Steps)
	{
		FHeistMissionDef M;
		M.Id = FName(Id);
		M.Act = Act;
		M.Title = Title;
		M.Synopsis = Synopsis;
		M.CashReward = Reward;
		M.Steps = MoveTemp(Steps);
		M.bPlayable = M.Steps.Num() > 0;
		Missions.Add(M);
	};

	const FText Act1 = LOCTEXT("Act1", "Act I: Landfall");
	const FText Act2 = LOCTEXT("Act2", "Act II: Storm Surge");
	const FText Act3 = LOCTEXT("Act3", "Act III: Eye of the Storm");

	// Full outline in Docs/STORY.md. Only missions whose locations exist have steps (and are playable).
	Add(TEXT("M01_FreshAir"), Act1, LOCTEXT("M01", "Fresh Air"),
		LOCTEXT("M01S", "Four years inside, one bus ride home. Rosa Quintero kept your things at her pawn shop on Avenida Flores."),
		0,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("Rosa"), LOCTEXT("M01a", "Say hello to Rosa."),
				LOCTEXT("M01ah", "Rosa: \"Don't just stand in the doorway letting my cold air out, Eli. Come here.\"")),
			Step(EHeistObjectiveType::Interact, TEXT("Lockbox"), LOCTEXT("M01b", "Get your things from Rosa's office."),
				LOCTEXT("M01bh", "Rosa: \"Hey, kid. Come on back and take a look at that lockbox. Office, end of the hall.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("Rosa"), LOCTEXT("M01c", "Head back out front to Rosa."),
				LOCTEXT("M01ch", "Rosa: \"Before you go running off, I got one more thing for you.\"")),
			Step(EHeistObjectiveType::ReachArea, TEXT("AvenidaFlores"), LOCTEXT("M01d", "Get some air on Avenida Flores."),
				LOCTEXT("M01dh", "Rosa: \"Go on. The street's right where you left it. Mostly.\"")),
		});
	Add(TEXT("M02_DadsTruck"), Act1, LOCTEXT("M02", "Dad's Truck"),
		LOCTEXT("M02S", "Your father's pickup is in the county impound on Route 19, three days from auction."), 0, {});
	Add(TEXT("M03_CafeMarisol"), Act1, LOCTEXT("M03", "Cafe Marisol"),
		LOCTEXT("M03S", "June Lindquist says she can prove what the Meridian Foundation did after Delphine."), 0, {});
	Add(TEXT("M04_DeadAir"), Act1, LOCTEXT("M04", "Dead Air"),
		LOCTEXT("M04S", "Kenji Mori needs a tap planted in the Meridian Shores site office."), 0, {});
	Add(TEXT("M05_OldLocks"), Act1, LOCTEXT("M05", "Old Locks"),
		LOCTEXT("M05S", "Dominic Reyes is the best safecracker in Calusa County, and he owes Benny Salas everything."), 0, {});
	Add(TEXT("M06_GalaSeason"), Act2, LOCTEXT("M06", "Gala Season"),
		LOCTEXT("M06S", "Mara Okafor can get the crew inside the Meridian Gala, if you get her two invitations."), 0, {});
	Add(TEXT("M07_OpenHouse"), Act2, LOCTEXT("M07", "Open House"),
		LOCTEXT("M07S", "Walk the Meridian Pavilion as a visitor. Count the cameras. Find the doors nobody uses."), 0, {});
	Add(TEXT("M08_Sentinel"), Act2, LOCTEXT("M08", "Sentinel"),
		LOCTEXT("M08S", "Tail Wade Harlan, Varga's head of security, through the Harbor District."), 0, {});
	Add(TEXT("M09_Saltgrass"), Act2, LOCTEXT("M09", "Saltgrass"),
		LOCTEXT("M09S", "Alex Kessler knows a way out through the Saltgrass Glades. The boat needs work."), 0, {});
	Add(TEXT("M10_FaultLines"), Act2, LOCTEXT("M10", "Fault Lines"),
		LOCTEXT("M10S", "The crew has opinions about the split, the guard and the buyer. Hold it together."), 0, {});
	Add(TEXT("M11_WhatRosaSold"), Act3, LOCTEXT("M11", "What Rosa Sold"),
		LOCTEXT("M11S", "Someone gave Varga your father's survey. You are not going to like who."), 0, {});
	Add(TEXT("M12_IslaCoral"), Act3, LOCTEXT("M12", "Isla Coral"),
		LOCTEXT("M12S", "Get onto Varga's private island and find out where the black ledger lives."), 0, {});
	Add(TEXT("M13_DryRun"), Act3, LOCTEXT("M13", "Dry Run"),
		LOCTEXT("M13S", "Rehearse the whole job at night, end to end, without anyone noticing."), 0, {});
	Add(TEXT("M14_TheMeridianJob"), Act3, LOCTEXT("M14", "The Meridian Job"),
		LOCTEXT("M14S", "Tropical Storm Ines closes the city. The gala goes on. So does the job."), 0, {});
	Add(TEXT("M15_Undertow"), Act3, LOCTEXT("M15", "Undertow"),
		LOCTEXT("M15S", "Live with what you took, and with who you took it from."), 0, {});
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
		return Fail(FText::Format(LOCTEXT("NotBuilt", "\"{0}\" opens in a future build. Until then, the neighborhood is yours."), Next->Title));
	}
	return true;
}

bool UHeistStorySubsystem::StartNextMission()
{
	if (!CanStartNextMission()) { return false; }
	State.PlayMode = EHeistPlayMode::Storyline;
	State.bMissionActive = true;
	State.MissionStep = 0;
	OnToast.Broadcast(Missions[State.MissionIndex].Act, Missions[State.MissionIndex].Title);
	OnObjectiveChanged.Broadcast();
	return true;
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
		return FString::Printf(TEXT("Mission %d  ·  %s"), State.MissionIndex + 1, *M.Title.ToString());
	}
	return TEXT("Story complete");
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
	if (StepMatches(EHeistObjectiveType::TalkTo, NpcId)) { AdvanceStep(); }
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
		OnToast.Broadcast(LOCTEXT("Collected", "Dad's things"),
			LOCTEXT("CollectedBody", "His dive watch, stopped at 4:12. A dead phone. The truck keys. An envelope with $400 and a note in Rosa's handwriting: \"Eat something.\""));
	}
	if (StepMatches(EHeistObjectiveType::Interact, ObjectId)) { AdvanceStep(); }
}

void UHeistStorySubsystem::NotifyReachedArea(FName AreaId)
{
	if (StepMatches(EHeistObjectiveType::ReachArea, AreaId)) { AdvanceStep(); }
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
	OnObjectiveChanged.Broadcast();
}

FHeistConversation UHeistStorySubsystem::GetConversation(FName NpcId) const
{
	FHeistConversation C;
	if (NpcId != HeistStoryIds::Rosa) { return C; }

	const FText Rosa = LOCTEXT("SpkRosa", "Rosa");
	const FText Eli = LOCTEXT("SpkEli", "Eli");
	const FHeistObjectiveStep* S = GetActiveStep();
	const bool bFirstTalk = S && S->TargetId == HeistStoryIds::Rosa && State.MissionIndex == 0 && State.MissionStep == 0;
	const bool bSecondTalk = S && S->TargetId == HeistStoryIds::Rosa && State.MissionIndex == 0 && State.MissionStep == 2;

	if (bFirstTalk)
	{
		C.Lines = {
			Line(Rosa, LOCTEXT("R1", "Look what the tide dragged in. Four years, Eli, and you still walk in here like you owe me money.")),
			Line(Eli, LOCTEXT("E1", "Hi, Rosa.")),
			Line(Rosa, LOCTEXT("R2", "Your father would've been at that gate this morning. I'm sorry it was the bus.")),
			Line(Rosa, LOCTEXT("R3", "I kept your things in the lockbox in my office. Nobody touched them. Not even me. Mostly.")),
		};
		FHeistDialogueChoice City;
		City.Label = LOCTEXT("C1", "What's changed out there?");
		City.Flag = TEXT("Rosa_AskedCity");
		City.Response = {
			Line(Rosa, LOCTEXT("C1a", "Delphine changed everything. Half of Las Palmas flooded, and the half that dried out got bought up by Celeste Varga's people for pennies.")),
			Line(Rosa, LOCTEXT("C1b", "You'll see the fences. Her name's on half the lots on this street. Café Marisol's still open, the bodega's still open. For now.")),
			Line(Rosa, LOCTEXT("C1c", "Walk around before you go making plans. Get to know the place again. Things you notice now, you'll be glad of later.")),
		};
		FHeistDialogueChoice Rusty;
		Rusty.Label = LOCTEXT("C2", "I'm a little rusty.");
		Rusty.Flag = TEXT("Rosa_AskedControls");
		Rusty.Response = {
			Line(Rosa, LOCTEXT("C2a", "Rusty? You walked in on your own two feet. That's a start.")),
			Line(Rosa, LOCTEXT("C2b", "Look around. Talk to people. Pick things up, open doors, poke your nose in. Just don't break anything you can't pay for.")),
			Line(Eli, LOCTEXT("C2c", "Same old Rosa.")),
			Line(Rosa, LOCTEXT("C2d", "Same old shop. Same old rules.")),
		};
		FHeistDialogueChoice Work;
		Work.Label = LOCTEXT("C3", "How do I get back on my feet?");
		Work.Flag = TEXT("Rosa_AskedWork");
		Work.Response = {
			Line(Rosa, LOCTEXT("C3a", "Nobody's handing you a job the day you get out. When you're ready for the next thing, you go find it. Not before.")),
			Line(Rosa, LOCTEXT("C3b", "And nobody's chasing you anymore, Eli. You want to take a day and just walk the neighborhood? Take it. The work keeps.")),
		};
		FHeistDialogueChoice Dad;
		Dad.Label = LOCTEXT("C4", "What happened to Dad's claim?");
		Dad.Flag = TEXT("Rosa_AskedClaim");
		Dad.Response = {
			Line(Rosa, LOCTEXT("C4a", "The Santa Lucía. He found her, Eli. Forty feet down off Cayo Verde, with eight years of logs to prove it.")),
			Line(Rosa, LOCTEXT("C4b", "Then Varga's lawyers showed up with a survey that matched his line for line. Dated a month before his.")),
			Line(Rosa, LOCTEXT("C4c", "Now a crown off that wreck sits in a glass box downtown with her name on the plaque.")),
			Line(Eli, LOCTEXT("C4d", "The Meridian Crown.")),
			Line(Rosa, LOCTEXT("C4e", "Don't say it like that. I know that tone. That tone got you four years.")),
		};
		FHeistDialogueChoice Leave;
		Leave.Label = LOCTEXT("C5", "Let me get my things.");
		Leave.bEndsConversation = true;
		Leave.Response = {
			Line(Rosa, LOCTEXT("C5a", "Hey, kid. Come on back and take a look at that lockbox. Through the door behind me, office at the end of the hall. Key's in it.")),
		};
		C.Choices = { City, Rusty, Work, Dad, Leave };
		C.CompletionFlag = TEXT("Rosa_Intro");
		return C;
	}

	if (bSecondTalk)
	{
		C.Lines = {
			Line(Rosa, LOCTEXT("S1", "There. Now you look like a person again.")),
			Line(Rosa, LOCTEXT("S2", "One more thing. A woman came by last week asking about you. Blonde, careful. Paid cash for a watch she didn't want.")),
			Line(Rosa, LOCTEXT("S3", "June Lindquist. Said she'd be at Café Marisol when you're ready to talk about the Santa Lucía.")),
			Line(Rosa, LOCTEXT("S4", "And your father's truck's sitting in the county impound out on Route 19. Get it before they auction it. That's a start.")),
		};
		FHeistDialogueChoice WhoJune;
		WhoJune.Label = LOCTEXT("S5", "Who's June Lindquist?");
		WhoJune.Flag = TEXT("Rosa_AskedJune");
		WhoJune.Response = {
			Line(Rosa, LOCTEXT("S5a", "Says she used to dig through insurance claims for the Meridian Foundation. Says a lot of things. Ask her yourself.")),
		};
		FHeistDialogueChoice Go;
		Go.Label = LOCTEXT("S6", "I'll take it from here.");
		Go.bEndsConversation = true;
		Go.Response = {
			Line(Rosa, LOCTEXT("S6a", "Go get some air, mijo. Nobody's on a clock here. The city's not going anywhere. Most of it, anyway.")),
		};
		C.Choices = { WhoJune, Go };
		C.CompletionFlag = TEXT("Rosa_Briefing");
		return C;
	}

	// Ambient lines outside of her mission steps.
	if (!HasFlag(TEXT("Item_TruckKeys")) && HasFlag(TEXT("Rosa_Intro")))
	{
		C.Lines = { Line(Rosa, LOCTEXT("A1", "Lockbox is on my desk, end of the hall. What are you waiting for, an escort?")) };
	}
	else if (State.PlayMode == EHeistPlayMode::FreeRoam)
	{
		C.Lines = { Line(Rosa, LOCTEXT("A2", "Taking the long way around? Smart. The neighborhood changed. Learn it again.")) };
	}
	else if (State.CompletedMissions.Num() > 0)
	{
		C.Lines = {
			Line(Rosa, LOCTEXT("A3", "That truck's not getting itself out of impound, Eli.")),
			Line(Rosa, LOCTEXT("A3b", "And if you see June before I do, tell her I want my good pen back.")),
		};
	}
	else
	{
		C.Lines = { Line(Rosa, LOCTEXT("A4", "I'm open till nine. Don't make me close early.")) };
	}
	return C;
}

#undef LOCTEXT_NAMESPACE
