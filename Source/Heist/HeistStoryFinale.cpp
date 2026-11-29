// Chapters 4 and 5: the Meridian job on gala night, and the morning after. The missions, what the
// crew says during them, and the two endings (Docs/STORY.md).
//
// The vault choice decides the road: take the crown (money, a new name, Varga untouched) or take
// the ledger (Varga falls, Eli stays). Who is still with you, the split, the buyer and what you do
// about Rosa change how each ending reads.
#include "HeistStorySubsystem.h"

#include "HeistCampaignSubsystem.h"
#include "Engine/GameInstance.h"

#define LOCTEXT_NAMESPACE "HeistStoryFinale"

namespace HeistFinale
{
	FHeistObjectiveStep MakeStep(EHeistObjectiveType Type, const TCHAR* Target, const FText& Objective, const FText& Help)
	{
		FHeistObjectiveStep S;
		S.Type = Type;
		S.TargetId = FName(Target);
		S.Objective = Objective;
		S.Help = Help;
		return S;
	}

	FHeistObjectiveStep TimedStep(FHeistObjectiveStep S, float Seconds, int32 Retry = -1)
	{
		S.TimeLimit = Seconds;
		S.RetryStep = Retry;
		return S;
	}

	FHeistObjectiveStep IfLost(FHeistObjectiveStep S)
	{
		S.bSkipIfLost = true;
		return S;
	}

	/** Only on one branch of the story: Decisions[Decision] == Value. */
	FHeistObjectiveStep Branch(FHeistObjectiveStep S, const TCHAR* Decision, const TCHAR* Value)
	{
		S.OnlyIfDecision = FName(Decision);
		S.OnlyIfValue = FName(Value);
		return S;
	}

	FHeistDialogueLine Say(const FText& Speaker, const FText& Text) { return { Speaker, Text }; }

	FHeistDialogueChoice Reply(const FText& Label, TArray<FHeistDialogueLine> Response, bool bEnds = false, const TCHAR* Flag = nullptr)
	{
		FHeistDialogueChoice C;
		C.Label = Label;
		C.Response = MoveTemp(Response);
		C.bEndsConversation = bEnds;
		if (Flag) { C.Flag = FName(Flag); }
		return C;
	}

	FHeistDialogueChoice Choose(const FText& Label, const TCHAR* Decision, const TCHAR* Value, TArray<FHeistDialogueLine> Response)
	{
		FHeistDialogueChoice C = Reply(Label, MoveTemp(Response), true);
		C.DecisionId = FName(Decision);
		C.DecisionValue = FName(Value);
		return C;
	}
}

using namespace HeistFinale;

