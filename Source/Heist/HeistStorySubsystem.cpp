#include "HeistStorySubsystem.h"

#include "HeistCampaignSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HeistWorldActors.h"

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

	/** A step against the clock; running out goes back to Retry (-1 = start this step again). */
	FHeistObjectiveStep Timed(FHeistObjectiveStep S, float Seconds, int32 Retry = -1)
	{
		S.TimeLimit = Seconds;
		S.RetryStep = Retry;
		return S;
	}

	FHeistObjectiveStep SkipIfLost(FHeistObjectiveStep S)
	{
		S.bSkipIfLost = true;
		return S;
	}

	/** Tail an NPC along a route given in city metres (x east, y north). */
	FHeistObjectiveStep Tail(FHeistObjectiveStep S, std::initializer_list<FVector2D> CityMetres, float SpeedCm)
	{
		for (const FVector2D& P : CityMetres) { S.Route.Add(FVector(P.X * 100.f, -P.Y * 100.f, 0.f)); }
		S.RouteSpeed = SpeedCm;
		return S;
	}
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
	Chapter(LOCTEXT("Ch2", "Phase Two"), LOCTEXT("Ch2T", "Everyone in this town is selling something."), true);
	Chapter(LOCTEXT("Ch3", "Storm Season"), LOCTEXT("Ch3T", "The gala goes on, rain or shine."), true);
	Chapter(LOCTEXT("Ch4", "The Meridian Job"), LOCTEXT("Ch4T", "One night. One vault. No second tries."), true);
	Chapter(LOCTEXT("Ch5", "Open Water"), LOCTEXT("Ch5T", "A new name, a long way from here."), true);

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

	const FText Alcazar = LOCTEXT("PlAlcazar", "Hotel Alcazar, Bayshore Drive");
	const FText Marina = LOCTEXT("PlMarina", "the marina, Bayshore Drive");
	auto Fallback = [this](const TCHAR* Giver, const FText& Place)
	{
		Missions.Last().FallbackGiverId = FName(Giver);
		Missions.Last().FallbackPlace = Place;
	};

	// ---- Chapter 2: Phase Two (playable). Getting in, and learning who guards the door.
	Add(TEXT("C2_GalaSeason"), 2, TEXT("June"), Cafe, LOCTEXT("C2a", "Gala Season"),
		LOCTEXT("C2aS", "Mara Okafor can get two people inside the Meridian Gala."), 0,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("June"), LOCTEXT("C2a0", "Meet June at Café Marisol."), FText::GetEmpty()),
			Step(EHeistObjectiveType::TalkTo, TEXT("Mara"), LOCTEXT("C2a1", "Find Mara Okafor outside the Hotel Alcazar."),
				LOCTEXT("C2a1h", "June: \"Bayshore Drive, the pink hotel. She'll be the one on two phones.\"")),
			Step(EHeistObjectiveType::Interact, TEXT("GalaBinder"), LOCTEXT("C2a2", "Take the guest binder from the catering cart behind the Pavilion."),
				LOCTEXT("C2a2h", "Mara: \"South side, by the water. Green cart. She leaves it there while she smokes.\"")),
			Step(EHeistObjectiveType::TalkTo, TEXT("Mara"), LOCTEXT("C2a3", "Bring the binder to Mara."),
				LOCTEXT("C2a3h", "Mara: \"Don't open it on the street. People read over shoulders in this town.\"")),
		});
	Add(TEXT("C2_OpenHouse"), 2, TEXT("Mara"), Alcazar, LOCTEXT("C2b", "Open House"),
		LOCTEXT("C2bS", "Walk the Meridian Pavilion as a visitor. Count the cameras."), 250,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("Mara"), LOCTEXT("C2b0", "Meet Mara at the Hotel Alcazar."), FText::GetEmpty()),
			Step(EHeistObjectiveType::ReachArea, TEXT("PavilionForecourt"), LOCTEXT("C2b1", "Walk into the Pavilion's open house."),
				LOCTEXT("C2b1h", "Mara: \"You're my assistant. Carry the clipboard and look bored. Nobody looks at the help.\"")),
			Step(EHeistObjectiveType::Interact, TEXT("PavilionPlan"), LOCTEXT("C2b2", "Look at the floor plan by the lobby glass."),
				LOCTEXT("C2b2h", "Mara: \"They put the whole building on an easel for the donors. Look at it like you're thinking about a check.\"")),
			Step(EHeistObjectiveType::Interact, TEXT("CameraBox"), LOCTEXT("C2b3", "Find where the camera lines run."),
				LOCTEXT("C2b3h", "Kenji, by text: \"Every camera there feeds one cabinet. Gray box, north end, waist high. Take a picture.\"")),
			Step(EHeistObjectiveType::Interact, TEXT("ServiceKeypad"), LOCTEXT("C2b4", "Get a look at the keypad on the service gate."),
				LOCTEXT("C2b4h", "Mara: \"The caterers come in through the north gate on gala night. Whatever code they use, I want to know it.\"")),
			SkipIfLost(Step(EHeistObjectiveType::TalkTo, TEXT("Kenji"), LOCTEXT("C2b5", "Show Kenji the camera cabinet."),
				LOCTEXT("C2b5h", "Kenji, by text: \"Bring me that picture. In person. I don't trust my phone either.\""))),
		});
	Fallback(TEXT("June"), Cafe);
	Add(TEXT("C2_Sentinel"), 2, TEXT("Dominic"), Taller, LOCTEXT("C2c", "Sentinel"),
		LOCTEXT("C2cS", "Follow Varga's head of security along the waterfront. Learn his habits."), 0,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("Dominic"), LOCTEXT("C2c0", "Find Dominic at Taller Ruiz."), FText::GetEmpty()),
			Step(EHeistObjectiveType::ReachArea, TEXT("Marina"), LOCTEXT("C2c1", "Go to the marina on Bayshore Drive."),
				LOCTEXT("C2c1h", "Dominic: \"Gray suit, no tie, walks like the sidewalk owes him money. Four o'clock, every day.\"")),
			Tail(Step(EHeistObjectiveType::Follow, TEXT("Harlan"), LOCTEXT("C2c2", "Follow Wade Harlan. Don't let him see you."),
				LOCTEXT("C2c2h", "Not too close, not too far. When he stops and looks back, be somewhere else.")),
				{ {-603.0, -36.0}, {-603.0, 0.0}, {-603.0, 60.0}, {-602.5, 104.0}, {-588.0, 118.0}, {-587.5, 150.0}, {-587.5, 205.0}, {-596.0, 216.0}, {-600.5, 219.5} }, 160.f),
			Step(EHeistObjectiveType::TalkTo, TEXT("SentinelGuard"), LOCTEXT("C2c3", "Talk to the guard at the service gate."),
				LOCTEXT("C2c3h", "He went in through the north gate. The man on it has been standing there all day. He's bored.")),
			Step(EHeistObjectiveType::TalkTo, TEXT("June"), LOCTEXT("C2c4", "Tell June what you learned."),
				LOCTEXT("C2c4h", "June: \"Café Marisol. And walk the long way, in case he's better at this than you.\"")),
		});
	Fallback(TEXT("June"), Cafe);

	// ---- Chapter 3: Storm Season (playable). A way out, an argument, and a rehearsal.
	Add(TEXT("C3_Saltgrass"), 3, TEXT("Alex"), Marina, LOCTEXT("C3a", "Saltgrass"),
		LOCTEXT("C3aS", "Alex Kessler has a boat and a grudge. First he wants to see you drive."), 0,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("Alex"), LOCTEXT("C3a0", "Find Alex Kessler at the marina."), FText::GetEmpty()),
			Step(EHeistObjectiveType::GetVehicle, TEXT("Fast"), LOCTEXT("C3a1", "Get something fast."),
				LOCTEXT("C3a1h", "Alex: \"Not a minivan. Something that does two-sixty and doesn't apologize for it.\"")),
			Step(EHeistObjectiveType::ReachArea, TEXT("Marina"), LOCTEXT("C3a2", "Bring it to the marina."),
				LOCTEXT("C3a2h", "Alex: \"I'll be on the dock with a stopwatch.\"")),
			Timed(Step(EHeistObjectiveType::ReachArea, TEXT("Exit2"), LOCTEXT("C3a3", "Make it to Exit 2 on the I-9."),
				LOCTEXT("C3a3h", "Alex: \"Off at 11th Street, where the old Glades road used to start. Clock's running.\"")), 110.f, 2),
			Timed(Step(EHeistObjectiveType::ReachArea, TEXT("Marina"), LOCTEXT("C3a4", "Get back to the marina."),
				LOCTEXT("C3a4h", "Alex: \"Now back. Same clock. The storm won't wait and neither will Sentinel.\"")), 110.f, 2),
			Step(EHeistObjectiveType::TalkTo, TEXT("Alex"), LOCTEXT("C3a5", "Talk to Alex."), FText::GetEmpty()),
		});
	Add(TEXT("C3_FaultLines"), 3, TEXT("June"), Cafe, LOCTEXT("C3b", "Fault Lines"),
		LOCTEXT("C3bS", "The crew argues about the split. Hold it together."), 0,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("June"), LOCTEXT("C3b0", "Meet June at Café Marisol."), FText::GetEmpty()),
			SkipIfLost(Step(EHeistObjectiveType::TalkTo, TEXT("Kenji"), LOCTEXT("C3b1", "Ask Kenji what he wants from the vault."),
				LOCTEXT("C3b1h", "June: \"Kenji wants something too. Everybody does. Find out what.\""))),
			Step(EHeistObjectiveType::TalkTo, TEXT("Benny"), LOCTEXT("C3b2", "Ask Benny about a buyer."),
				LOCTEXT("C3b2h", "June: \"Nobody in Port Alamar can sell what's in that vault. Benny says he knows somebody. Benny says a lot of things.\"")),
			SkipIfLost(Step(EHeistObjectiveType::TalkTo, TEXT("Dominic"), LOCTEXT("C3b3", "Ask Dominic about the vault door's bad habit."),
				LOCTEXT("C3b3h", "June: \"He's been hinting about that door for weeks. Make him say it.\""))),
			Step(EHeistObjectiveType::TalkTo, TEXT("June"), LOCTEXT("C3b4", "Tell June where everyone stands."), FText::GetEmpty()),
		});
	Add(TEXT("C3_DryRun"), 3, TEXT("June"), Cafe, LOCTEXT("C3c", "Dry Run"),
		LOCTEXT("C3cS", "Rehearse the getaway, end to end, against the clock."), 400,
		{
			Step(EHeistObjectiveType::TalkTo, TEXT("June"), LOCTEXT("C3c0", "Meet June at Café Marisol."), FText::GetEmpty()),
			Step(EHeistObjectiveType::GetVehicle, TEXT("Any"), LOCTEXT("C3c1", "Get a car."),
				LOCTEXT("C3c1h", "June: \"Anything with four wheels and a full tank. Nothing with a name on the side.\"")),
			Step(EHeistObjectiveType::ReachArea, TEXT("PavilionGate"), LOCTEXT("C3c2", "Drive to the Pavilion's service gate."),
				LOCTEXT("C3c2h", "June: \"The clock starts at the north gate. That's where we'll come out.\"")),
			Timed(Step(EHeistObjectiveType::ReachArea, TEXT("I9Deck"), LOCTEXT("C3c3", "Get on the I-9 at Calusa Boulevard."),
				LOCTEXT("C3c3h", "June: \"South on Calusa, up the ramp. Don't run anyone over. That's the whole plan.\"")), 90.f, 2),
			Timed(Step(EHeistObjectiveType::ReachArea, TEXT("Exit2"), LOCTEXT("C3c4", "Take the I-9 east to Exit 2."),
				LOCTEXT("C3c4h", "June: \"Exit 2, 11th Street. If Sentinel follows us, this is where we lose them.\"")), 60.f, 2),
			Timed(Step(EHeistObjectiveType::ReachArea, TEXT("Marina"), LOCTEXT("C3c5", "Get to the marina."),
				LOCTEXT("C3c5h", "June: \"Back west to the boat. Any way you like. Just fast.\"")), 150.f, 2),
			SkipIfLost(Step(EHeistObjectiveType::TalkTo, TEXT("Alex"), LOCTEXT("C3c6", "Talk to Alex on the dock."), FText::GetEmpty())),
		});
	// ---- Chapters 4 and 5: the job, and what it costs (HeistStoryFinale.cpp).
	BuildFinaleMissions();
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
	if (!Next) { return Fail(IsStoryFinished() ? LOCTEXT("DoneAll", "That's Eli's story. Port Alamar's still here.") : LOCTEXT("Done", "That's the whole story. For now.")); }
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

