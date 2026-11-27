#include "HeistCampaignSubsystem.h"
#include "HeistSaveGame.h"
#include "HeistStorySubsystem.h"
#include "Engine/DataTable.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	FHeistEffect FxTrust(FName Member, int32 Delta)
	{
		FHeistEffect E; E.MemberId = Member; E.TrustDelta = Delta; return E;
	}
	FHeistEffect FxRapport(FName A, FName B, int32 Delta)
	{
		FHeistEffect E; E.MemberId = A; E.OtherMemberId = B; E.RapportDelta = Delta; return E;
	}
	FHeistEffect FxWorld(int32 Heat, int32 Plan, int32 Money = 0)
	{
		FHeistEffect E; E.HeatDelta = Heat; E.PlanQualityDelta = Plan; E.MoneyDelta = Money; return E;
	}
	FHeistEffect FxReveal(FName Member)
	{
		FHeistEffect E; E.MemberId = Member; E.bRevealSecret = true; return E;
	}
	FHeistChoice MakeChoice(const TCHAR* Label, int32 Cost, std::initializer_list<FHeistEffect> Effects)
	{
		FHeistChoice C;
		C.Label = FText::FromString(Label);
		C.MoneyCost = Cost;
		C.Effects = TArray<FHeistEffect>(Effects);
		return C;
	}
}

void UHeistCampaignSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	BuildDefaultContent();
	StartNewCampaign();
}