void UHeistStorySubsystem::BuildFinaleMissions()
{
	auto Add = [this](const TCHAR* Id, int32 ChapterNumber, const TCHAR* Giver, const FText& GiverPlace, const FText& Title, const FText& Synopsis, int32 Reward, TArray<FHeistObjectiveStep> Steps)
	{
		FHeistMissionDef M;
		M.Id = FName(Id);
		M.Chapter = ChapterNumber;
		M.GiverId = FName(Giver);
		M.GiverPlace = GiverPlace;
		M.Title = Title;
		M.Synopsis = Synopsis;
		M.CashReward = Reward;
		M.Steps = MoveTemp(Steps);
		M.bPlayable = M.Steps.Num() > 0;
		Missions.Add(M);
	};
	const FText Cafe = LOCTEXT("PlCafe", "Café Marisol, Avenida Flores");
	const FText Shop = LOCTEXT("PlShop", "Quintero Pawn & Loan");
	using T = EHeistObjectiveType;

	// ---- Chapter 4: The Meridian Job. Tropical Storm Ines closes the city; the gala goes on.
	Add(TEXT("C4_Landfall"), 4, TEXT("June"), Cafe, LOCTEXT("C4a", "Landfall"),
		LOCTEXT("C4aS", "Ines turns toward Port Alamar. One day to get everyone ready."), 0,
		{
			MakeStep(T::TalkTo, TEXT("June"), LOCTEXT("C4a0", "Meet June at Café Marisol."), FText::GetEmpty()),
			IfLost(MakeStep(T::TalkTo, TEXT("Kenji"), LOCTEXT("C4a1", "Pick up Kenji's camera loop."),
				LOCTEXT("C4a1h", "June: \"He's been building it for a week. Go get it before he takes it apart again.\""))),
			IfLost(MakeStep(T::TalkTo, TEXT("Dominic"), LOCTEXT("C4a2", "Get Dominic's tools from Taller Ruiz."),
				LOCTEXT("C4a2h", "June: \"Dominic doesn't let anyone carry his bag. He'll let you. Just this once.\""))),
			MakeStep(T::ReachArea, TEXT("Marina"), LOCTEXT("C4a3", "Look over the marina one last time."),
				LOCTEXT("C4a3h", "June: \"That's where it ends tomorrow night. Know every cleat on that dock.\"")),
			IfLost(MakeStep(T::TalkTo, TEXT("Alex"), LOCTEXT("C4a4", "Talk to Alex about the boat."),
				LOCTEXT("C4a4h", "Alex, by text: \"Dock four. I'm the one swearing at an engine.\""))),
		});
	Add(TEXT("C4_MeridianJob"), 4, TEXT("June"), Cafe, LOCTEXT("C4b", "The Meridian Job"),
		LOCTEXT("C4bS", "Gala night. The storm takes the power at 9:40. Down the service stairs, crack the vault, out through the old tunnel."), 0,
		{
			/* 0 */ MakeStep(T::TalkTo, TEXT("June"), LOCTEXT("C4b0", "Meet June at Café Marisol."), FText::GetEmpty()),
			/* 1 */ MakeStep(T::GetVehicle, TEXT("Any"), LOCTEXT("C4b1", "Get a car."),
				LOCTEXT("C4b1h", "June: \"Nothing flashy, nothing with a name on the side. It just has to start.\"")),
			/* 2 */ Branch(MakeStep(T::ReachArea, TEXT("PavilionGate"), LOCTEXT("C4b2", "Drive to the Pavilion's service gate."),
				LOCTEXT("C4b2h", "June: \"North side. The caterers' gate. Park where the trucks park.\"")), TEXT("Approach"), TEXT("Gate")),
			/* 3 */ Branch(MakeStep(T::ReachArea, TEXT("PavilionForecourt"), LOCTEXT("C4b3", "Walk into the gala."),
				LOCTEXT("C4b3h", "Mara: \"Front door, like you belong there. You're on the list. Smile at the photographers.\"")), TEXT("Approach"), TEXT("Gala")),
			/* 4 */ Branch(MakeStep(T::Interact, TEXT("ServiceKeypad"), LOCTEXT("C4b4", "Key in the caterers' code."),
				LOCTEXT("C4b4h", "June: \"Six digits. You saw them typed on open-house day. Don't hesitate, the camera's on the keypad.\"")), TEXT("Approach"), TEXT("Gate")),
			/* 5 */ Branch(MakeStep(T::TalkTo, TEXT("Mara"), LOCTEXT("C4b5", "Find Mara in the crowd."),
				LOCTEXT("C4b5h", "June: \"She's the one in red, working the room. She'll get you out the side door.\"")), TEXT("Approach"), TEXT("Gala")),
			/* 6 */ MakeStep(T::Interact, TEXT("CameraBox"), LOCTEXT("C4b6", "Loop the cameras."),
				LOCTEXT("C4b6h", "June: \"Gray cabinet, north end. Once it's looped, everything they see is ten minutes ago.\"")),
			/* 7 */ MakeStep(T::Interact, TEXT("Breaker"), LOCTEXT("C4b7", "Kill the power at the breaker when the storm hits."),
				LOCTEXT("C4b7h", "June: \"Ines does the rest of the block. You do the Pavilion. Gray box by the gate, big red handle.\"")),
			/* 8 */ TimedStep(MakeStep(T::Interact, TEXT("VaultDoor"), LOCTEXT("C4b8", "Get down to the vault and crack it before the door remembers it's locked."),
				LOCTEXT("C4b8h", "Dominic: \"Ninety seconds after a cut it reboots with the bolts loose. Service stairs, the door by the front steps. Go.\"")), 90.f, 7),
			/* 9 */ MakeStep(T::Interact, TEXT("Loot"), LOCTEXT("C4b9", "Take what you came for: the crown or the ledger."),
				LOCTEXT("C4b9h", "June: \"One of them, Eli. The crown's on the plinth. The ledger's in the archive at the back.\"")),
			/* 10 */ TimedStep(MakeStep(T::Interact, TEXT("TunnelExit"), LOCTEXT("C4b10", "Get out through the old service tunnel."),
				LOCTEXT("C4b10h", "Dominic: \"Door behind the archive, then south. It comes up in the storm drain on the promenade. Don't stop.\"")), 120.f),
			/* 11 */ TimedStep(MakeStep(T::GetVehicle, TEXT("Any"), LOCTEXT("C4b11", "Get a car. Sentinel's coming."),
				LOCTEXT("C4b11h", "June: \"Harlan just found out. Don't run. Drive.\"")), 60.f),
			/* 12 */ TimedStep(MakeStep(T::ReachArea, TEXT("I9Deck"), LOCTEXT("C4b12", "Get on the I-9 at Calusa Boulevard."),
				LOCTEXT("C4b12h", "June: \"Like the rehearsal. South on Calusa, up the ramp.\"")), 120.f, 11),
			/* 13 */ TimedStep(MakeStep(T::ReachArea, TEXT("Exit2"), LOCTEXT("C4b13", "Lose them at Exit 2."),
				LOCTEXT("C4b13h", "June: \"Off at 11th Street. They'll stay on the interstate. They always do.\"")), 60.f, 11),
			/* 14 */ TimedStep(MakeStep(T::ReachArea, TEXT("Marina"), LOCTEXT("C4b14m", "Get to the marina."),
				LOCTEXT("C4b14mh", "June: \"Back west to the water. The causeway's closed, so the bay is the only road out.\"")), 150.f, 11),
			/* 15 */ IfLost(MakeStep(T::TalkTo, TEXT("Alex"), LOCTEXT("C4b14", "Get on Alex's boat."), FText::GetEmpty())),
		});

	// ---- Chapter 5: Open Water. The morning after, and what Eli does with what he carried out.
	Add(TEXT("C5_Undertow"), 5, TEXT("Rosa"), Shop, LOCTEXT("C5a", "Undertow"),
		LOCTEXT("C5aS", "The storm's gone. The news is all Pavilion. Rosa wants to see you."), 0,
		{
			MakeStep(T::TalkTo, TEXT("Rosa"), LOCTEXT("C5a0", "Go and see Rosa at the shop."), FText::GetEmpty()),
			MakeStep(T::TalkTo, TEXT("Bell"), LOCTEXT("C5a1", "Meet Detective Bell in Parque Delphine."),
				LOCTEXT("C5a1h", "Rosa: \"He said the park, by the old bandstand. He said come alone. He said it nicely, which is worse.\"")),
			MakeStep(T::TalkTo, TEXT("June"), LOCTEXT("C5a2", "Tell June about Bell."),
				LOCTEXT("C5a2h", "June, by text: \"Ventanita. Walk the long way.\"")),
		});
	Add(TEXT("C5_OpenWater"), 5, TEXT("June"), Cafe, LOCTEXT("C5b", "Open Water"),
		LOCTEXT("C5bS", "Finish it, one way or the other."), 0,
		{
			/* 0 */ MakeStep(T::TalkTo, TEXT("June"), LOCTEXT("C5b0", "Meet June at Café Marisol."), FText::GetEmpty()),
			// The crown: sell it and go.
			/* 1 */ Branch(MakeStep(T::TalkTo, TEXT("Benny"), LOCTEXT("C5b1", "Hand Benny the crown for his buyer."),
				LOCTEXT("C5b1h", "June: \"Count the money twice. Benny counts it once and gets a different number.\"")), TEXT("Sale"), TEXT("Benny")),
			/* 2 */ Branch(MakeStep(T::TalkTo, TEXT("Buyer"), LOCTEXT("C5b2", "Meet your buyer outside the Hotel Alcazar."),
				LOCTEXT("C5b2h", "June: \"Mr. Calloway. Linen suit, doesn't sweat. He'll find you.\"")), TEXT("Sale"), TEXT("Self")),
			/* 3 */ Branch(MakeStep(T::GetVehicle, TEXT("Any"), LOCTEXT("C5b3", "Get a car."),
				LOCTEXT("C5b3h", "June: \"Last drive in Port Alamar. Make it a nice one.\"")), TEXT("Vault_Take"), TEXT("Crown")),
			/* 4 */ Branch(MakeStep(T::ReachArea, TEXT("Marina"), LOCTEXT("C5b4", "Get to the marina."),
				LOCTEXT("C5b4h", "June: \"Bell's watching the airport and the causeway. Nobody watches the water.\"")), TEXT("Vault_Take"), TEXT("Crown")),
			/* 5 */ Branch(IfLost(MakeStep(T::TalkTo, TEXT("Alex"), LOCTEXT("C5b5", "Get on Alex's boat."), FText::GetEmpty())), TEXT("Vault_Take"), TEXT("Crown")),
			// The ledger: watch Varga fall.
			/* 6 */ Branch(MakeStep(T::ReachArea, TEXT("VargaPlaza"), LOCTEXT("C5b6", "Go to the Meridian Tower."),
				LOCTEXT("C5b6h", "June: \"Ten o'clock. Bell said he wanted you to see it. So do I.\"")), TEXT("Vault_Take"), TEXT("Ledger")),
			/* 7 */ Branch(MakeStep(T::TalkTo, TEXT("Varga"), LOCTEXT("C5b7", "Face Celeste Varga."),
				LOCTEXT("C5b7h", "They're bringing her out the front. Of course they are.")), TEXT("Vault_Take"), TEXT("Ledger")),
			/* 8 */ Branch(MakeStep(T::TalkTo, TEXT("Bell"), LOCTEXT("C5b8", "Talk to Detective Bell."), FText::GetEmpty()), TEXT("Vault_Take"), TEXT("Ledger")),
		});
}