FName UHeistStorySubsystem::EffectiveGiver(const FHeistMissionDef& M) const
{
	if (!M.FallbackGiverId.IsNone() && GetCrewStatus(M.GiverId) == EHeistCrewStatus::Lost) { return M.FallbackGiverId; }
	return M.GiverId;
}

FName UHeistStorySubsystem::GetAvailableGiver() const
{
	FText Why;
	if (!CanStartNextMission(&Why)) { return NAME_None; }
	const FHeistMissionDef* Next = GetNextMission();
	return Next ? EffectiveGiver(*Next) : NAME_None;
}

FText UHeistStorySubsystem::GetNextStepText() const
{
	FText Why;
	if (!CanStartNextMission(&Why)) { return Why; }
	const FHeistMissionDef* Next = GetNextMission();
	const FName Giver = Next ? EffectiveGiver(*Next) : NAME_None;
	const bool bFallback = Next && Giver != Next->GiverId;
	const FHeistCrewDef* Who = CrewDefs.FindByPredicate([Giver](const FHeistCrewDef& D) { return D.Id == Giver; });
	const FText Name = Who ? Who->Name : FText::FromName(Giver);
	return FText::Format(LOCTEXT("NextStep", "Find {0}: {1}."), Name, Next ? (bFallback ? Next->FallbackPlace : Next->GiverPlace) : FText::GetEmpty());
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
		// That talk was the mission's first step (with the giver, or the fallback giver standing in).
		if (StartNextMission())
		{
			const FHeistObjectiveStep* First = GetActiveStep();
			if (First && First->Type == EHeistObjectiveType::TalkTo) { AdvanceStep(); }
		}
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
	SkipLostSteps();
	OnObjectiveChanged.Broadcast();
}