void UHeistCampaignSubsystem::BuildDefaultContent()
{
	RosterData.Reset();
	RosterOrder.Reset();
	Decisions.Reset();
	Locations.Reset();

	auto AddMember = [this](const TCHAR* Id, const TCHAR* Name, EHeistRole Role, EHeistMotive Pub, EHeistMotive Sec,
		int32 Skill, int32 Cost, int32 Trust, int32 Temptation)
	{
		FHeistMemberRow Row;
		Row.DisplayName = FText::FromString(Name);
		Row.Role = Role;
		Row.PublicMotive = Pub;
		Row.SecretMotive = Sec;
		Row.Skill = Skill;
		Row.Cost = Cost;
		Row.StartingTrust = Trust;
		Row.Temptation = Temptation;
		RosterData.Add(FName(Id), Row);
		RosterOrder.Add(FName(Id));
	};

	//        Id         Name              Role                     Says                    Truly wants               Skill Cost Trust Temptation
	AddMember(TEXT("June"),    TEXT("June Lindquist"), EHeistRole::Mastermind,  EHeistMotive::Money,    EHeistMotive::Revenge,    80, 0,    60, 25);
	AddMember(TEXT("Kenji"),   TEXT("Kenji Mori"),     EHeistRole::Hacker,      EHeistMotive::Ideology, EHeistMotive::Money,      85, 1500, 45, 40);
	AddMember(TEXT("Dominic"), TEXT("Dominic Reyes"),  EHeistRole::Safecracker, EHeistMotive::Debt,     EHeistMotive::Redemption, 75, 1200, 55, 35);
	AddMember(TEXT("Mara"),    TEXT("Mara Okafor"),    EHeistRole::Infiltrator, EHeistMotive::Fame,     EHeistMotive::Debt,       70, 1000, 50, 55);
	AddMember(TEXT("Alex"),    TEXT("Alex Kessler"),   EHeistRole::Muscle,      EHeistMotive::Money,    EHeistMotive::Revenge,    60, 800,  40, 60);

	const FName June(TEXT("June")), Kenji(TEXT("Kenji")), Dominic(TEXT("Dominic")), Mara(TEXT("Mara")), Alex(TEXT("Alex"));

	auto AddDecision = [this](const TCHAR* Title, const TCHAR* Prompt, std::initializer_list<FHeistChoice> Choices)
	{
		FHeistDecisionRow D;
		D.Title = FText::FromString(Title);
		D.Prompt = FText::FromString(Prompt);
		D.Choices = TArray<FHeistChoice>(Choices);
		Decisions.Add(D);
	};

	AddDecision(TEXT("The Split"),
		TEXT("The plan only works if everyone shows up, and nobody has agreed how the take gets divided. Alex wants hazard pay, Mara wants her name remembered, and Kenji says shares should follow skill."),
		{
			MakeChoice(TEXT("Split it equally"), 0,
				{ FxTrust(Alex, 5), FxTrust(Mara, 5), FxTrust(Dominic, 4), FxTrust(Kenji, -5) }),
			MakeChoice(TEXT("Pay by risk: Alex and Mara take more"), 0,
				{ FxTrust(Alex, 10), FxTrust(Mara, 8), FxTrust(Kenji, -8), FxTrust(Dominic, -3), FxRapport(Alex, Kenji, -8) }),
			MakeChoice(TEXT("Pay by skill: Kenji and Dominic take more"), 0,
				{ FxTrust(Kenji, 10), FxTrust(Dominic, 6), FxTrust(Alex, -10), FxTrust(Mara, -5), FxWorld(0, 3) }),
		});

	AddDecision(TEXT("The Night Guard"),
		TEXT("One guard walks the east gallery alone every night. Dominic can bribe him. Alex would rather make sure he never talks."),
		{
			MakeChoice(TEXT("Bribe him"), 600,
				{ FxTrust(Dominic, 8), FxTrust(Alex, -4), FxWorld(4, 6) }),
			MakeChoice(TEXT("Let Alex handle it quietly"), 0,
				{ FxTrust(Alex, 10), FxTrust(Dominic, -8), FxRapport(Alex, Dominic, -10), FxWorld(12, 10) }),
			MakeChoice(TEXT("Avoid the east gallery entirely"), 0,
				{ FxTrust(Dominic, 2), FxWorld(-3, -4) }),
		});

	AddDecision(TEXT("Kenji's Detour"),
		TEXT("Once Kenji is inside the museum network, he wants to copy the donor ledger. He says it is for the cause. June says it is a distraction that will get you caught."),
		{
			MakeChoice(TEXT("Let him copy it"), 0,
				{ FxTrust(Kenji, 12), FxTrust(June, -8), FxWorld(8, 4) }),
			MakeChoice(TEXT("Refuse. Stay on target"), 0,
				{ FxTrust(Kenji, -12), FxTrust(June, 6), FxWorld(0, 6) }),
			MakeChoice(TEXT("Allow it, but review the copy yourself"), 300,
				{ FxTrust(Kenji, 3), FxTrust(June, 2), FxWorld(3, 3), FxReveal(Kenji) }),
		});

	AddDecision(TEXT("June's Private Errand"),
		TEXT("June asks for ten minutes alone in the director's office on the night of the job. She will not say why."),
		{
			MakeChoice(TEXT("Grant her the time"), 0,
				{ FxTrust(June, 12), FxRapport(June, Alex, 10), FxWorld(5, -5) }),
			MakeChoice(TEXT("Refuse"), 0,
				{ FxTrust(June, -15), FxWorld(0, 5) }),
			MakeChoice(TEXT("Press her for the truth"), 0,
				{ FxTrust(June, -3), FxReveal(June), FxWorld(0, 2) }),
		});

	AddDecision(TEXT("The Inside Woman"),
		TEXT("Mara can get hired as a docent two weeks early and learn the guard rotations. She will also be seen by a lot of people, which is exactly what she wants."),
		{
			MakeChoice(TEXT("Send Mara in"), 0,
				{ FxTrust(Mara, 10), FxWorld(8, 12) }),
			MakeChoice(TEXT("Forge credentials instead"), 400,
				{ FxTrust(Mara, -8), FxTrust(Kenji, 3), FxWorld(3, 6) }),
			MakeChoice(TEXT("Skip the inside job"), 0,
				{ FxTrust(Mara, -5), FxWorld(-2, 0) }),
		});

	AddDecision(TEXT("The Buyer"),
		TEXT("A fence offers double for the Meridian Crown, delivered to him alone. Dominic needs the money. June wants it kept out of private hands."),
		{
			MakeChoice(TEXT("Take the buyer's deal"), 0,
				{ FxWorld(6, 0, 3000), FxTrust(Dominic, 10), FxTrust(June, -15), FxTrust(Alex, -5) }),
			MakeChoice(TEXT("Decline politely"), 0,
				{ FxTrust(June, 8), FxTrust(Dominic, -10), FxWorld(-4, 0) }),
			MakeChoice(TEXT("Play both sides"), 0,
				{ FxWorld(10, 2, 1000), FxTrust(June, -3), FxTrust(Kenji, -3), FxTrust(Dominic, -3), FxTrust(Mara, -3), FxTrust(Alex, -3) }),
		});

	auto AddLocation = [this](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, int32 Cost, int32 Plan, int32 HeatGain,
		const TCHAR* Reveals, const TCHAR* Discovery)
	{
		FHeistLocation L;
		L.Id = FName(Id);
		L.Name = FText::FromString(Name);
		L.Description = FText::FromString(Desc);
		L.ScoutCost = Cost;
		L.PlanGain = Plan;
		L.HeatGain = HeatGain;
		L.RevealsSecretOf = FName(Reveals);
		L.Discovery = FText::FromString(Discovery);
		Locations.Add(L);
	};

	AddLocation(TEXT("Exterior"), TEXT("Museum Exterior"),
		TEXT("Camera angles, the delivery gate, and the guards' shift changes."), 200, 8, 4, TEXT(""),
		TEXT("You map every camera and learn when the guards change shifts."));
	AddLocation(TEXT("LoadingDock"), TEXT("Loading Dock"),
		TEXT("Contractor logs and a service entrance nobody watches."), 300, 8, 5, TEXT("Alex"),
		TEXT("The contractor logs list a name you know. Alex worked this dock three years ago and never mentioned it."));
	AddLocation(TEXT("DirectorOffice"), TEXT("Director's Office"),
		TEXT("The man who runs the museum keeps his secrets here."), 300, 6, 3, TEXT("June"),
		TEXT("A framed photo of June's father sits beside a lawsuit file the director won. This is personal for her."));
	AddLocation(TEXT("Vault"), TEXT("Vault Level"),
		TEXT("The Meridian Crown sits behind a vault door with new sensors."), 600, 15, 10, TEXT(""),
		TEXT("The vault door is old but the sensors are new. Dominic will need to be fast."));
}