bool UHeistStorySubsystem::IsStoryFinished() const
{
	return Missions.Num() > 0 && State.CompletedMissions.Contains(Missions.Last().Id);
}

FHeistEnding UHeistStorySubsystem::GetEnding() const
{
	FHeistEnding E;
	const bool bCrown = GetDecision(TEXT("Vault_Take")) != TEXT("Ledger");
	const bool bAlex = GetCrewStatus(TEXT("Alex")) == EHeistCrewStatus::Recruited;
	const bool bJune = GetCrewStatus(TEXT("June")) == EHeistCrewStatus::Recruited;
	const bool bKenjiLeak = GetDecision(TEXT("Kenji_Ledger")) == TEXT("Copy") && GetCrewStatus(TEXT("Kenji")) != EHeistCrewStatus::Lost;
	const bool bForgave = GetDecision(TEXT("Rosa_Truth")) == TEXT("Forgive");
	const bool bDominic = GetCrewStatus(TEXT("Dominic")) == EHeistCrewStatus::Recruited;
	if (bCrown)
	{
		E.Id = TEXT("OpenWater");
		E.Title = LOCTEXT("EndA", "Open Water");
		E.Subtitle = LOCTEXT("EndAS", "You took the crown, and you got away with it.");
		E.Paragraphs.Add(bAlex
			? LOCTEXT("EndA1a", "Alex ran you through the Saltgrass channels with the lights off and the last of the storm at your back. By sunrise you were forty miles out, and Port Alamar was a smudge on the horizon.")
			: LOCTEXT("EndA1b", "A charter captain who didn't ask questions ran you through the Saltgrass channels with the lights off. By sunrise, Port Alamar was a smudge on the horizon."));
		E.Paragraphs.Add(GetDecision(TEXT("Sale")) == TEXT("Benny")
			? LOCTEXT("EndA2a", "Benny's buyer paid eighty cents on the dollar. Benny took his twenty percent off the top and smiled the whole time. You let him.")
			: LOCTEXT("EndA2b", "Mr. Calloway paid in full, in three currencies, and never once said the word \"crown\"."));
		E.Paragraphs.Add(bJune
			? LOCTEXT("EndA3a", "June wired her share to a bank in Montevideo and sent you one postcard: a beach, no message. It was enough.")
			: LOCTEXT("EndA3b", "June stayed behind in Port Alamar, still trying to clear her name the slow way."));
		E.Paragraphs.Add(bKenjiLeak
			? LOCTEXT("EndA4a", "Kenji copied the ledger anyway. Six months later it was on every news site in Florida and Varga was out of her own foundation. Nobody ever proved where the files came from.")
			: LOCTEXT("EndA4b", "Varga gave a speech on the Pavilion steps about resilience. Insurance covered the crown. Phase Two broke ground in the spring, like nothing happened."));
		E.Paragraphs.Add(bForgave
			? LOCTEXT("EndA5a", "Rosa got a parcel with no return address: thirty-eight thousand dollars and a note. \"For the shop. Eat something.\"")
			: LOCTEXT("EndA5b", "Rosa still keeps the shop open till nine every night. You never called."));
		E.Paragraphs.Add(LOCTEXT("EndA6", "You escaped with all the money, and you're living the good life somewhere warm, under a name that isn't yours. Nobody there has ever heard of Meridian Shores. Most nights, you sleep just fine."));
	}
	else
	{
		E.Id = TEXT("Daylight");
		E.Title = LOCTEXT("EndB", "Daylight");
		E.Subtitle = LOCTEXT("EndBS", "You took the ledger, and you brought her down.");
		E.Paragraphs.Add(LOCTEXT("EndB1", "Detective Bell carried your ledger into the state attorney's office himself. Forty-one counts. Celeste Varga was walked out of her own tower in front of the cameras she paid for."));
		E.Paragraphs.Add(LOCTEXT("EndB2", "The court froze the Meridian Foundation. Six hundred deposits came back with interest, yours among them. Thirty-eight thousand dollars, the hard way."));
		E.Paragraphs.Add(GetDecision(TEXT("Alex_Harlan")) == TEXT("Revenge") && bAlex
			? LOCTEXT("EndB3a", "Wade Harlan was arrested on the marina dock. Alex was there to watch. He said it beat hitting him. Mostly.")
			: LOCTEXT("EndB3b", "Sentinel Gulf lost every contract in the county inside a month. Wade Harlan quietly moved to Houston."));
		E.Paragraphs.Add(bJune
			? LOCTEXT("EndB4a", "June's name was cleared on page nine of the indictment, in one sentence. She had the page framed.")
			: LOCTEXT("EndB4b", "June read about it in the paper and laughed out loud at the ventanita."));
		E.Paragraphs.Add(bForgave
			? LOCTEXT("EndB5a", "Rosa told the court about the survey she sold. It cost her. You sat in the front row.")
			: LOCTEXT("EndB5b", "Rosa closed the shop for a week after the arrest. When she opened again, you didn't stop by."));
		E.Paragraphs.Add(bDominic
			? LOCTEXT("EndB6a", "Dominic went back to fixing locks for people who'd lost their keys. Nobody owns him now.")
			: LOCTEXT("EndB6b", "The Pavilion got a new vault door. This one doesn't forget anything."));
		E.Paragraphs.Add(LOCTEXT("EndB7", "You never left Port Alamar after all. Some mornings you're not sure that counts as winning. Most mornings, it does."));
	}
	return E;
}