void UHeistStorySubsystem::SkipLostSteps()
{
	// "Talk to Kenji" means nothing once Kenji has walked away: those steps fall out of the mission.
	// So do the steps of a branch the player didn't take.
	while (const FHeistObjectiveStep* S = GetActiveStep())
	{
		if (!IsStepSkipped(*S)) { return; }
		const FHeistMissionDef* M = GetActiveMission();
		if (State.MissionStep + 1 >= M->Steps.Num()) { CompleteActiveMission(); return; }
		++State.MissionStep;
	}
}

FName UHeistStorySubsystem::NextMissionId() const
{
	const FHeistMissionDef* Next = GetAvailableGiver().IsNone() ? nullptr : GetNextMission();
	return Next ? Next->Id : NAME_None;
}

FName UHeistStorySubsystem::ActiveMissionId() const
{
	const FHeistMissionDef* M = GetActiveMission();
	return M ? M->Id : NAME_None;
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
	const bool bLast = Missions.Num() > 0 && Missions.Last().Id == Done.Id;
	if (bLast) { State.Decisions.Add(TEXT("Ending"), GetEnding().Id); }
	// The last mission of a chapter closes it and opens the next.
	const TArray<int32> InChapter = GetChapterMissionIndices(Done.Chapter);
	const bool bChapterDone = InChapter.Num() > 0 && InChapter.Last() == State.MissionIndex - 1;
	if (bChapterDone && !State.CompletedChapters.Contains(Done.Chapter))
	{
		State.CompletedChapters.Add(Done.Chapter);
		State.Chapter = FMath::Min(Done.Chapter + 1, FMath::Max(1, Chapters.Num()));
		if (const FHeistChapterDef* C = GetChapter(Done.Chapter)) { OnChapterCompleted.Broadcast(*C); }
	}
	OnObjectiveChanged.Broadcast();
	if (bLast) { OnStoryEnded.Broadcast(GetEnding()); }
}

bool UHeistStorySubsystem::IsStepSkipped(const FHeistObjectiveStep& S) const
{
	if (S.bSkipIfLost && GetCrewStatus(S.TargetId) == EHeistCrewStatus::Lost) { return true; }
	return !S.OnlyIfDecision.IsNone() && GetDecision(S.OnlyIfDecision) != S.OnlyIfValue;
}

bool UHeistStorySubsystem::IsTalkStep(FName NpcId) const
{
	return StepMatches(EHeistObjectiveType::TalkTo, NpcId);
}