void UHeistCampaignSubsystem::StartNewCampaign()
{
	Stream.GenerateNewSeed();
	// Eli walks out of county with release money; the crew budget is earned through the story.
	Money = 85;
	Heat = 0;
	PlanQuality = 0;
	Day = 1;
	DecisionIndex = 0;
	bHeistResolved = false;
	bHeistInProgress = false;
	ExecutionStep = 0;
	Outcome = FHeistOutcome();
	ScoutedLocations.Reset();
	EventLog.Reset();
	Members.Reset();

	for (const FName& Id : RosterOrder)
	{
		FHeistMemberState S;
		S.Id = Id;
		S.Trust = RosterData.FindChecked(Id).StartingTrust;
		Members.Add(Id, S);
	}
	for (const FName& Id : RosterOrder)
	{
		if (RosterData.FindChecked(Id).Cost == 0) { MarkRecruited(Id); }
	}

	AddLog(TEXT("Day 1. The Meridian Pavilion holds the Meridian Crown. June has a plan and needs a crew."));
	OnStatsChanged.Broadcast();
}

void UHeistCampaignSubsystem::LoadRosterFromTable(UDataTable* InRoster)
{
	if (!InRoster) { return; }
	RosterData.Reset();
	RosterOrder.Reset();
	for (const FName RowName : InRoster->GetRowNames())
	{
		if (const FHeistMemberRow* Row = InRoster->FindRow<FHeistMemberRow>(RowName, TEXT("LoadRosterFromTable")))
		{
			RosterData.Add(RowName, *Row);
			RosterOrder.Add(RowName);
		}
	}
	StartNewCampaign();
}

void UHeistCampaignSubsystem::MarkRecruited(FName MemberId)
{
	FHeistMemberState* S = Members.Find(MemberId);
	if (!S) { return; }
	S->bRecruited = true;
	for (TPair<FName, FHeistMemberState>& Pair : Members)
	{
		if (Pair.Key != MemberId && Pair.Value.bRecruited)
		{
			S->Rapport.Add(Pair.Key, 50);
			Pair.Value.Rapport.Add(MemberId, 50);
		}
	}
}

bool UHeistCampaignSubsystem::RecruitMember(FName MemberId)
{
	FHeistMemberState* S = Members.Find(MemberId);
	const FHeistMemberRow* Row = RosterData.Find(MemberId);
	if (bHeistResolved || !S || !Row || S->bRecruited || Money < Row->Cost) { return false; }

	Money -= Row->Cost;
	MarkRecruited(MemberId);
	AddLog(FString::Printf(TEXT("%s joins the crew."), *Row->DisplayName.ToString()));
	OnMemberRecruited.Broadcast(MemberId);
	OnStatsChanged.Broadcast();
	return true;
}

