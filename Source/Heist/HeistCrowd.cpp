#include "HeistCrowd.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "HeistPeople.h"
#include "HeistSettings.h"
#include "HeistTraffic.h"
#include "HeistWorldGameMode.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr float PedCurb = 16.f;
	constexpr float PedSidewalkCentre = 175.f;   // from the kerb to the walking line (sidewalks are 3.5 m)
	constexpr float PedLateralMax = 115.f;
	constexpr float PedSpawnMin = 3500.f, PedSpawnMax = 10000.f, PedRecycleAt = 12000.f;
	constexpr float PedNearRange = 6000.f;       // full-rate updates inside this
	constexpr float PedShadowRange = 3500.f;
	constexpr float PedRunSpeed = 330.f;
}

// ------------------------------------------------------------------ pedestrian actor

AHeistPedestrian::AHeistPedestrian()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));     // the mannequin faces +Y
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetAnimInstanceClass(UHeistCrowdAnimInstance::StaticClass());
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	HeistPeople::ConfigureComponent(Body, true);
}

void AHeistPedestrian::Dress(FName PersonId, float Phase)
{
	Person = PersonId;
	const FHeistPersonSpec* Spec = HeistPeople::Find(PersonId);
	bFemale = Spec && Spec->bFemale;
	HeistPeople::Apply(Body, PersonId);
	if (!Body->GetAnimInstance()) { Body->InitAnim(true); }
	if (UHeistCrowdAnimInstance* A = GetAnim())
	{
		A->SetGait(bFemale, Phase);
		A->SetSpeed(0.f);
	}
}

UHeistCrowdAnimInstance* AHeistPedestrian::GetAnim() const
{
	return Body ? Cast<UHeistCrowdAnimInstance>(Body->GetAnimInstance()) : nullptr;
}

// ------------------------------------------------------------------ subsystem

bool UHeistCrowdSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W && (W->WorldType == EWorldType::Game || W->WorldType == EWorldType::PIE);
}

UHeistCrowdSubsystem* UHeistCrowdSubsystem::Get(const UObject* Context)
{
	const UWorld* W = Context ? Context->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UHeistCrowdSubsystem>() : nullptr;
}

TStatId UHeistCrowdSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UHeistCrowdSubsystem, STATGROUP_Tickables);
}

void UHeistCrowdSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	bActive = Cast<AHeistWorldGameMode>(InWorld.GetAuthGameMode()) != nullptr && !FParse::Param(FCommandLine::Get(), TEXT("HeistNoPeds"));
	if (!bActive) { return; }
	Cap = FHeistSettings::Load().Graphics == EHeistGraphics::High ? 56 : 36;
	FParse::Value(FCommandLine::Get(), TEXT("HeistPeds="), Cap);
	Rng.Initialize(int32(FPlatformTime::Cycles() & 0x7fffffff));
	HeistPeople::PreloadCrowd();
	FHeistGait::Get(false);
	FHeistGait::Get(true);
}

void UHeistCrowdSubsystem::Deinitialize()
{
	Walkers.Reset();
	Pool.Reset();
	Owned.Reset();
	Super::Deinitialize();
}

float UHeistCrowdSubsystem::SidewalkOffset(int32 Road) const
{
	const UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this);
	return T && T->GetRoads().IsValidIndex(Road) ? T->GetRoads()[Road].Width * 0.5f + PedCurb + PedSidewalkCentre : 800.f;
}

bool UHeistCrowdSubsystem::BuildLines()
{
	const UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this);
	if (!T || !T->IsActive() || T->GetRoads().Num() == 0) { return false; }
	const TArray<FHeistTrafficRoad>& Roads = T->GetRoads();
	const TArray<FHeistTrafficNode>& Nodes = T->GetNodes();
	Lines.Reset();
	RoadNodes.Reset();
	RoadNodes.SetNum(Roads.Num());
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		// Streets at ground level only: the interstate's decks have no pavements.
		if (FMath::Abs(Roads[r].Z) > 50.f || Roads[r].Hi - Roads[r].Lo < 3000.f) { continue; }
		Lines.Add(r);
	}
	for (int32 n = 0; n < Nodes.Num(); ++n)
	{
		if (Nodes[n].RoadX != INDEX_NONE) { RoadNodes[Nodes[n].RoadX].Add(n); }
		if (Nodes[n].RoadY != INDEX_NONE) { RoadNodes[Nodes[n].RoadY].Add(n); }
	}
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		const bool bX = Roads[r].bAlongX;
		RoadNodes[r].Sort([&Nodes, bX](int32 A, int32 B) { return (bX ? Nodes[A].Center.X : Nodes[A].Center.Y) < (bX ? Nodes[B].Center.X : Nodes[B].Center.Y); });
	}
	UE_LOG(LogTemp, Display, TEXT("Heist: crowd on %d streets (cap %d)"), Lines.Num(), Cap);
	return Lines.Num() > 0;
}