bool UHeistStorySubsystem::FinaleConversation(FName NpcId, FHeistConversation& C) const
{
	const FText Eli = NSLOCTEXT("HeistStory", "SpkEli", "Eli");
	const FText June = NSLOCTEXT("HeistStory", "SpkJune", "June");
	const FText Kenji = NSLOCTEXT("HeistStory", "SpkKenji", "Kenji");
	const FText Dom = NSLOCTEXT("HeistStory", "SpkDominic", "Dominic");
	const FText Alex = NSLOCTEXT("HeistStory", "SpkAlex", "Alex");
	const FText Mara = NSLOCTEXT("HeistStory", "SpkMara", "Mara");
	const FText Rosa = NSLOCTEXT("HeistStory", "SpkRosa", "Rosa");
	const FText Benny = NSLOCTEXT("HeistStory", "SpkBenny", "Benny");
	const FText Bell = LOCTEXT("SpkBell", "Bell");
	const FText Varga = LOCTEXT("SpkVarga", "Varga");
	const FText Buyer = LOCTEXT("SpkBuyer", "Calloway");
	const FName NextId = GetAvailableGiver() == NpcId ? NextMissionId() : NAME_None;
	const FName Active = ActiveMissionId();
	const bool bTalk = IsTalkStep(NpcId);
	const bool bCrown = GetDecision(TEXT("Vault_Take")) == TEXT("Crown");
	const bool bLedger = GetDecision(TEXT("Vault_Take")) == TEXT("Ledger");
	auto In = [this](const TCHAR* Id) { return GetCrewStatus(FName(Id)) == EHeistCrewStatus::Recruited; };

	// ---------------------------------------------------------------- Chapter 4: Landfall
	if (NpcId == TEXT("June") && NextId == TEXT("C4_Landfall"))
	{
		C.Lines = {
			Say(June, LOCTEXT("J4a1", "Ines turned overnight. Landfall tomorrow evening. They're closing the causeway at six.")),
			Say(June, LOCTEXT("J4a2", "And Varga isn't cancelling. Four hundred guests, a string quartet, and a hurricane party on the bay. She thinks it makes her look brave.")),
			Say(June, LOCTEXT("J4a3", "So it's tomorrow. Last question before I stop asking questions: how do you want to go in?")),
		};
		if (In(TEXT("Mara")))
		{
			C.Choices.Add(Choose(LOCTEXT("J4aD1", "Through the front. Mara's invitations, black tie."), TEXT("Approach"), TEXT("Gala"), {
				Say(June, LOCTEXT("J4aD1a", "Brave. Mara will walk you in and let you out the side. Rent a jacket that fits.")) }));
		}
		C.Choices.Add(Choose(LOCTEXT("J4aD2", "The caterers' gate. Quiet, round the back."), TEXT("Approach"), TEXT("Gate"), {
			Say(June, LOCTEXT("J4aD2a", "Sensible. The code from open house, the keypad, and nobody looks at the help.")) }));
		return true;
	}
	if (NpcId == TEXT("Kenji") && bTalk && Active == TEXT("C4_Landfall"))
	{
		C.Lines = {
			Say(Kenji, LOCTEXT("K4a1", "Camera loop. Clip it on the cabinet, wait for green. Their screens show the last ten minutes, over and over, like a bad dream.")),
			Say(Kenji, GetDecision(TEXT("Kenji_Ledger")) == TEXT("Copy")
				? LOCTEXT("K4a2a", "And this drive's for me. While you're in the vault, I'm in their archive. Thirty seconds. Don't rush me.")
				: LOCTEXT("K4a2b", "Bring it back in one piece. It's the nicest thing I've ever made.")),
		};
		C.CompletionFlag = TEXT("Item_CameraLoop");
		return true;
	}
	if (NpcId == TEXT("Dominic") && bTalk && Active == TEXT("C4_Landfall"))
	{
		C.Lines = {
			Say(Dom, LOCTEXT("D4a1", "My grandfather's picks. My father's stethoscope. My drill. Don't drop the drill.")),
			Say(Dom, LOCTEXT("D4a2", "When the power goes, the door reboots with the bolts open. Ninety seconds. I counted them myself, the day I installed it.")),
			Say(Eli, LOCTEXT("D4a3", "Why tell anyone about a flaw in your own door?")),
			Say(Dom, LOCTEXT("D4a4", "Because I told Varga. In writing. She said it would cost too much to fix.")),
		};
		C.CompletionFlag = TEXT("Item_DominicTools");
		return true;
	}
	if (NpcId == TEXT("Alex") && bTalk && Active == TEXT("C4_Landfall"))
	{
		C.Lines = {
			Say(Alex, LOCTEXT("A4a1", "Full tank, new plugs, the running lights taped over. She'll do thirty knots in the channels if nobody shoots at her.")),
			Say(Alex, GetDecision(TEXT("Alex_Harlan")) == TEXT("Revenge")
				? LOCTEXT("A4a2a", "Harlan runs the Pavilion detail himself on gala night. Remember what you promised me.")
				: LOCTEXT("A4a2b", "I'll be on dock four with the engine running. You'll hear me before you see me.")),
		};
		return true;
	}

	// ---------------------------------------------------------------- Chapter 4: the job
	if (NpcId == TEXT("June") && NextId == TEXT("C4_MeridianJob"))
	{
		const bool bGala = GetDecision(TEXT("Approach")) == TEXT("Gala");
		C.Lines = {
			Say(June, LOCTEXT("J4b1", "Listen to that wind. Every cop in the county is on the causeway, and Varga's still pouring champagne.")),
			Say(June, bGala
				? LOCTEXT("J4b2a", "You go in the front with Mara. I'll be on the radio.")
				: LOCTEXT("J4b2b", "You go in through the caterers' gate. I'll be on the radio.")),
			Say(June, LOCTEXT("J4b3", "Cameras first. Then the breaker when the storm hits. Then you've got ninety seconds to get down those stairs.")),
			Say(June, LOCTEXT("J4b4", "Then the run, just like we rehearsed. Calusa, the I-9, Exit 2, the marina.")),
		};
		C.Choices = {
			Reply(LOCTEXT("J4bC1", "What if something goes wrong?"), {
				Say(June, LOCTEXT("J4bC1a", "Then you improvise. You're good at that. It's the planning you're bad at.")) }, false, TEXT("June_AskedWrong")),
			Reply(LOCTEXT("J4bC2", "Let's go."), {
				Say(June, LOCTEXT("J4bC2a", "Get a car. Good luck, Eli.")) }, true),
		};
		return true;
	}
	if (NpcId == TEXT("Mara") && bTalk && Active == TEXT("C4_MeridianJob"))
	{
		C.Lines = {
			Say(Mara, LOCTEXT("M4b1", "Darling! You came. Smile, there's a photographer behind you.")),
			Say(Mara, LOCTEXT("M4b2", "Varga's on the stage thanking herself. Harlan's by the bar, watching the door, not the windows.")),
			Say(Mara, LOCTEXT("M4b3", "Side door's propped. Camera cabinet's to your left, the breaker's past it. Go. I'll keep dancing.")),
		};
		return true;
	}
	if (NpcId == TEXT("Vault") && bTalk)
	{
		const FText Voice = In(TEXT("Dominic")) ? Dom : June;
		C.Lines = {
			Say(Voice, In(TEXT("Dominic")) ? LOCTEXT("V1a", "Bolts are open. Told you. Seventy seconds before it remembers.")
			                               : LOCTEXT("V1b", "Bolts are open. Dominic was right. Seventy seconds before it remembers.")),
			Say(Eli, LOCTEXT("V2", "The Delphine Crown, on a glass plinth. And behind it, the archive room. Varga's ledger, in a steel case.")),
			Say(Eli, LOCTEXT("V3", "Six hundred deposits. Mine's in there somewhere, written down in her handwriting.")),
		};
		if (GetDecision(TEXT("Kenji_Ledger")) == TEXT("Copy") && GetCrewStatus(TEXT("Kenji")) != EHeistCrewStatus::Lost)
		{
			C.Lines.Add(Say(Kenji, LOCTEXT("V4", "I'm in the archive server. Copying. Whatever you carry, I want those files.")));
		}
		C.Lines.Add(Say(June, LOCTEXT("V5", "Eli. One of them. You can't run with both. Choose.")));
		C.Choices = {
			Choose(LOCTEXT("VD1", "Take the crown. We're getting out of here rich."), TEXT("Vault_Take"), TEXT("Crown"), {
				Say(June, LOCTEXT("VD1a", "Then we're rich. Move!")) }),
			Choose(LOCTEXT("VD2", "Take the ledger. Varga goes down."), TEXT("Vault_Take"), TEXT("Ledger"), {
				Say(June, LOCTEXT("VD2a", "...Then we're honest. God help us. Move!")) }),
		};
		return true;
	}
	if (NpcId == TEXT("Alex") && bTalk && Active == TEXT("C4_MeridianJob"))
	{
		C.Lines = {
			Say(Alex, LOCTEXT("A4b1", "Get in, get down, hold on to something!")),
			Say(Alex, bCrown ? LOCTEXT("A4b2a", "Is that... you actually took it. Okay. Okay! Into the Saltgrass. Lights off.")
			                 : LOCTEXT("A4b2b", "A briefcase? We did all that for a briefcase? ...Fine. Into the Saltgrass. Lights off.")),
		};
		return true;
	}

	// ---------------------------------------------------------------- Chapter 5: Undertow
	if (NpcId == TEXT("Rosa") && NextId == TEXT("C5_Undertow"))
	{
		C.Lines = {
			Say(Rosa, LOCTEXT("R5a1", "Turn that off. I've seen the Pavilion on every channel since six this morning.")),
			Say(Rosa, LOCTEXT("R5a2", "A detective came in. Marcus Bell. He bought nothing, he asked about you, and he knew your father's name.")),
			Say(Rosa, LOCTEXT("R5a3", "Eli. Sit down. There's something I should have told you a long time ago.")),
			Say(Rosa, LOCTEXT("R5a4", "After Delphine, Tomás's flood survey was in my safe. The one that showed which blocks would flood again. Varga's people came asking.")),
			Say(Rosa, LOCTEXT("R5a5", "I sold it to them. Eight thousand dollars. It kept this shop open. They used it to pick which blocks to buy and which to let drown.")),
		};
		C.Choices = {
			Choose(LOCTEXT("R5aD1", "You kept the lights on. Dad would've understood."), TEXT("Rosa_Truth"), TEXT("Forgive"), {
				Say(Rosa, LOCTEXT("R5aD1a", "...No, mijo. He wouldn't have. But thank you for lying to me.")),
				Say(Rosa, LOCTEXT("R5aD1b", "Go see the detective. Parque Delphine, by the bandstand.")) }),
			Choose(LOCTEXT("R5aD2", "You sold him out. You sold all of us out."), TEXT("Rosa_Truth"), TEXT("Cut"), {
				Say(Rosa, LOCTEXT("R5aD2a", "I know. I know what I did.")),
				Say(Rosa, LOCTEXT("R5aD2b", "The detective's waiting in Parque Delphine. Go. Don't come back if you don't want to.")) }),
		};
		return true;
	}
	if (NpcId == TEXT("Bell") && bTalk && Active == TEXT("C5_Undertow"))
	{
		C.Lines = {
			Say(Bell, LOCTEXT("B5a1", "Eli Navarro. Unit 14C. Sit down, I'm not here to arrest you. Not today.")),
			Say(Bell, LOCTEXT("B5a2", "Eleven years I've been trying to get Celeste Varga into a courtroom. Every time, the paper trail washes away like it's sand.")),
		};
		if (bLedger)
		{
			C.Lines.Add(Say(Bell, LOCTEXT("B5a3", "Then somebody walks out of her vault with a briefcase and leaves a crown worth twelve million dollars sitting on its plinth. Interesting choice.")));
			C.Lines.Add(Say(Bell, LOCTEXT("B5a4", "Give me what was in that briefcase and I'll walk it into the state attorney's office myself. You'll get a subpoena, not handcuffs.")));
			C.Choices = {
				Reply(LOCTEXT("B5aC1", "You'll have it tomorrow. At her tower."), {
					Say(Bell, LOCTEXT("B5aC1a", "Ten o'clock. I want her to see you there.")) }, true, TEXT("Bell_Deal")),
			};
		}
		else
		{
			C.Lines.Add(Say(Bell, LOCTEXT("B5a5", "And now her crown's gone, and she's going to cry on television, and the insurance will pay, and nothing changes.")));
			C.Lines.Add(Say(Bell, LOCTEXT("B5a6", "I can't prove it was you. Yet. Every port in Florida has its picture. Wherever you're going, go soon.")));
			C.Choices = {
				Reply(LOCTEXT("B5aC2", "I don't know what you're talking about."), {
					Say(Bell, LOCTEXT("B5aC2a", "Course you don't. Enjoy the weather, Mr. Navarro.")) }, true),
			};
		}
		return true;
	}
	if (NpcId == TEXT("June") && bTalk && Active == TEXT("C5_Undertow"))
	{
		C.Lines = {
			Say(Eli, LOCTEXT("J5a1", "Bell knows. He can't prove it.")),
			Say(June, bLedger ? LOCTEXT("J5a2a", "And he wants the ledger. Good. That's what it's for.")
			                  : LOCTEXT("J5a2b", "Then we don't give him time to. The crown goes tonight, and so do we.")),
			Say(June, LOCTEXT("J5a3", "Go home. Sleep, if you can. Tomorrow we finish this.")),
		};
		return true;
	}

	// ---------------------------------------------------------------- Chapter 5: Open Water
	if (NpcId == TEXT("June") && NextId == TEXT("C5_OpenWater"))
	{
		if (bLedger)
		{
			C.Lines = {
				Say(June, LOCTEXT("J5b1", "They're bringing her out at ten. Bell's people and the state police, and every camera in Calusa County.")),
				Say(June, LOCTEXT("J5b2", "I spent two years telling people what she did. Nobody listened. Today they have to.")),
				Say(June, LOCTEXT("J5b3", "Come on. I want to watch her walk.")),
			};
		}
		else
		{
			C.Lines = {
				Say(June, LOCTEXT("J5b4", "The buyer's ready. After that it's the marina, and after the marina it's a different life.")),
				Say(June, LOCTEXT("J5b5", "Last chance to say goodbye to anyone. I'd make it quick.")),
			};
		}
		return true;
	}
	if (NpcId == TEXT("Benny") && bTalk && Active == TEXT("C5_OpenWater"))
	{
		C.Lines = {
			Say(Benny, LOCTEXT("Bn5a", "Look at that. Look at that! Twelve million dollars of somebody else's bad luck.")),
			Say(Benny, LOCTEXT("Bn5b", "My guy pays eighty cents on the dollar, I take my twenty from that. Don't make the face. It's a fair face, but don't make it.")),
			Say(Benny, LOCTEXT("Bn5c", "Money's on the boat already. Pleasure doing business, Eli. Don't come back.")),
		};
		return true;
	}
	if (NpcId == TEXT("Buyer"))
	{
		if (bTalk && Active == TEXT("C5_OpenWater"))
		{
			C.Lines = {
				Say(Buyer, LOCTEXT("By5a", "Mr. Navarro. I won't ask what's in the bag, and you won't ask where it's going.")),
				Say(Buyer, LOCTEXT("By5b", "Three accounts, three currencies, nothing over ten thousand at a time. The numbers are in this envelope. Memorise them and burn it.")),
				Say(Buyer, LOCTEXT("By5c", "A pleasure. Do enjoy your retirement.")),
			};
		}
		else { C.Lines = { Say(Buyer, LOCTEXT("By5d", "I'm waiting for someone. You're not him. Yet.")) }; }
		return true;
	}
	if (NpcId == TEXT("Alex") && bTalk && Active == TEXT("C5_OpenWater"))
	{
		C.Lines = {
			Say(Alex, LOCTEXT("A5b1", "Gulf's flat as a table after the storm. Cuba by morning, then wherever you like.")),
			Say(Alex, LOCTEXT("A5b2", "Take a last look. You won't see it from out there.")),
		};
		return true;
	}
	if (NpcId == TEXT("Varga"))
	{
		if (bTalk && Active == TEXT("C5_OpenWater"))
		{
			C.Lines = {
				Say(Varga, LOCTEXT("Vg5a", "I know you. Fourteen C. Thirty-eight thousand.")),
				Say(Varga, LOCTEXT("Vg5b", "Half this city was underwater and I rebuilt it. Do you think that was free? Somebody always pays.")),
				Say(Eli, LOCTEXT("Vg5c", "Yeah. Today it's you.")),
				Say(Varga, LOCTEXT("Vg5d", "...Get him away from me, Detective.")),
			};
		}
		else { C.Lines = { Say(Varga, LOCTEXT("Vg5e", "Not now. Talk to my office.")) }; }
		return true;
	}
	if (NpcId == TEXT("Bell"))
	{
		if (bTalk && Active == TEXT("C5_OpenWater"))
		{
			C.Lines = {
				Say(Bell, LOCTEXT("B5b1", "Forty-one counts, and that's just what fits on the first page.")),
				Say(Bell, LOCTEXT("B5b2", "The court's freezing the foundation this afternoon. Your deposit's in there. It'll take a year, but it's coming back to you.")),
				Say(Bell, LOCTEXT("B5b3", "As for the vault... the crown's still on its plinth. Hard to call it a robbery when nothing's missing. Go home, Eli.")),
			};
		}
		else if (IsStoryFinished()) { C.Lines = { Say(Bell, LOCTEXT("B5b4", "Staying out of trouble? Good. Keep at it.")) }; }
		else { C.Lines = { Say(Bell, LOCTEXT("B5b5", "Nice day for a walk. Don't let me keep you.")) }; }
		return true;
	}

	// ---------------------------------------------------------------- after the end
	if (IsStoryFinished() && NpcId == TEXT("Rosa"))
	{
		C.Lines = { Say(Rosa, GetDecision(TEXT("Rosa_Truth")) == TEXT("Forgive")
			? LOCTEXT("R5z1", "Still here? Sit. I made too much rice again.")
			: LOCTEXT("R5z2", "We're open till nine. If you're buying, buy.")) };
		return true;
	}
	if (IsStoryFinished() && NpcId == TEXT("June"))
	{
		C.Lines = { Say(June, bLedger ? LOCTEXT("J5z1", "Café con leche's on me. Every day, apparently. I'm a woman of means now.")
		                             : LOCTEXT("J5z2", "You shouldn't be here. Nobody should be anywhere. Drink your coffee.")) };
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