void UHeistCampaignSubsystem::RecruitFromStory(FName MemberId)
{
	const FHeistMemberState* S = Members.Find(MemberId);
	const FHeistMemberRow* Row = RosterData.Find(MemberId);
	if (!S || !Row || S->bRecruited) { return; }
	MarkRecruited(MemberId);
	AddLog(FString::Printf(TEXT("%s joins the crew."), *Row->DisplayName.ToString()));
	OnMemberRecruited.Broadcast(MemberId);
	OnStatsChanged.Broadcast();
}

bool UHeistCampaignSubsystem::InvestigateMember(FName MemberId)
{
	FHeistMemberState* S = Members.Find(MemberId);
	const FHeistMemberRow* Row = RosterData.Find(MemberId);
	if (bHeistResolved || !S || !Row || !S->bRecruited || Money < InvestigateCost) { return false; }
	if (S->bSecretRevealed && S->bBetrayalKnown) { return false; }

	Money -= InvestigateCost;
	S->bSecretRevealed = true;
	S->bBetrayalKnown = true;
	AddLog(FString::Printf(TEXT("Investigation: %s truly wants %s.%s"),
		*Row->DisplayName.ToString(),
		*FString(HeistMotiveName(Row->SecretMotive)).ToLower(),
		S->bBetrayer ? TEXT(" And they have already turned on you.") : TEXT(" They have not turned on you yet.")));
	OnStatsChanged.Broadcast();
	return true;
}

bool UHeistCampaignSubsystem::ScoutLocation(FName LocationId)
{
	const FHeistLocation* Loc = Locations.FindByPredicate([&](const FHeistLocation& L) { return L.Id == LocationId; });
	if (!Loc || bHeistResolved || ScoutedLocations.Contains(LocationId) || Money < Loc->ScoutCost) { return false; }

	Money -= Loc->ScoutCost;
	ScoutedLocations.Add(LocationId);
	PlanQuality = FMath::Clamp(PlanQuality + Loc->PlanGain, 0, 100);
	Heat = FMath::Clamp(Heat + Loc->HeatGain, 0, 100);
	AddLog(FString::Printf(TEXT("Scouted %s. %s"), *Loc->Name.ToString(), *Loc->Discovery.ToString()));
	if (!Loc->RevealsSecretOf.IsNone()) { RevealSecret(Loc->RevealsSecretOf); }
	OnStatsChanged.Broadcast();
	return true;
}

void UHeistCampaignSubsystem::RevealSecret(FName MemberId)
{
	FHeistMemberState* S = Members.Find(MemberId);
	const FHeistMemberRow* Row = RosterData.Find(MemberId);
	if (!S || !Row || !S->bRecruited || S->bSecretRevealed) { return; }
	S->bSecretRevealed = true;
	AddLog(FString::Printf(TEXT("You learn the truth: %s really wants %s."),
		*Row->DisplayName.ToString(), *FString(HeistMotiveName(Row->SecretMotive)).ToLower()));
}

void UHeistCampaignSubsystem::ModifyTrust(FName MemberId, int32 Delta)
{
	FHeistMemberState* S = Members.Find(MemberId);
	if (!S || !S->bRecruited) { return; }
	S->Trust = FMath::Clamp(S->Trust + Delta, 0, 100);
}

void UHeistCampaignSubsystem::ModifyRapport(FName A, FName B, int32 Delta)
{
	FHeistMemberState* SA = Members.Find(A);
	FHeistMemberState* SB = Members.Find(B);
	if (!SA || !SB || !SA->bRecruited || !SB->bRecruited) { return; }
	int32& RA = SA->Rapport.FindOrAdd(B, 50);
	int32& RB = SB->Rapport.FindOrAdd(A, 50);
	RA = FMath::Clamp(RA + Delta, 0, 100);
	RB = FMath::Clamp(RB + Delta, 0, 100);
}

void UHeistCampaignSubsystem::ApplyEffect(const FHeistEffect& E)
{
	if (!E.MemberId.IsNone())
	{
		if (E.TrustDelta != 0) { ModifyTrust(E.MemberId, E.TrustDelta); }
		if (E.bRevealSecret) { RevealSecret(E.MemberId); }
		if (!E.OtherMemberId.IsNone() && E.RapportDelta != 0) { ModifyRapport(E.MemberId, E.OtherMemberId, E.RapportDelta); }
	}
	Heat = FMath::Clamp(Heat + E.HeatDelta, 0, 100);
	PlanQuality = FMath::Clamp(PlanQuality + E.PlanQualityDelta, 0, 100);
	Money = FMath::Max(0, Money + E.MoneyDelta);
}