float UHeistCrowdSubsystem::Across(const FHeistWalker& W) const
{
	const UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this);
	const FHeistTrafficRoad& R = T->GetRoads()[W.Road];
	return R.C + W.Side * (SidewalkOffset(W.Road) + W.Lateral);
}

FVector UHeistCrowdSubsystem::WorldAt(const FHeistWalker& W) const
{
	const UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this);
	const bool bX = T->GetRoads()[W.Road].bAlongX;
	const float A = Across(W);
	return bX ? FVector(W.S, A, W.Z) : FVector(A, W.S, W.Z);
}

int32 UHeistCrowdSubsystem::NextNode(const FHeistWalker& W) const
{
	const UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this);
	const bool bX = T->GetRoads()[W.Road].bAlongX;
	const TArray<int32>& List = RoadNodes[W.Road];
	if (W.Dir > 0)
	{
		for (int32 n : List) { const float At = bX ? T->GetNodes()[n].Center.X : T->GetNodes()[n].Center.Y; if (At > W.S + 50.f) { return n; } }
	}
	else
	{
		for (int32 i = List.Num() - 1; i >= 0; --i) { const int32 n = List[i]; const float At = bX ? T->GetNodes()[n].Center.X : T->GetNodes()[n].Center.Y; if (At < W.S - 50.f) { return n; } }
	}
	return INDEX_NONE;
}

AHeistPedestrian* UHeistCrowdSubsystem::TakeActor()
{
	while (Pool.Num())
	{
		AHeistPedestrian* P = Pool.Pop();
		if (IsValid(P)) { return P; }
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	AHeistPedestrian* P = GetWorld()->SpawnActor<AHeistPedestrian>(AHeistPedestrian::StaticClass(), FTransform::Identity, SP);
	if (P) { Owned.Add(P); }
	return P;
}

bool UHeistCrowdSubsystem::Spawn(const FVector& Viewer, const FVector& ViewDir, bool bAnywhere, const FVector* Near)
{
	const UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this);
	if (!T || Lines.Num() == 0) { return false; }
	const TArray<FHeistTrafficRoad>& Roads = T->GetRoads();
	const FVector Centre = Near ? *Near : Viewer;
	const float MinD = Near ? 300.f : (bAnywhere ? 1500.f : PedSpawnMin);
	const float MaxD = Near ? 4000.f : PedSpawnMax;
	for (int32 Try = 0; Try < 16; ++Try)
	{
		FHeistWalker W;
		W.Road = Lines[Rng.RandRange(0, Lines.Num() - 1)];
		const FHeistTrafficRoad& R = Roads[W.Road];
		// A point on this street's sidewalk near the centre of interest.
		const float AlongC = R.bAlongX ? Centre.X : Centre.Y;
		const float AcrossC = R.bAlongX ? Centre.Y : Centre.X;
		if (FMath::Abs(AcrossC - R.C) > MaxD) { continue; }
		W.S = FMath::Clamp(AlongC + Rng.FRandRange(-MaxD, MaxD), R.Lo + 300.f, R.Hi - 300.f);
		W.Side = Rng.FRand() < 0.5f ? -1 : 1;
		W.Dir = Rng.FRand() < 0.5f ? -1 : 1;
		W.Lateral = W.LateralGoal = Rng.FRandRange(-PedLateralMax, PedLateralMax) * 0.8f;
		W.Z = R.Z + PedCurb;
		const FVector P = WorldAt(W);
		const float D = FVector::Dist2D(P, Centre);
		if (D < MinD || D > MaxD) { continue; }
		if (!bAnywhere && !Near)
		{
			// Out of sight: behind the camera or far off.
			const FVector To = (P - Viewer).GetSafeNormal2D();
			if (FVector::DotProduct(To, ViewDir.GetSafeNormal2D()) > 0.3f && D < 7000.f) { continue; }
		}
		// On the ground (a pavement or a plaza, not water or a roof), and not inside a palm, kiosk or wall.
		FHitResult Hit;
		FCollisionQueryParams Q(TEXT("HeistCrowdSpawn"), false);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 250.f), P - FVector(0, 0, 400.f), ECC_Visibility, Q)) { continue; }
		if (FMath::Abs(Hit.ImpactPoint.Z - (R.Z + PedCurb)) > 80.f || Hit.ImpactNormal.Z < 0.8f) { continue; }
		W.Z = Hit.ImpactPoint.Z;
		if (GetWorld()->OverlapAnyTestByChannel(FVector(P.X, P.Y, W.Z + 100.f), FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeCapsule(30.f, 60.f), Q)) { continue; }
		AHeistPedestrian* A = TakeActor();
		if (!A) { return false; }
		const FName Person = HeistPeople::PickCrowd(Rng);
		if (Person.IsNone() || !HeistPeople::Mesh(Person)) { Pool.Add(A); return false; }
		A->Dress(Person, Rng.FRand());
		A->SetActorHiddenInGame(false);
		W.Actor = A;
		const FHeistPersonSpec* Spec = HeistPeople::Find(Person);
		// Everyone has their own pace: older people slower, some strolling, some in a hurry.
		const float Base = Spec && Spec->Age == 2 ? 112.f : (Spec && Spec->Age == 0 ? 142.f : 132.f);
		W.Cruise = Base * Rng.FRandRange(0.85f, 1.12f);
		W.Speed = W.Cruise;
		W.Yaw = R.bAlongX ? (W.Dir > 0 ? 0.f : 180.f) : (W.Dir > 0 ? 90.f : -90.f);
		W.NextPause = Rng.FRandRange(15.f, 60.f);
		W.Slot = Frame + uint32(Walkers.Num());
		W.Node = NextNode(W);
		A->SetActorLocationAndRotation(WorldAt(W), FRotator(0.f, W.Yaw, 0.f));
		Walkers.Add(W);
		return true;
	}
	return false;
}