FHeistConversation UHeistStorySubsystem::GetConversation(FName NpcId) const
{
	FHeistConversation Finale;
	if (FinaleConversation(NpcId, Finale)) { return Finale; }
	if (NpcId == TEXT("Rosa")) { return RosaConversation(); }
	if (NpcId == TEXT("June")) { return JuneConversation(); }
	if (NpcId == TEXT("SalesRep")) { return SalesRepConversation(); }
	if (NpcId == TEXT("Kenji")) { return KenjiConversation(); }
	if (NpcId == TEXT("Dominic")) { return DominicConversation(); }
	if (NpcId == TEXT("Benny")) { return BennyConversation(); }
	if (NpcId == TEXT("Ortega")) { return OrtegaConversation(); }
	if (NpcId == TEXT("Mara")) { return MaraConversation(); }
	if (NpcId == TEXT("Harlan")) { return HarlanConversation(); }
	if (NpcId == TEXT("SentinelGuard")) { return GuardConversation(); }
	if (NpcId == TEXT("Alex")) { return AlexConversation(); }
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
	const FName NextId = GetAvailableGiver() == TEXT("June") ? NextMissionId() : NAME_None;
	const FName Active = ActiveMissionId();
	if (NextId == TEXT("C2_GalaSeason"))
	{
		C.Lines = {
			Line(June, LOCTEXT("J2a1", "The gala's in three weeks. Black tie, four hundred guests, and Varga's vault right under the dance floor.")),
			Line(June, LOCTEXT("J2a2", "We need two names on the guest list. Mara Okafor plans parties for that crowd. She's at the Hotel Alcazar most afternoons.")),
			Line(June, LOCTEXT("J2a3", "Her family had the Sea Breeze Motel on Pelican Street. Varga bought them out after Delphine for about what a used car costs.")),
		};
		C.Choices = {
			Choice(LOCTEXT("J2aC1", "Can we trust her?"), {
				Line(June, LOCTEXT("J2aC1a", "Nobody in this town is trustworthy. She's angry. That's close enough.")) }, false, TEXT("June_AskedMara")),
			Choice(LOCTEXT("J2aC2", "I'll go talk to her."), {
				Line(June, LOCTEXT("J2aC2a", "Be charming. If you can't manage charming, be quick.")) }, true),
		};
		return C;
	}
	if (NextId == TEXT("C2_OpenHouse"))      // standing in for Mara
	{
		C.Lines = {
			Line(June, LOCTEXT("J2b1", "Mara called me. She put your name on the Pavilion's open-house list, like you asked.")),
			Line(June, LOCTEXT("J2b2", "She also said if she sees your face again she calls Sentinel. What did you say to her?")),
			Line(Eli, LOCTEXT("J2b3", "Something I shouldn't have.")),
			Line(June, LOCTEXT("J2b4", "Well. You're going in alone, then. Look at the floor plan, find where the cameras are wired, and look at the service gate.")),
		};
		return C;
	}
	if (NextId == TEXT("C2_Sentinel"))       // standing in for Dominic
	{
		C.Lines = {
			Line(June, LOCTEXT("J2c1", "Wade Harlan runs Sentinel Gulf. Varga's security, the Pavilion, all of it.")),
			Line(June, LOCTEXT("J2c2", "He walks the marina every afternoon at four like he's inspecting troops. Follow him. See where he goes and who he talks to.")),
			Line(June, LOCTEXT("J2c3", "Don't get clever. Don't get close.")),
		};
		return C;
	}
	if (NextId == TEXT("C3_FaultLines"))
	{
		C.Lines = {
			Line(June, LOCTEXT("J3b1", "Sit down. We need to talk about money before the money exists. That's when people are still polite.")),
			Line(June, LOCTEXT("J3b2", "Kenji wants the ledger. Benny wants a cut for his buyer. Dominic wants to be left alone. And I want to know how we split it.")),
		};
		C.Choices = {
			Decide(LOCTEXT("J3bD1", "Even split. Everyone the same."), TEXT("Split"), TEXT("Even"), {
				Line(June, LOCTEXT("J3bD1a", "Fair. Fair gets people killed sometimes, but fair.")) }),
			Decide(LOCTEXT("J3bD2", "Whoever takes the biggest risk takes the biggest cut."), TEXT("Split"), TEXT("Risk"), {
				Line(June, LOCTEXT("J3bD2a", "Then everyone will tell you their job is the dangerous one. Fine. I'll keep score.")) }),
			Decide(LOCTEXT("J3bD3", "You planned it. You take more."), TEXT("Split"), TEXT("JuneMore"), {
				Line(June, LOCTEXT("J3bD3a", "...I wasn't going to ask. Thank you, Eli.")) }),
		};
		return C;
	}
	if (NextId == TEXT("C3_DryRun"))
	{
		C.Lines = {
			Line(June, LOCTEXT("J3c1", "Tonight we run it. Every street, every turn, start to finish.")),
			Line(June, LOCTEXT("J3c2", "The clock starts at the Pavilion's north gate. Calusa to the I-9, east to Exit 2, then back west to the marina.")),
			Line(June, LOCTEXT("J3c3", "If you can do it tonight with nobody chasing you, you might do it on gala night with everybody chasing you.")),
		};
		return C;
	}
	if (IsTalkStep(TEXT("June")) && Active == TEXT("C2_Sentinel"))
	{
		const bool bBribed = GetDecision(TEXT("Guard_Deal")) == TEXT("Bribed");
		C.Lines = {
			Line(Eli, LOCTEXT("J2d1", "Harlan checks the Pavilion's north gate himself. Every day, same time, same walk.")),
			Line(Eli, bBribed ? LOCTEXT("J2d2a", "Shifts change at six and midnight. Two on the gate, one on the cameras.")
			                  : LOCTEXT("J2d2b", "The guards work twelve hours, six to six. They hate it.")),
			Line(June, LOCTEXT("J2d3", "A habit. Habits are holes.")),
			Line(June, LOCTEXT("J2d4", "So we have a way in. Now we need a way out, and the causeway closes when the storm comes.")),
			Line(June, LOCTEXT("J2d5", "Alex Kessler runs charters out of the marina. Ex-Coast Guard. He hates Harlan more than we do, and he has a boat.")),
		};
		return C;
	}
	if (IsTalkStep(TEXT("June")) && Active == TEXT("C3_FaultLines"))
	{
		const bool bLedger = GetDecision(TEXT("Kenji_Ledger")) == TEXT("Copy");
		const bool bBenny = GetDecision(TEXT("Buyer")) == TEXT("Benny");
		C.Lines = {
			Line(June, LOCTEXT("J3d1", "Well? Who's still with us?")),
			Line(Eli, bLedger ? LOCTEXT("J3d2a", "Kenji copies the ledger on the night. He won't do it any other way.")
			                  : LOCTEXT("J3d2b", "No ledger. We go in for the money and we come out with the money.")),
			Line(Eli, bBenny ? LOCTEXT("J3d3a", "Benny's buyer takes the crown. Twenty percent.")
			                 : LOCTEXT("J3d3b", "We sell it ourselves. Benny's not happy.")),
			Line(June, LOCTEXT("J3d4", "Then that's the plan. One more thing before it's real: we rehearse.")),
		};
		return C;
	}
	if (NextId == TEXT("C1_Ventanita"))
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
	if (IsTalkStep(TEXT("June")) && Active == TEXT("C1_Ventanita"))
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
	const FName Active = ActiveMissionId();
	if (IsTalkStep(TEXT("Kenji")) && Active == TEXT("C2_OpenHouse"))
	{
		C.Lines = {
			Line(Kenji, LOCTEXT("K2a1", "Show me. ...Okay. That's the camera trunk. Every lens in the Pavilion runs through that cabinet.")),
			Line(Kenji, LOCTEXT("K2a2", "And it's on the same network as the foundation's mail server. Somebody saved a lot of money on IT.")),
			Line(Kenji, LOCTEXT("K2a3", "If I get ten minutes at that box, I can loop the cameras. Four minutes of the same empty hallway, over and over.")),
			Line(Eli, LOCTEXT("K2a4", "Four minutes.")),
			Line(Kenji, LOCTEXT("K2a5", "You wanted a miracle, you should've hired a priest.")),
		};
		return C;
	}
	if (IsTalkStep(TEXT("Kenji")) && Active == TEXT("C3_FaultLines"))
	{
		C.Lines = {
			Line(Kenji, LOCTEXT("K3a1", "June says we're dividing up the money. I want something else.")),
			Line(Kenji, LOCTEXT("K3a2", "Varga keeps a second set of books in the vault. Who really paid for Phase Two, who got paid to look away. The black ledger.")),
			Line(Kenji, LOCTEXT("K3a3", "I copy it. Ninety seconds. Then everybody in Port Alamar gets to read it.")),
		};
		C.Choices = {
			Decide(LOCTEXT("K3aD1", "Copy it. Let them all read it."), TEXT("Kenji_Ledger"), TEXT("Copy"), {
				Line(Kenji, LOCTEXT("K3aD1a", "Yes. Okay. Yes. I'm buying a new drive tonight.")) }),
			Decide(LOCTEXT("K3aD2", "No. Ninety seconds is how people get caught."), TEXT("Kenji_Ledger"), TEXT("Leave"), {
				Line(Kenji, LOCTEXT("K3aD2a", "Right. The money. I'll do the cameras. That's all I'm doing.")) }),
		};
		return C;
	}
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
	if (IsTalkStep(TEXT("Kenji")) && Active == TEXT("C1_Unlocked"))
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
	const FName NextId = GetAvailableGiver() == TEXT("Dominic") ? NextMissionId() : NAME_None;
	const FName Active = ActiveMissionId();
	if (NextId == TEXT("C2_Sentinel"))
	{
		C.Lines = {
			Line(Dom, LOCTEXT("D2a1", "You want the Pavilion, you need to know Wade Harlan. Sentinel Gulf. Varga's security.")),
			Line(Dom, LOCTEXT("D2a2", "He walks the marina every afternoon like he owns it. He doesn't. She does.")),
			Line(Dom, LOCTEXT("D2a3", "Follow him. Not close. He looks back. Men like him always look back.")),
		};
		C.Choices = {
			Choice(LOCTEXT("D2aC1", "How do you know him?"), {
				Line(Dom, LOCTEXT("D2aC1a", "He came to my shop in ninety-eight and asked who else had the combination to that door. I said nobody. He didn't believe me either.")) }, false, TEXT("Dominic_AskedHarlan")),
			Choice(LOCTEXT("D2aC2", "Four o'clock. Got it."), { Line(Dom, LOCTEXT("D2aC2a", "Wear something boring.")) }, true),
		};
		return C;
	}
	if (IsTalkStep(TEXT("Dominic")) && Active == TEXT("C3_FaultLines"))
	{
		C.Lines = {
			Line(Eli, LOCTEXT("D3a1", "The vault door. Its bad habit. Tell me.")),
			Line(Dom, LOCTEXT("D3a2", "...When the power fails, the door's backup battery holds the bolts. That's the good part.")),
			Line(Dom, LOCTEXT("D3a3", "The bad part: when the power comes back, the lock reboots. Ninety seconds where it doesn't remember it's locked.")),
			Line(Dom, LOCTEXT("D3a4", "I told the foundation in ninety-eight. They said it would cost too much to fix. Twenty-eight years they've been saving that money.")),
			Line(Eli, LOCTEXT("D3a5", "And if the city's power goes out on gala night?")),
			Line(Dom, LOCTEXT("D3a6", "Storm season. It always goes out.")),
		};
		C.CompletionFlag = TEXT("Know_VaultReboot");
		return C;
	}
	if (NextId == TEXT("C1_OldDebts"))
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
	if (IsTalkStep(TEXT("Dominic")) && Active == TEXT("C1_OldDebts"))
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
	if (IsTalkStep(TEXT("Benny")) && ActiveMissionId() == TEXT("C3_FaultLines"))
	{
		C.Lines = {
			Line(Benny, LOCTEXT("N3a1", "Rosa's boy again. I hear you're shopping for something big.")),
			Line(Benny, LOCTEXT("N3a2", "Something like what you're shopping for, nobody in Port Alamar can sell. Too famous. Too heavy.")),
			Line(Benny, LOCTEXT("N3a3", "I know a man in Nassau who doesn't read the papers. Twenty percent, and it's gone by morning.")),
		};
		C.Choices = {
			Decide(LOCTEXT("N3aD1", "Twenty percent. Set it up."), TEXT("Buyer"), TEXT("Benny"), {
				Line(Benny, LOCTEXT("N3aD1a", "See? We get along. I always said that about you. Well. I said it once.")) }),
			Decide(LOCTEXT("N3aD2", "We'll find our own buyer."), TEXT("Buyer"), TEXT("Self"), {
				Line(Benny, LOCTEXT("N3aD2a", "Sure. Go find one. I'll be here when you can't.")) }),
		};
		return C;
	}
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

FHeistConversation UHeistStorySubsystem::MaraConversation() const
{
	FHeistConversation C;
	const FText Mara = LOCTEXT("SpkMara", "Mara");
	const FText Eli = SpkEli();
	const FName Active = ActiveMissionId();
	if (IsTalkStep(TEXT("Mara")) && Active == TEXT("C2_GalaSeason") && State.MissionStep == 1)
	{
		C.Lines = {
			Line(Mara, LOCTEXT("M2a1", "If you're with the caterers, the loading dock is round the back. If you're with the press, I'm not here.")),
			Line(Eli, LOCTEXT("M2a2", "June Lindquist sent me.")),
			Line(Mara, LOCTEXT("M2a3", "June. The one who got fired for reading. Let me guess. The gala.")),
			Line(Eli, LOCTEXT("M2a4", "Two invitations.")),
			Line(Mara, LOCTEXT("M2a5", "Invitations aren't printed yet. The guest list lives in the caterer's binder, and the caterer leaves it on her cart behind the Pavilion while she smokes.")),
			Line(Mara, LOCTEXT("M2a6", "Bring me that binder and I'll make two of those names yours.")),
		};
		C.Choices = {
			Choice(LOCTEXT("M2aC1", "Why help us?"), {
				Line(Mara, LOCTEXT("M2aC1a", "Varga bought my mother's motel for nineteen thousand dollars. It's a parking garage now.")),
				Line(Mara, LOCTEXT("M2aC1b", "I park there sometimes. Just to be rude.")) }, false, TEXT("Mara_AskedWhy")),
			Choice(LOCTEXT("M2aC2", "I'll get the binder."), { Line(Mara, LOCTEXT("M2aC2a", "Green cart. South side. Walk like you're supposed to be there.")) }, true),
		};
		return C;
	}
	if (IsTalkStep(TEXT("Mara")) && Active == TEXT("C2_GalaSeason"))
	{
		C.Lines = {
			Line(Mara, LOCTEXT("M2b1", "Let me see. ...Tremaine Wallace and guest. Old money, never shows, sends a check every year.")),
			Line(Mara, LOCTEXT("M2b2", "Congratulations, Mr. Wallace. You're on the list.")),
			Line(Mara, LOCTEXT("M2b3", "Now. What do I get?")),
		};
		C.Choices = {
			Decide(LOCTEXT("M2bD1", "A full share, same as everyone."), TEXT("Mara_Deal"), TEXT("In"), {
				Line(Mara, LOCTEXT("M2bD1a", "Same as everyone. I like how that sounds. I'm in.")) }),
			Decide(LOCTEXT("M2bD2", "$250 now, for your trouble."), TEXT("Mara_Deal"), TEXT("Paid"), {
				Line(Mara, LOCTEXT("M2bD2a", "Cash. How old-fashioned. Fine, I'm in. For now.")) }, 250),
			Decide(LOCTEXT("M2bD3", "You keep your job. Varga never hears about this binder."), TEXT("Mara_Deal"), TEXT("Threat"), {
				Line(Mara, LOCTEXT("M2bD3a", "...You'll have your names. And then I never want to see you again.")) }),
		};
		return C;
	}
	if (GetAvailableGiver() == TEXT("Mara"))
	{
		C.Lines = {
			Line(Mara, LOCTEXT("M2c1", "The Pavilion's doing an open house for donors today. You're my assistant.")),
			Line(Mara, LOCTEXT("M2c2", "Look at the floor plan. Find where the cameras are wired. And look at the service gate. The caterers use it on gala night.")),
			Line(Mara, LOCTEXT("M2c3", "Don't touch anything that's roped off. Don't eat the shrimp. The shrimp are for donors.")),
		};
		return C;
	}
	switch (GetCrewStatus(TEXT("Mara")))
	{
	case EHeistCrewStatus::Recruited: C.Lines = { Line(Mara, LOCTEXT("M2d1", "If anyone asks, you're from the florist.")) }; break;
	case EHeistCrewStatus::Lost: C.Lines = { Line(Mara, LOCTEXT("M2d2", "We're done. You have your names. Walk.")) }; break;
	default: C.Lines = { Line(Mara, LOCTEXT("M2d3", "Are you lost? The Alcazar has a dress code. It's mostly \"don't.\"")) }; break;
	}
	return C;
}

FHeistConversation UHeistStorySubsystem::HarlanConversation() const
{
	FHeistConversation C;
	const FText Harlan = LOCTEXT("SpkHarlan", "Wade Harlan");
	C.Lines = { Line(Harlan, StepMatches(EHeistObjectiveType::Follow, TEXT("Harlan"))
		? LOCTEXT("H1", "Do I know you? ...Didn't think so. Keep walking, friend.")
		: LOCTEXT("H2", "Private dock. Unless you've got a boat here, you don't.")) };
	return C;
}

FHeistConversation UHeistStorySubsystem::GuardConversation() const
{
	FHeistConversation C;
	const FText Guard = LOCTEXT("SpkGuard", "Sentinel guard");
	const FText Eli = SpkEli();
	if (IsTalkStep(TEXT("SentinelGuard")))
	{
		C.Lines = {
			Line(Guard, LOCTEXT("G1", "Gate's closed. Deliveries go round on Bayshore.")),
			Line(Eli, LOCTEXT("G2", "Was that Wade Harlan who just went in?")),
			Line(Guard, LOCTEXT("G3", "Who's asking?")),
		};
		C.Choices = {
			Decide(LOCTEXT("GD1", "$150 says you tell me when the shifts change."), TEXT("Guard_Deal"), TEXT("Bribed"), {
				Line(Guard, LOCTEXT("GD1a", "...Six and midnight. Two on the gate, one watching cameras. Harlan walks it himself at four.")),
				Line(Guard, LOCTEXT("GD1b", "You didn't hear it from me. You didn't hear anything.")) }, 150),
			Decide(LOCTEXT("GD2", "Long day? I used to do nights at the port."), TEXT("Guard_Deal"), TEXT("Chatted"), {
				Line(Guard, LOCTEXT("GD2a", "Twelve hours. Six to six. And the boss checks this gate himself every day, like it's going to walk off.")),
				Line(Guard, LOCTEXT("GD2b", "Go on. Before he comes back out.")) }),
		};
		return C;
	}
	C.Lines = { Line(Guard, LOCTEXT("G4", "Keep moving. This gate's not for you.")) };
	return C;
}

FHeistConversation UHeistStorySubsystem::AlexConversation() const
{
	FHeistConversation C;
	const FText Alex = LOCTEXT("SpkAlex", "Alex");
	const FText Eli = SpkEli();
	const FName Active = ActiveMissionId();
	if (GetAvailableGiver() == TEXT("Alex"))
	{
		C.Lines = {
			Line(Alex, LOCTEXT("X1", "You're June's guy. She said you'd be taller.")),
			Line(Alex, LOCTEXT("X2", "She says you need a boat on gala night. I've got a boat. What I don't have is a reason.")),
			Line(Eli, LOCTEXT("X3", "Wade Harlan runs the security.")),
			Line(Alex, LOCTEXT("X4", "...After Delphine, Harlan's men pulled my brother out of a flooded house. Said he was looting. It was his house.")),
			Line(Alex, LOCTEXT("X5", "Okay. First I see how you drive. Get something fast. Not a minivan.")),
		};
		return C;
	}
	if (IsTalkStep(TEXT("Alex")) && Active == TEXT("C3_Saltgrass"))
	{
		C.Lines = {
			Line(Alex, LOCTEXT("X6", "Not bad. You drive like somebody's chasing you. On the night, somebody will be.")),
			Line(Alex, LOCTEXT("X7", "From the dock it's twenty minutes through the Saltgrass channels with the lights off. Sentinel's boats don't go in there. They don't know how.")),
			Line(Alex, LOCTEXT("X8", "So. What do I get out of it?")),
		};
		C.Choices = {
			Decide(LOCTEXT("XD1", "You'll get your shot at Harlan."), TEXT("Alex_Harlan"), TEXT("Revenge"), {
				Line(Alex, LOCTEXT("XD1a", "That's all I wanted to hear.")) }),
			Decide(LOCTEXT("XD2", "A full share. Harlan stays out of it."), TEXT("Alex_Harlan"), TEXT("Share"), {
				Line(Alex, LOCTEXT("XD2a", "Money spends. Fine. But if he's standing in front of me on the night, I'm not walking round him.")) }),
			Decide(LOCTEXT("XD3", "I need a driver, not a vendetta."), TEXT("Alex_Harlan"), TEXT("Refused"), {
				Line(Alex, LOCTEXT("XD3a", "Then find another driver.")) }),
		};
		return C;
	}
	if (IsTalkStep(TEXT("Alex")) && Active == TEXT("C3_DryRun"))
	{
		C.Lines = {
			Line(Alex, LOCTEXT("X9", "Gate to dock. That's the run. Do it like that on the night and I'll have the engine warm.")),
			Line(Alex, LOCTEXT("X10", "Radio says Ines turns this way by the weekend. The gala's not moving. Neither are we.")),
		};
		return C;
	}
	switch (GetCrewStatus(TEXT("Alex")))
	{
	case EHeistCrewStatus::Recruited: C.Lines = { Line(Alex, LOCTEXT("X11", "Tide's out at nine. Don't be late.")) }; break;
	case EHeistCrewStatus::Lost: C.Lines = { Line(Alex, LOCTEXT("X12", "Charters are four hundred an hour. You can't afford me.")) }; break;
	default: C.Lines = { Line(Alex, LOCTEXT("X13", "Charters, fishing, sunset cruises. No, I don't do bachelor parties.")) }; break;
	}
	return C;
}

// ------------------------------------------------------------------ timed steps, tailing, cars

float UHeistStorySubsystem::GetStepTimeLeft() const
{
	const FHeistObjectiveStep* S = GetActiveStep();
	return S && S->TimeLimit > 0.f ? FMath::Max(0.f, S->TimeLimit - StepTime) : -1.f;
}

void UHeistStorySubsystem::FailStep(const FText& Title, const FText& Body)
{
	const FHeistObjectiveStep* S = GetActiveStep();
	if (!S) { return; }
	if (S->RetryStep >= 0) { State.MissionStep = S->RetryStep; }
	StepTime = 0.f;
	TimedStepKey = -1;
	bTailStarted = false;
	if (AHeistNPC* N = TailTarget.Get()) { N->ResetRoute(); }
	OnToast.Broadcast(Title, Body);
	OnObjectiveChanged.Broadcast();
}

void UHeistStorySubsystem::Update(float Dt, APawn* PlayerPawn)
{
	if (State.PlayMode != EHeistPlayMode::Storyline) { return; }
	const FHeistObjectiveStep* S = GetActiveStep();
	if (!S)
	{
		TailDistance = -1.f;
		return;
	}
	// A new step restarts its clock.
	const int32 Key = State.MissionIndex * 100 + State.MissionStep;
	if (Key != TimedStepKey)
	{
		TimedStepKey = Key;
		StepTime = 0.f;
		bTailStarted = false;
		StepArea = nullptr;
		AreaSearch = 0.f;
	}
	StepTime += Dt;
	// Already standing (or parked) in the place the step asks for, or it streamed in around you:
	// a plain "is he inside the box" check, since no overlap begins in either case.
	if (S->Type == EHeistObjectiveType::ReachArea && PlayerPawn)
	{
		if (!StepArea.IsValid() && (AreaSearch -= Dt) <= 0.f)
		{
			AreaSearch = 0.5f;
			for (TActorIterator<AHeistAreaVolume> It(PlayerPawn->GetWorld()); It; ++It) { if (It->AreaId == S->TargetId) { StepArea = *It; break; } }
		}
		if (const AHeistAreaVolume* A = StepArea.Get())
		{
			if (A->GetComponentsBoundingBox(true).IsInsideOrOn(PlayerPawn->GetActorLocation())) { StepArea = nullptr; NotifyReachedArea(S->TargetId); return; }
		}
	}
	if (S->TimeLimit > 0.f && StepTime > S->TimeLimit)
	{
		FailStep(LOCTEXT("TooSlow", "Too slow"), LOCTEXT("TooSlowBody", "Run it again."));
		return;
	}
	if (S->Type == EHeistObjectiveType::Follow) { UpdateTail(Dt, PlayerPawn); }
	else { TailDistance = -1.f; bTailGlance = false; }
	// Already at the wheel of the right kind of car when the step begins.
	if (S->Type == EHeistObjectiveType::GetVehicle) { CheckVehicleStep(false); }
}

void UHeistStorySubsystem::UpdateTail(float Dt, APawn* PlayerPawn)
{
	const FHeistObjectiveStep* S = GetActiveStep();
	UWorld* W = PlayerPawn ? PlayerPawn->GetWorld() : nullptr;
	if (!S || !W) { return; }
	if (!TailTarget.IsValid() || TailTarget->NpcId != S->TargetId)
	{
		TailTarget = nullptr;
		for (TActorIterator<AHeistNPC> It(W); It; ++It) { if (It->NpcId == S->TargetId) { TailTarget = *It; break; } }
	}
	AHeistNPC* N = TailTarget.Get();
	if (!N) { TailDistance = -1.f; return; }       // not streamed in yet
	const FVector ToPlayer = PlayerPawn->GetActorLocation() - N->GetActorLocation();
	TailDistance = ToPlayer.Size2D() / 100.f;
	if (!bTailStarted)
	{
		// He sets off once you're watching from a sensible distance, not while you're in his face.
		if (TailDistance < 9.f || TailDistance > 40.f) { return; }
		bTailStarted = true;
		TailTooClose = TailTooFar = 0.f;
		N->BeginRoute(S->Route, S->RouteSpeed);
	}
	bTailGlance = N->IsLookingBack();
	// Seen: right on his heels, or in front of him and near while he looks back.
	const bool bFacing = FVector::DotProduct(N->GetActorForwardVector(), ToPlayer.GetSafeNormal2D()) > 0.4f;
	const bool bSeen = TailDistance < 6.f || (bTailGlance && bFacing && TailDistance < 18.f);
	TailTooClose = bSeen ? TailTooClose + Dt : FMath::Max(0.f, TailTooClose - Dt);
	TailTooFar = TailDistance > 50.f ? TailTooFar + Dt : 0.f;
	if (TailTooClose > 1.2f)
	{
		FailStep(LOCTEXT("Spotted", "He saw you"), LOCTEXT("SpottedBody", "Back off and pick him up again from the start."));
		return;
	}
	if (TailTooFar > 5.f)
	{
		FailStep(LOCTEXT("Lost", "You lost him"), LOCTEXT("LostBody", "Pick him up again from the start."));
		return;
	}
	if (N->IsRouteDone())
	{
		TailDistance = -1.f;
		bTailGlance = false;
		N->Vanish();      // through the gate and gone
		AdvanceStep();
	}
}

void UHeistStorySubsystem::NotifyEnteredVehicle(float TopSpeedKmh)
{
	LastTopSpeed = TopSpeedKmh;
	CheckVehicleStep(true);
}

void UHeistStorySubsystem::CheckVehicleStep(bool bJustGotIn)
{
	const FHeistObjectiveStep* S = GetActiveStep();
	if (!S || S->Type != EHeistObjectiveType::GetVehicle || LastTopSpeed < 0.f) { return; }
	if (S->TargetId == TEXT("Fast") && LastTopSpeed < FastCarKmh)
	{
		if (bJustGotIn)
		{
			OnToast.Broadcast(LOCTEXT("NotFast", "Not fast enough"), FText::Format(LOCTEXT("NotFastB", "This one tops out at {0} km/h. Alex wants {1}."),
				FText::AsNumber(FMath::RoundToInt(LastTopSpeed)), FText::AsNumber(FMath::RoundToInt(FastCarKmh))));
		}
		return;
	}
	AdvanceStep();
}

#if !UE_BUILD_SHIPPING
void UHeistStorySubsystem::DevJumpToChapter(int32 Number)
{
	// Finish every mission before the chapter with the choices most players make.
	while (State.Chapter < Number)
	{
		const FHeistMissionDef* Next = Missions.IsValidIndex(State.MissionIndex) ? &Missions[State.MissionIndex] : nullptr;
		if (!Next || !Next->bPlayable) { break; }
		State.PlayMode = EHeistPlayMode::Storyline;
		State.bMissionActive = true;
		State.MissionStep = 0;
		CompleteActiveMission();
	}
	for (const TCHAR* Id : { TEXT("June"), TEXT("Kenji"), TEXT("Dominic") }) { if (GetCrewStatus(Id) == EHeistCrewStatus::Unmet) { SetCrewStatus(Id, EHeistCrewStatus::Recruited, false); } }
	State.Flags.AddUnique(TEXT("Rosa_Intro"));
	State.Flags.AddUnique(TEXT("Item_TruckKeys"));
	OnObjectiveChanged.Broadcast();
}
#endif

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
	else if (DecisionId == TEXT("Mara_Deal"))
	{
		if (Value == TEXT("Paid")) { Cash(-250); }
		SetCrewStatus(TEXT("Mara"), Value == TEXT("Threat") ? EHeistCrewStatus::Lost : EHeistCrewStatus::Recruited);
	}
	else if (DecisionId == TEXT("Guard_Deal"))
	{
		if (Value == TEXT("Bribed")) { Cash(-150); }
	}
	else if (DecisionId == TEXT("Alex_Harlan"))
	{
		SetCrewStatus(TEXT("Alex"), Value == TEXT("Refused") ? EHeistCrewStatus::Lost : EHeistCrewStatus::Recruited);
	}
	else if (DecisionId == TEXT("Kenji_Ledger"))
	{
		// The ledger is why Kenji is here. Say no and he does the cameras, nothing more.
		if (Value == TEXT("Copy") && GetCrewStatus(TEXT("Kenji")) == EHeistCrewStatus::Met) { SetCrewStatus(TEXT("Kenji"), EHeistCrewStatus::Recruited); }
		else if (Value == TEXT("Leave") && GetCrewStatus(TEXT("Kenji")) == EHeistCrewStatus::Recruited) { SetCrewStatus(TEXT("Kenji"), EHeistCrewStatus::Met, false); }
	}
	else if (DecisionId == TEXT("Buyer"))
	{
		if (Value == TEXT("Benny")) { SetCrewStatus(TEXT("Benny"), EHeistCrewStatus::Recruited); }
	}
	else if (DecisionId == TEXT("Vault_Take"))
	{
		// Who sells the crown (Chapter 5 follows it): Benny's buyer, your own, or nobody.
		const FName Sale = Value != TEXT("Crown") ? FName(TEXT("None")) : (GetDecision(TEXT("Buyer")) == TEXT("Benny") ? FName(TEXT("Benny")) : FName(TEXT("Self")));
		State.Decisions.Add(TEXT("Sale"), Sale);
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