bool UHeistCampaignSubsystem::ChooseOption(int32 ChoiceIndex)
{
	const FHeistDecisionRow* D = GetCurrentDecision();
	if (bHeistResolved || !D || !D->Choices.IsValidIndex(ChoiceIndex)) { return false; }

	const FHeistChoice& C = D->Choices[ChoiceIndex];
	if (Money < C.MoneyCost) { return false; }

	Money -= C.MoneyCost;
	AddLog(FString::Printf(TEXT("Day %d, %s: %s."), Day, *D->Title.ToString(), *C.Label.ToString()));
	for (const FHeistEffect& E : C.Effects) { ApplyEffect(E); }

	++DecisionIndex;
	AdvanceDay();
	return true;
}

void UHeistCampaignSubsystem::AdvanceDay()
{
	++Day;

	int32 Betrayers = 0;
	for (const TPair<FName, FHeistMemberState>& Pair : Members)
	{
		if (Pair.Value.bBetrayer) { ++Betrayers; }
	}

	for (TPair<FName, FHeistMemberState>& Pair : Members)
	{
		FHeistMemberState& S = Pair.Value;
		if (!S.bRecruited || S.bBetrayer || Betrayers >= 2) { continue; }

		const FHeistMemberRow* Row = RosterData.Find(Pair.Key);
		if (!Row) { continue; }

		float AvgRapport = 50.f;
		if (S.Rapport.Num() > 0)
		{
			int32 Sum = 0;
			for (const TPair<FName, int32>& R : S.Rapport) { Sum += R.Value; }
			AvgRapport = float(Sum) / float(S.Rapport.Num());
		}

		// Low trust, high temptation, high heat and poor rapport all push someone toward betrayal.
		const float Risk = (100 - S.Trust) * 0.45f + Row->Temptation * 0.30f + Heat * 0.15f + (100.f - AvgRapport) * 0.10f;
		if (Risk > 50.f && Stream.FRand() < (Risk - 50.f) / 100.f)
		{
			S.bBetrayer = true;
			++Betrayers;
			Heat = FMath::Clamp(Heat + 8, 0, 100);
			AddLog(TEXT("A cold feeling settles over the crew. Someone has turned on you, and you do not know who."));
			OnBetrayal.Broadcast(Pair.Key);
		}
	}
	OnStatsChanged.Broadcast();
}

int32 UHeistCampaignSubsystem::GetTeamSize() const
{
	int32 Count = 0;
	for (const TPair<FName, FHeistMemberState>& Pair : Members)
	{
		if (Pair.Value.bRecruited) { ++Count; }
	}
	return Count;
}

bool UHeistCampaignSubsystem::CanLaunchHeist() const
{
	return !bHeistResolved && !bHeistInProgress && DecisionIndex >= Decisions.Num() && GetTeamSize() >= MinTeamSize;
}

bool UHeistCampaignSubsystem::BeginHeist()
{
	if (!CanLaunchHeist()) { return false; }
	bHeistInProgress = true;
	ExecutionStep = 0;
	AddLog(TEXT("The crew enters the museum. The operation is live."));
	OnStatsChanged.Broadcast();
	return true;
}

bool UHeistCampaignSubsystem::ChooseExecutionApproach(int32 ChoiceIndex)
{
	if (!bHeistInProgress || ChoiceIndex < 0 || ChoiceIndex > 1) { return false; }
	const bool bCautious = ChoiceIndex == 0;
	static const TCHAR* StageNames[] = { TEXT("Infiltration"), TEXT("Vault breach"), TEXT("Escape") };
	const FString Stage = StageNames[FMath::Clamp(ExecutionStep, 0, 2)];
	if (bCautious)
	{
		PlanQuality = FMath::Clamp(PlanQuality + 7, 0, 100);
		Heat = FMath::Clamp(Heat - 4, 0, 100);
		AddLog(FString::Printf(TEXT("%s: the crew takes the quiet route."), *Stage));
	}
	else
	{
		PlanQuality = FMath::Clamp(PlanQuality + 11, 0, 100);
		Heat = FMath::Clamp(Heat + 12, 0, 100);
		AddLog(FString::Printf(TEXT("%s: the crew moves fast. Security attention rises."), *Stage));
	}

	++ExecutionStep;
	if (ExecutionStep >= 3) { ResolveHeist(); }
	else { OnStatsChanged.Broadcast(); }
	return true;
}