void UHeistCrowdSubsystem::Recycle(int32 Index)
{
	if (AHeistPedestrian* A = Walkers[Index].Actor.Get())
	{
		A->SetActorHiddenInGame(true);
		if (UHeistCrowdAnimInstance* Anim = A->GetAnim()) { Anim->SetSpeed(0.f); }
		Pool.Add(A);
	}
	Walkers.RemoveAtSwap(Index);
}

void UHeistCrowdSubsystem::DevPopulateNear(const FVector& Where, int32 Count)
{
	if (!bLinesBuilt) { bLinesBuilt = BuildLines(); }
	for (int32 i = 0, Tries = 0; i < Count && Tries < Count * 6; ++Tries)
	{
		if (Spawn(Where, FVector::ForwardVector, true, &Where)) { ++i; }
	}
	UE_LOG(LogTemp, Display, TEXT("Heist: crowd populated near %s: %d walkers"), *Where.ToString(), Walkers.Num());
}

void UHeistCrowdSubsystem::ArriveAtCorner(FHeistWalker& W)
{
	UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this);
	const TArray<FHeistTrafficRoad>& Roads = T->GetRoads();
	const FHeistTrafficRoad& R = Roads[W.Road];
	const FHeistTrafficNode& N = T->GetNodes()[W.Node];
	const int32 Perp = R.bAlongX ? N.RoadY : N.RoadX;
	const float NodeAt = R.bAlongX ? N.Center.X : N.Center.Y;
	const bool bPerpOk = Roads.IsValidIndex(Perp) && Lines.Contains(Perp);
	// Round the corner onto the cross street, staying on this block.
	const float NewS = Across(W);
	const bool bCanTurn = bPerpOk && NewS + W.Side * 400.f > Roads[Perp].Lo && NewS + W.Side * 400.f < Roads[Perp].Hi;
	// Or cross the street ahead with the lights, if this street goes on past it.
	const float OffP = bPerpOk ? SidewalkOffset(Perp) : 800.f;
	const float FarKerb = NodeAt + W.Dir * (OffP + W.Lateral);
	const bool bCanCross = N.bSignal && bPerpOk && FarKerb + W.Dir * 400.f > R.Lo && FarKerb + W.Dir * 400.f < R.Hi;
	const float Pick = Rng.FRand();
	if (bCanCross && (!bCanTurn || Pick < 0.45f))
	{
		W.Act = FHeistWalker::EAct::WaitToCross;
		W.ActTime = 0.f;
		W.CrossTo = FarKerb;
		return;
	}
	if (bCanTurn)
	{
		const int8 NewSide = int8(-W.Dir);
		const int8 NewDir = W.Side;
		W.Road = Perp;
		W.Side = NewSide;
		W.Dir = NewDir;
		W.S = NewS;
		W.Node = NextNode(W);
		return;
	}
	W.Act = FHeistWalker::EAct::TurnBack;
	W.ActTime = 0.f;
}