float UHeistCampaignSubsystem::ComputeSuccessChance(bool bIncludeHiddenTraitors) const
{
	float SkillSum = 0.f, TrustSum = 0.f;
	int32 Active = 0, Traitors = 0;
	bool bHacker = false, bSafecracker = false, bInfiltrator = false;

	for (const TPair<FName, FHeistMemberState>& Pair : Members)
	{
		const FHeistMemberState& S = Pair.Value;
		const FHeistMemberRow* Row = RosterData.Find(Pair.Key);
		if (!S.bRecruited || !Row) { continue; }

		if (S.bBetrayer && (bIncludeHiddenTraitors || S.bBetrayalKnown)) { ++Traitors; continue; }

		SkillSum += Row->Skill;
		TrustSum += S.Trust;
		++Active;
		bHacker |= Row->Role == EHeistRole::Hacker;
		bSafecracker |= Row->Role == EHeistRole::Safecracker;
		bInfiltrator |= Row->Role == EHeistRole::Infiltrator;
	}

	const float AvgSkill = Active ? SkillSum / Active : 0.f;
	const float AvgTrust = Active ? TrustSum / Active : 0.f;

	float Chance = 0.35f * PlanQuality / 100.f + 0.30f * AvgSkill / 100.f + 0.15f * (100 - Heat) / 100.f + 0.20f * AvgTrust / 100.f;
	Chance -= 0.20f * Traitors;
	if (!bHacker) { Chance -= 0.08f; }
	if (!bSafecracker) { Chance -= 0.08f; }
	if (!bInfiltrator) { Chance -= 0.08f; }
	return FMath::Clamp(Chance, 0.02f, 0.95f);
}

void UHeistCampaignSubsystem::ResolveHeist()
{
	if (!CanLaunchHeist() && !bHeistInProgress) { return; }

	const float Chance = ComputeSuccessChance(true);
	const bool bSuccess = Stream.FRand() < Chance;

	int32 Traitors = 0;
	FString Lines;
	for (const FName& Id : RosterOrder)
	{
		const FHeistMemberState* S = Members.Find(Id);
		const FHeistMemberRow* Row = RosterData.Find(Id);
		if (!S || !Row || !S->bRecruited) { continue; }

		const FString Name = Row->DisplayName.ToString();
		if (S->bBetrayer)
		{
			++Traitors;
			Lines += FString::Printf(TEXT("%s sold you out. All they ever wanted was %s.\n"), *Name, *FString(HeistMotiveName(Row->SecretMotive)).ToLower());
		}
		else if (S->Trust >= 70)
		{
			Lines += FString::Printf(TEXT("%s stayed loyal to the end.\n"), *Name);
		}
		else if (S->Trust <= 30)
		{
			Lines += FString::Printf(TEXT("%s did the job but never forgave you.\n"), *Name);
		}
		else
		{
			Lines += FString::Printf(TEXT("%s took their cut and disappeared.\n"), *Name);
		}
	}

	FString Title, Intro;
	if (bSuccess && Traitors == 0)      { Title = TEXT("Clean Getaway");     Intro = TEXT("The Meridian Crown is yours, and the crew made it out together."); }
	else if (bSuccess)                  { Title = TEXT("Rich, But Betrayed"); Intro = TEXT("You got the Crown, but not everyone on the crew was ever on your side."); }
	else if (Traitors > 0)              { Title = TEXT("Sold Out");          Intro = TEXT("The alarms were already waiting for you. Someone made sure of it."); }
	else                                { Title = TEXT("Caught Cold");       Intro = TEXT("The vault sealed, the sirens rose, and the plan was not good enough."); }

	Outcome.bSuccess = bSuccess;
	Outcome.Title = Title;
	Outcome.Body = Intro + TEXT("\n\n") + Lines;
	bHeistResolved = true;
	bHeistInProgress = false;
	AddLog(FString::Printf(TEXT("The heist is over: %s."), *Title));
	OnStatsChanged.Broadcast();
}

void UHeistCampaignSubsystem::AddLog(const FString& Line)
{
	EventLog.Add(Line);
	while (EventLog.Num() > 60) { EventLog.RemoveAt(0); }
}

bool UHeistCampaignSubsystem::HasSave() const
{
	return HasSaveSlot(0);
}

bool UHeistCampaignSubsystem::SaveCampaign()
{
	return SaveCampaignToSlot(0);
}

bool UHeistCampaignSubsystem::SaveCampaignToSlot(int32 SlotIndex)
{
	if (SlotIndex < 0 || SlotIndex > 1) { return false; }
	UHeistSaveGame* Save = Cast<UHeistSaveGame>(UGameplayStatics::CreateSaveGameObject(UHeistSaveGame::StaticClass()));
	if (!Save) { return false; }

	Save->SlotIndex = SlotIndex;
	{
		// UE 5.8's ToFormattedString has no %b (it prints a literal "b"), so spell the month out.
		static const TCHAR* Months[] = { TEXT("Jan"), TEXT("Feb"), TEXT("Mar"), TEXT("Apr"), TEXT("May"), TEXT("Jun"),
			TEXT("Jul"), TEXT("Aug"), TEXT("Sep"), TEXT("Oct"), TEXT("Nov"), TEXT("Dec") };
		const FDateTime Now = FDateTime::Now();
		Save->SavedAt = FString::Printf(TEXT("%s %d, %d  %02d:%02d"), Months[Now.GetMonth() - 1], Now.GetDay(), Now.GetYear(), Now.GetHour(), Now.GetMinute());
	}
	Save->Money = Money;
	Save->Heat = Heat;
	Save->PlanQuality = PlanQuality;
	Save->Day = Day;
	Save->DecisionIndex = DecisionIndex;
	Save->bHeistResolved = bHeistResolved;
	Save->bHeistInProgress = bHeistInProgress;
	Save->ExecutionStep = ExecutionStep;
	Save->Outcome = Outcome;
	Save->Members = Members;
	Save->ScoutedLocations = ScoutedLocations;
	Save->EventLog = EventLog;
	Save->SaveVersion = UHeistSaveGame::CurrentVersion;
	if (const UHeistStorySubsystem* Story = GetGameInstance()->GetSubsystem<UHeistStorySubsystem>())
	{
		Save->World = Story->GetState();
		Save->MissionTitle = Story->GetProgressTitle();
		Save->StoryProgress = Story->GetStoryProgress();
	}

	const bool bOk = UGameplayStatics::SaveGameToSlot(Save, GetSaveSlotName(SlotIndex), 0);
	if (bOk) { AddLog(FString::Printf(TEXT("Saved to Slot %c."), SlotIndex == 0 ? TCHAR('A') : TCHAR('B'))); }
	return bOk;
}

bool UHeistCampaignSubsystem::LoadCampaign()
{
	return LoadCampaignFromSlot(0);
}

bool UHeistCampaignSubsystem::HasSaveSlot(int32 SlotIndex) const
{
	return SlotIndex >= 0 && SlotIndex <= 1 && UGameplayStatics::DoesSaveGameExist(GetSaveSlotName(SlotIndex), 0);
}

FString UHeistCampaignSubsystem::GetSaveSlotName(int32 SlotIndex)
{
	return FString::Printf(TEXT("HeistCampaignSlot%d"), SlotIndex);
}

FString UHeistCampaignSubsystem::GetSaveSlotSummary(int32 SlotIndex) const
{
	if (!HasSaveSlot(SlotIndex)) { return TEXT("EMPTY SLOT — Start a new operation"); }
	const UHeistSaveGame* Save = Cast<UHeistSaveGame>(UGameplayStatics::LoadGameFromSlot(GetSaveSlotName(SlotIndex), 0));
	if (!Save) { return TEXT("SAVE UNAVAILABLE"); }
	return FString::Printf(TEXT("Day %d  •  $%d  •  %s"), Save->Day, Save->Money,
		Save->SavedAt.IsEmpty() ? TEXT("Previous build save") : *Save->SavedAt);
}