void UHeistCrowdSubsystem::UpdateWalker(FHeistWalker& W, float Dt, const FVector& Player, const FVector& PlayerVel, bool bNear)
{
	UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this);
	AHeistPedestrian* A = W.Actor.Get();
	if (!A) { return; }
	UHeistCrowdAnimInstance* Anim = A->GetAnim();
	const FHeistTrafficRoad& R = T->GetRoads()[W.Road];
	FVector Here = WorldAt(W);
	W.ActTime += Dt;
	float Want = W.Cruise;
	const float Heading = R.bAlongX ? (W.Dir > 0 ? 0.f : 180.f) : (W.Dir > 0 ? 90.f : -90.f);
	float YawGoal = Heading;

	// Eli: step aside when he is in the way, get pushed if he walks into them.
	const FVector ToP = Player - Here;
	const float DP = ToP.Size2D();
	if (DP < 220.f && FMath::Abs(ToP.Z) < 200.f && W.Act != FHeistWalker::EAct::Flee)
	{
		const FVector Fwd = FRotator(0.f, Heading, 0.f).Vector();
		const float Ahead = FVector::DotProduct(ToP, Fwd);
		if (Ahead > -40.f)
		{
			// The side of the sidewalk away from him (along "away from the road" when that has room).
			const float PLat = (R.bAlongX ? Player.Y : Player.X) - R.C;
			const float PLatLocal = W.Side * PLat - SidewalkOffset(W.Road);
			W.LateralGoal = PLatLocal > W.Lateral ? -PedLateralMax : PedLateralMax;
			if (FMath::Abs(PLatLocal - W.Lateral) < 60.f) { Want *= 0.35f; }
			if (W.ActTime > 0.5f) { ++DevDodges; W.ActTime = 0.f; }
		}
		if (DP < 55.f)
		{
			// Bumped: shuffle out of his capsule.
			const float Push = (55.f - DP) * (W.Side * ((R.bAlongX ? ToP.Y : ToP.X) > 0.f ? -1.f : 1.f));
			W.Lateral = FMath::Clamp(W.Lateral + Push, -PedLateralMax - 40.f, PedLateralMax + 40.f);
		}
	}
	// A car coming at them fast (Eli driving onto the pavement): run.
	if (PlayerVel.Size2D() > 450.f && DP < 1200.f && W.Act != FHeistWalker::EAct::Flee)
	{
		const FVector V = PlayerVel.GetSafeNormal2D();
		const FVector Rel = Here - Player;
		const float Along = FVector::DotProduct(Rel, V);
		const float Off = FVector::CrossProduct(V, Rel.GetSafeNormal2D()).Size() * Rel.Size2D();
		if (Along > 0.f && Off < 350.f)
		{
			W.Act = FHeistWalker::EAct::Flee;
			W.ActTime = 0.f;
			W.LateralGoal = PedLateralMax + 40.f;      // toward the buildings
			if (FVector::DotProduct(V, FRotator(0.f, Heading, 0.f).Vector()) < 0.f) { W.Dir = int8(-W.Dir); W.Node = NextNode(W); }
			++DevFlees;
		}
	}

	switch (W.Act)
	{
	case FHeistWalker::EAct::Walk:
	{
		W.NextPause -= Dt;
		if (W.NextPause <= 0.f)
		{
			W.Act = FHeistWalker::EAct::Pause;
			W.ActTime = 0.f;
			W.ActLength = Rng.FRandRange(4.f, 11.f);
			W.LateralGoal = PedLateralMax * 0.9f;                         // to the shop-front side
			if (Anim) { Anim->PlayIdleVariant(Rng.RandRange(0, 7)); }
			++DevPauses;
			break;
		}
		if (W.Node == INDEX_NONE)
		{
			// Street end without a corner: turn back before it.
			const float End = W.Dir > 0 ? R.Hi - 300.f : R.Lo + 300.f;
			if ((W.S - End) * W.Dir >= 0.f) { W.Act = FHeistWalker::EAct::TurnBack; W.ActTime = 0.f; }
		}
		else
		{
			const FHeistTrafficNode& N = T->GetNodes()[W.Node];
			const int32 Perp = R.bAlongX ? N.RoadY : N.RoadX;
			const float NodeAt = R.bAlongX ? N.Center.X : N.Center.Y;
			const float Corner = NodeAt - W.Dir * (SidewalkOffset(Perp) + W.Lateral);
			if ((W.S - Corner) * W.Dir >= 0.f) { W.S = Corner; ArriveAtCorner(W); }
		}
		break;
	}
	case FHeistWalker::EAct::Pause:
		Want = 0.f;
		if (W.ActTime >= W.ActLength)
		{
			W.NextPause = Rng.FRandRange(20.f, 70.f);
			W.LateralGoal = Rng.FRandRange(-PedLateralMax, PedLateralMax) * 0.7f;
			if (Rng.FRand() < 0.25f) { W.Act = FHeistWalker::EAct::TurnBack; W.ActTime = 0.f; }
			else { W.Act = FHeistWalker::EAct::Walk; }
		}
		break;
	case FHeistWalker::EAct::WaitToCross:
	{
		Want = 0.f;
		const bool bAlongX = R.bAlongX;
		const float Need = FMath::Abs(W.CrossTo - W.S) / FMath::Max(W.Cruise * 1.3f, 100.f) + 0.5f;
		if (T->GetSignal(W.Node, bAlongX) == EHeistSignal::Green && T->GreenLeft(W.Node, bAlongX) > Need)
		{
			W.Act = FHeistWalker::EAct::Cross;
			W.ActTime = 0.f;
			++DevCrossings;
		}
		else if (W.ActTime > 30.f)
		{
			W.Act = FHeistWalker::EAct::TurnBack;
			W.ActTime = 0.f;
		}
		break;
	}
	case FHeistWalker::EAct::Cross:
		Want = W.Cruise * 1.3f;              // a brisk walk across
		if ((W.S - W.CrossTo) * W.Dir >= 0.f)
		{
			W.S = W.CrossTo;
			W.Act = FHeistWalker::EAct::Walk;
			W.Node = NextNode(W);
		}
		break;
	case FHeistWalker::EAct::TurnBack:
	{
		Want = 0.f;
		if (W.ActTime <= Dt + 0.001f)
		{
			W.TurnFrom = W.Yaw;
			W.TurnBy = 180.f;
			W.ActLength = 1.6f;
			if (Anim && Anim->Gait && Anim->Gait->TurnBack) { W.ActLength = Anim->PlayOneShot(Anim->Gait->TurnBack, 1.25f, 0.2f, 0.3f); }
			++DevTurnBacks;
		}
		const float U = FMath::Clamp(W.ActTime / FMath::Max(W.ActLength, 0.1f), 0.f, 1.f);
		W.Yaw = W.TurnFrom - W.TurnBy * (U * U * (3.f - 2.f * U));    // the clip turns to the left
		YawGoal = W.Yaw;
		if (U >= 1.f)
		{
			W.Dir = int8(-W.Dir);
			W.Node = NextNode(W);
			W.Act = FHeistWalker::EAct::Walk;
			W.Yaw = R.bAlongX ? (W.Dir > 0 ? 0.f : 180.f) : (W.Dir > 0 ? 90.f : -90.f);
		}
		break;
	}
	case FHeistWalker::EAct::Flee:
		Want = PedRunSpeed;
		if (W.ActTime > 3.5f) { W.Act = FHeistWalker::EAct::Walk; W.LateralGoal = PedLateralMax * 0.5f; }
		break;
	}

	// Keep right of people coming the other way.
	if (W.Act == FHeistWalker::EAct::Walk && bNear && (W.Slot & 7) == (Frame & 7))
	{
		for (const FHeistWalker& O : Walkers)
		{
			if (&O == &W || O.Road != W.Road || O.Side != W.Side) { continue; }
			const float Gap = (O.S - W.S) * W.Dir;
			if (Gap <= 0.f || Gap > 450.f || FMath::Abs(O.Lateral - W.Lateral) > 90.f) { continue; }
			if (O.Dir == W.Dir) { Want = FMath::Min(Want, O.Speed > 10.f ? O.Speed : W.Cruise * 0.5f); }
			else
			{
				const float RightSign = (R.bAlongX ? 1.f : -1.f) * W.Side * W.Dir;
				W.LateralGoal = FMath::Clamp(O.Lateral + RightSign * 95.f, -PedLateralMax, PedLateralMax);
			}
		}
	}

	W.Speed = FMath::FInterpTo(W.Speed, Want, Dt, Want > W.Speed ? 2.5f : 5.f);
	if (W.Act != FHeistWalker::EAct::TurnBack) { W.S += W.Dir * W.Speed * Dt; }
	W.Lateral = FMath::FInterpConstantTo(W.Lateral, W.LateralGoal, Dt, 55.f);
	// Face where they are going (rounding a corner turns them smoothly).
	if (W.Act != FHeistWalker::EAct::TurnBack)
	{
		float Diff = FMath::FindDeltaAngleDegrees(W.Yaw, YawGoal);
		if (W.Speed > 20.f && FMath::Abs(W.LateralGoal - W.Lateral) > 2.f) { Diff += FMath::Clamp((W.LateralGoal - W.Lateral) * 0.25f, -20.f, 20.f) * ((R.bAlongX ? 1.f : -1.f) * W.Side * W.Dir); }
		W.Yaw += FMath::Clamp(Diff, -260.f * Dt, 260.f * Dt);
	}
	// Ground height: kerbs, ramps and crossings.
	W.ZTimer -= Dt;
	if (W.ZTimer <= 0.f)
	{
		W.ZTimer = bNear ? 0.4f : 1.5f;
		Here = WorldAt(W);
		FHitResult Hit;
		FCollisionQueryParams Q(TEXT("HeistCrowdGround"), false, A);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Here + FVector(0, 0, 150.f), Here - FVector(0, 0, 300.f), ECC_Visibility, Q) && Hit.ImpactNormal.Z > 0.6f)
		{
			W.Z = FMath::Abs(Hit.ImpactPoint.Z - W.Z) < 60.f || !bNear ? Hit.ImpactPoint.Z : W.Z;
		}
	}
	if (Anim) { Anim->SetSpeed(W.Speed); }
	A->SetActorLocationAndRotation(WorldAt(W), FRotator(0.f, W.Yaw, 0.f), false, nullptr, ETeleportType::None);
}

void UHeistCrowdSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const double T0 = FPlatformTime::Seconds();
	++Frame;
	if (!bLinesBuilt)
	{
		bLinesBuilt = BuildLines();
		if (!bLinesBuilt) { return; }
	}
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) { return; }
	FVector Viewer = Pawn->GetActorLocation();
	FVector ViewDir = Pawn->GetActorForwardVector();
	if (PC->PlayerCameraManager) { Viewer = PC->PlayerCameraManager->GetCameraLocation(); ViewDir = PC->PlayerCameraManager->GetCameraRotation().Vector(); }
	const FVector PlayerLoc = Pawn->GetActorLocation();
	const AActor* Mover = Pawn->GetAttachParentActor() ? Pawn->GetAttachParentActor() : Pawn;    // his car when driving
	const FVector PlayerVel = Mover->GetVelocity();

	// Keep the crowd topped up (out of sight), a few per frame; recycle the far ones.
	if (HeistPeople::IsCrowdLoaded())
	{
		SpawnTimer -= DeltaTime;
		const bool bInitial = Walkers.Num() < Cap / 2 && Frame < 600;
		if (Walkers.Num() < Cap && (SpawnTimer <= 0.f || bInitial))
		{
			Spawn(PlayerLoc, ViewDir, bInitial);
			SpawnTimer = 0.35f;
		}
	}
	for (int32 i = Walkers.Num() - 1; i >= 0; --i)
	{
		FHeistWalker& W = Walkers[i];
		AHeistPedestrian* A = W.Actor.Get();
		if (!A) { Walkers.RemoveAtSwap(i); continue; }
		const float D = FVector::Dist2D(A->GetActorLocation(), PlayerLoc);
		if (D > PedRecycleAt || FMath::Abs(A->GetActorLocation().Z - PlayerLoc.Z) > 3000.f) { Recycle(i); continue; }
		const bool bNear = D < PedNearRange;
		W.PendingDt += DeltaTime;
		if (!bNear && (W.Slot % 3) != (Frame % 3)) { continue; }      // far walkers: every third frame
		const float Dt = FMath::Min(W.PendingDt, 0.25f);
		W.PendingDt = 0.f;
		UpdateWalker(W, Dt, PlayerLoc, PlayerVel, bNear);
		const bool bShadow = D < PedShadowRange;
		if (bShadow != W.bShadow) { W.bShadow = bShadow; A->GetBody()->SetCastShadow(bShadow); }
	}
	const float Ms = float((FPlatformTime::Seconds() - T0) * 1000.0);
	DevTickMsAvg = DevTickMsAvg <= 0.f ? Ms : FMath::Lerp(DevTickMsAvg, Ms, 0.02f);
}