bool UHeistCampaignSubsystem::LoadCampaignFromSlot(int32 SlotIndex)
{
	if (!HasSaveSlot(SlotIndex)) { return false; }
	UHeistSaveGame* Save = Cast<UHeistSaveGame>(UGameplayStatics::LoadGameFromSlot(GetSaveSlotName(SlotIndex), 0));
	if (!Save) { return false; }

	Money = Save->Money;
	Heat = Save->Heat;
	PlanQuality = Save->PlanQuality;
	Day = Save->Day;
	DecisionIndex = Save->DecisionIndex;
	bHeistResolved = Save->bHeistResolved;
	bHeistInProgress = Save->bHeistInProgress;
	ExecutionStep = Save->ExecutionStep;
	Outcome = Save->Outcome;
	Members = Save->Members;
	ScoutedLocations = Save->ScoutedLocations;
	EventLog = Save->EventLog;
	if (UHeistStorySubsystem* Story = GetGameInstance()->GetSubsystem<UHeistStorySubsystem>())
	{
		// Planning-only saves have no open-world state yet: start the story from the top.
		if (Save->SaveVersion >= 2) { Story->SetState(Save->World); }
		else { Story->ResetForNewGame(); }
	}

	// Make sure every roster member has a state entry (in case the roster changed).
	for (const FName& Id : RosterOrder)
	{
		if (!Members.Contains(Id))
		{
			FHeistMemberState S;
			S.Id = Id;
			S.Trust = RosterData.FindChecked(Id).StartingTrust;
			Members.Add(Id, S);
		}
	}

	AddLog(TEXT("Game loaded."));
	OnStatsChanged.Broadcast();
	return true;
}

FHeistSlotInfo UHeistCampaignSubsystem::GetSlotInfo(int32 SlotIndex) const
{
	FHeistSlotInfo Info;
	if (!HasSaveSlot(SlotIndex)) { return Info; }
	Info.bUsed = true;
	const UHeistSaveGame* Save = Cast<UHeistSaveGame>(UGameplayStatics::LoadGameFromSlot(GetSaveSlotName(SlotIndex), 0));
	if (!Save)
	{
		Info.bReadable = false;
		return Info;
	}
	Info.bLegacy = Save->SaveVersion < 2;
	// Saves from before the date fix stored "b 25, 2026" (UE 5.8 has no %b); the month is lost.
	Info.SavedAt = Save->SavedAt.StartsWith(TEXT("b ")) ? FString() : Save->SavedAt;
	Info.Cash = Save->Money;
	if (Info.bLegacy)
	{
		Info.MissionTitle = TEXT("Prototype planning save");
		Info.ModeName = TEXT("Story restarts at Mission 1");
		Info.AreaName = FString::Printf(TEXT("Planning day %d"), Save->Day);
		return Info;
	}
	Info.MissionTitle = Save->MissionTitle;
	Info.ModeName = Save->World.PlayMode == EHeistPlayMode::FreeRoam ? TEXT("Free Roam") : TEXT("Storyline");
	int32 CrewIn = 0;
	for (const TPair<FName, EHeistCrewStatus>& P : Save->World.Crew) { CrewIn += P.Value == EHeistCrewStatus::Recruited ? 1 : 0; }
	if (CrewIn > 0) { Info.ModeName += FString::Printf(TEXT("  ·  crew of %d"), CrewIn); }
	Info.AreaName = Save->World.AreaName;
	Info.PlayTimeSeconds = Save->World.PlayTimeSeconds;
	Info.StoryProgress = Save->StoryProgress;
	return Info;
}

bool UHeistCampaignSubsystem::BeginSessionInSlot(int32 SlotIndex)
{
	if (SlotIndex < 0 || SlotIndex > 1) { return false; }
	ActiveSlot = SlotIndex;
	if (HasSaveSlot(SlotIndex) && LoadCampaignFromSlot(SlotIndex))
	{
		UE_LOG(LogTemp, Display, TEXT("Heist: continuing Slot %s"), *SlotLetter(SlotIndex));
		return true;
	}
	StartNewCampaign();
	if (UHeistStorySubsystem* Story = GetGameInstance()->GetSubsystem<UHeistStorySubsystem>())
	{
		Story->ResetForNewGame();
	}
	UE_LOG(LogTemp, Display, TEXT("Heist: new game in Slot %s"), *SlotLetter(SlotIndex));
	// Claim the slot now so it is never shown as empty once a game has started in it.
	return SaveCampaignToSlot(SlotIndex);
}

bool UHeistCampaignSubsystem::SaveActiveSlot()
{
	return ActiveSlot != INDEX_NONE && SaveCampaignToSlot(ActiveSlot);
}
