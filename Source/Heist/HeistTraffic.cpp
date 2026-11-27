#include "HeistTraffic.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HeistCivilian.h"
#include "HeistPlayerCharacter.h"
#include "HeistVehicles.h"
#include "HeistWorldGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

DECLARE_CYCLE_STAT(TEXT("Heist traffic"), STAT_HeistTraffic, STATGROUP_Game);

namespace
{
	constexpr float StopGap = 380.f;        // crosswalk + stop line beyond the cross street's curb (cm)
	constexpr float IdmB = 320.f;           // comfortable braking (cm/s^2)
	constexpr float IdmS0 = 250.f;          // minimum gap (cm)
	constexpr float IdmT = 1.4f;            // time headway (s)
	constexpr float SpawnMin = 9000.f, SpawnMax = 22000.f, DespawnDist = 26000.f;
	constexpr float FarUpdate = 12000.f;    // beyond this, cars update every third frame
	constexpr float DetailDist = 6000.f;    // wheels, steering and drivers only within this

	FVector2D RightOf(const FVector2D& D) { return FVector2D(-D.Y, D.X); }
	FVector2D LeftOf(const FVector2D& D) { return FVector2D(D.Y, -D.X); }
	bool Same(const FVector2D& A, const FVector2D& B) { return FVector2D::DotProduct(A, B) > 0.9f; }

	float CycleLength() { return 2.f * (UHeistTrafficSubsystem::Green + UHeistTrafficSubsystem::Yellow + UHeistTrafficSubsystem::AllRed); }
}

// ------------------------------------------------------------------ lanes

FVector FHeistTrafficLane::At(float S, FVector* OutTangent) const
{
	if (Points.Num() < 2) { if (OutTangent) { *OutTangent = FVector(Dir, 0.f); } return Points.Num() ? Points[0] : FVector::ZeroVector; }
	S = FMath::Clamp(S, 0.f, Length);
	int32 i = 1;
	while (i < Cum.Num() - 1 && Cum[i] < S) { ++i; }
	const float Seg = FMath::Max(Cum[i] - Cum[i - 1], 1.f);
	const float T = (S - Cum[i - 1]) / Seg;
	if (OutTangent) { *OutTangent = (Points[i] - Points[i - 1]).GetSafeNormal(); }
	return FMath::Lerp(Points[i - 1], Points[i], T);
}

// ------------------------------------------------------------------ subsystem

bool UHeistTrafficSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W && (W->WorldType == EWorldType::Game || W->WorldType == EWorldType::PIE);
}

UHeistTrafficSubsystem* UHeistTrafficSubsystem::Get(const UObject* Context)
{
	const UWorld* W = Context ? Context->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UHeistTrafficSubsystem>() : nullptr;
}

TStatId UHeistTrafficSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UHeistTrafficSubsystem, STATGROUP_Tickables);
}

void UHeistTrafficSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Only the city has traffic (not the title screen's vault).
	bActive = Cast<AHeistWorldGameMode>(InWorld.GetAuthGameMode()) != nullptr && !FParse::Param(FCommandLine::Get(), TEXT("HeistNoTraffic"));
	if (!bActive) { return; }
	BuildNetwork();
	CarCap = FParse::Param(FCommandLine::Get(), TEXT("HeistFewCars")) ? 8 : 26;
	FParse::Value(FCommandLine::Get(), TEXT("HeistCars="), CarCap);
	// Start loading a first working set of models straight away (in the background).
	while (WorkingSet.Num() < 10)
	{
		const FName M = PickModel();
		if (M.IsNone() || WorkingSet.Contains(M)) { if (WorkingSet.Num() >= HeistVehicles::All().Num()) { break; } continue; }
		WorkingSet.Add(M);
		HeistVehicles::RequestModel(M);
	}
	UE_LOG(LogTemp, Display, TEXT("Heist traffic: %d roads, %d intersections, %d lanes/paths, cap %d cars, %d models in the working set"),
		Roads.Num(), Nodes.Num(), Lanes.Num(), CarCap, WorkingSet.Num());
}

void UHeistTrafficSubsystem::Deinitialize()
{
	Cars.Reset();
	Super::Deinitialize();
}

int32 UHeistTrafficSubsystem::AddLane(FHeistTrafficLane&& L)
{
	L.Cum.SetNum(L.Points.Num());
	float Acc = 0.f;
	for (int32 i = 0; i < L.Points.Num(); ++i)
	{
		if (i > 0) { Acc += FVector::Dist(L.Points[i - 1], L.Points[i]); }
		L.Cum[i] = Acc;
	}
	L.Length = Acc;
	return Lanes.Add(MoveTemp(L));
}

void UHeistTrafficSubsystem::BuildNetwork()
{
	Roads.Reset();
	auto R = [this](bool bAlongX, float C, float Lo, float Hi, float Width, float Median, int32 NLanes, bool bParking, bool bSignal, float SpeedKmh, float DeckZ, const TCHAR* Name)
	{
		FHeistTrafficRoad Road;
		Road.bAlongX = bAlongX; Road.C = C; Road.Lo = FMath::Min(Lo, Hi); Road.Hi = FMath::Max(Lo, Hi); Road.Width = Width; Road.Median = Median;
		Road.Lanes = FMath::Max(1, NLanes); Road.bParking = bParking; Road.bSignal = bSignal; Road.SpeedLimit = SpeedKmh / 0.036f; Road.Z = DeckZ; Road.Name = Name;
		Roads.Add(Road);
	};
	// The interstate (and later the island): explicit nodes, lanes and joins.
	struct FExNode { int32 Id; FVector P; bool bSignal; };
	struct FExLane { int32 Id, From, To; float Speed; bool bYield, bSpawn; TArray<FVector> Points; };
	TArray<FExNode> ExNodes;
	TArray<FExLane> ExLanes;
	TArray<TPair<int32, int32>> ExJoins;
	auto N = [&ExNodes](int32 Id, float X, float Y, float Z, bool bSignal) { ExNodes.Add({ Id, FVector(X, Y, Z), bSignal }); };
	auto L = [&ExLanes](int32 Id, int32 From, int32 To, float SpeedKmh, bool bYield, bool bSpawn, TArray<FVector> Points)
	{
		ExLanes.Add({ Id, From, To, SpeedKmh / 0.036f, bYield, bSpawn, MoveTemp(Points) });
	};
	auto J = [&ExJoins](int32 A, int32 B) { ExJoins.Add({ A, B }); };
#include "HeistTrafficNet.inl"

	// Intersections: every crossing of a road along X with a road along Y.
	TArray<TArray<int32>> RoadNodes;
	RoadNodes.SetNum(Roads.Num());
	for (int32 a = 0; a < Roads.Num(); ++a)
	{
		if (!Roads[a].bAlongX) { continue; }
		for (int32 b = 0; b < Roads.Num(); ++b)
		{
			if (Roads[b].bAlongX) { continue; }
			const FHeistTrafficRoad& X = Roads[a];
			const FHeistTrafficRoad& Y = Roads[b];
			if (FMath::Abs(X.Z - Y.Z) > 100.f) { continue; }        // a bridge over a street is not a junction
			if (Y.C < X.Lo - 100.f || Y.C > X.Hi + 100.f || X.C < Y.Lo - 100.f || X.C > Y.Hi + 100.f) { continue; }
			FHeistTrafficNode Nn;
			Nn.Center = FVector(Y.C, X.C, X.Z);
			Nn.Half = FVector2D(Y.Width * 0.5f, X.Width * 0.5f);
			Nn.bSignal = X.bSignal || Y.bSignal;
			Nn.Offset = FMath::Fmod(FMath::Abs(Nn.Center.X + Nn.Center.Y) / 1600.f, CycleLength());
			Nn.RoadX = a;
			Nn.RoadY = b;
			const int32 Id = Nodes.Add(Nn);
			RoadNodes[a].Add(Id);
			RoadNodes[b].Add(Id);
		}
	}
	// Explicit nodes (ramp terminals) join every road whose centre line runs through them.
	TMap<int32, int32> ExNodeIndex;
	for (const FExNode& E : ExNodes)
	{
		FHeistTrafficNode Nd;
		Nd.Center = E.P;
		Nd.bSignal = E.bSignal;
		Nd.Half = FVector2D(700.f, 400.f);
		Nd.Offset = FMath::Fmod(FMath::Abs(E.P.X + E.P.Y) / 1600.f, CycleLength());
		const int32 Id = Nodes.Add(Nd);
		ExNodeIndex.Add(E.Id, Id);
		for (int32 r = 0; r < Roads.Num(); ++r)
		{
			const FHeistTrafficRoad& Rd = Roads[r];
			const float Along = Rd.bAlongX ? E.P.X : E.P.Y;
			const float Across = Rd.bAlongX ? E.P.Y : E.P.X;
			if (FMath::Abs(Across - Rd.C) < 100.f && Along >= Rd.Lo - 100.f && Along <= Rd.Hi + 100.f)
			{
				RoadNodes[r].Add(Id);
				if (Rd.bAlongX) { Nodes[Id].Half.Y = Rd.Width * 0.5f; } else { Nodes[Id].Half.X = Rd.Width * 0.5f; }
			}
		}
	}
	// Street lanes between consecutive intersections, both directions, right-hand traffic.
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		const FHeistTrafficRoad& Road = Roads[r];
		TArray<int32>& RN = RoadNodes[r];
		RN.Sort([this, &Road](int32 A, int32 B) { return Road.bAlongX ? Nodes[A].Center.X < Nodes[B].Center.X : Nodes[A].Center.Y < Nodes[B].Center.Y; });
		for (int32 i = 0; i + 1 < RN.Num(); ++i)
		{
			const FHeistTrafficNode& NA = Nodes[RN[i]];
			const FHeistTrafficNode& NB = Nodes[RN[i + 1]];
			const float TA = (Road.bAlongX ? NA.Center.X + NA.Half.X : NA.Center.Y + NA.Half.Y) + StopGap;
			const float TB = (Road.bAlongX ? NB.Center.X - NB.Half.X : NB.Center.Y - NB.Half.Y) - StopGap;
			if (TB - TA < 400.f) { continue; }
			for (const int32 Sign : { 1, -1 })
			{
				const FVector2D D = Road.bAlongX ? FVector2D(Sign, 0) : FVector2D(0, Sign);
				const FVector2D Rt = RightOf(D);
				for (int32 k = 0; k < Road.Lanes; ++k)
				{
					float Off;
					if (Road.Median > 0.f)
					{
						const float W = (Road.Width - Road.Median) * 0.5f / Road.Lanes;
						Off = Road.Median * 0.5f + (k + 0.5f) * W;
					}
					else
					{
						Off = Road.bParking ? (Road.Width * 0.5f - 230.f) * 0.5f : Road.Width * 0.25f;
					}
					auto P = [&Road, &Rt, Off](float T)
					{
						const FVector2D Base = Road.bAlongX ? FVector2D(T, Road.C) : FVector2D(Road.C, T);
						const FVector2D Q = Base + Rt * Off;
						return FVector(Q.X, Q.Y, Road.Z + 2.f);
					};
					FHeistTrafficLane Ln;
					FHeistTrafficLane& SL = Ln;
					SL.Points = Sign > 0 ? TArray<FVector>{ P(TA), P(TB) } : TArray<FVector>{ P(TB), P(TA) };
					SL.Road = r;
					SL.FromNode = Sign > 0 ? RN[i] : RN[i + 1];
					SL.ToNode = Sign > 0 ? RN[i + 1] : RN[i];
					SL.bAlongX = Road.bAlongX;
					SL.Dir = D;
					SL.StartDir = D;
					SL.LaneIndex = k;
					SL.NumLanes = Road.Lanes;
					SL.SpeedLimit = Road.SpeedLimit;
					StreetLanes.Add(AddLane(MoveTemp(Ln)));
				}
			}
		}
	}
	// Explicit lanes (interstate main line, ramps, lane drops) and how they join.
	TMap<int32, int32> ExLaneIndex;
	for (FExLane& E : ExLanes)
	{
		if (E.Points.Num() < 2) { continue; }
		FHeistTrafficLane Ln;
		Ln.Points = MoveTemp(E.Points);
		Ln.Road = -10 - E.Id;
		Ln.FromNode = ExNodeIndex.Contains(E.From) ? ExNodeIndex[E.From] : INDEX_NONE;
		Ln.ToNode = ExNodeIndex.Contains(E.To) ? ExNodeIndex[E.To] : INDEX_NONE;
		const FVector D0 = (Ln.Points[1] - Ln.Points[0]).GetSafeNormal2D();
		const FVector D1 = (Ln.Points.Last() - Ln.Points[Ln.Points.Num() - 2]).GetSafeNormal2D();
		Ln.StartDir = FVector2D(D0.X, D0.Y);
		Ln.Dir = FVector2D(D1.X, D1.Y);
		Ln.bAlongX = FMath::Abs(D1.X) > FMath::Abs(D1.Y);
		Ln.SpeedLimit = E.Speed;
		Ln.bYield = E.bYield;
		const int32 Id = AddLane(MoveTemp(Ln));
		ExLaneIndex.Add(E.Id, Id);
		if (E.bSpawn) { StreetLanes.Add(Id); }
	}
	for (const TPair<int32, int32>& Jn : ExJoins)
	{
		if (ExLaneIndex.Contains(Jn.Key) && ExLaneIndex.Contains(Jn.Value)) { Lanes[ExLaneIndex[Jn.Key]].Next.Add(ExLaneIndex[Jn.Value]); }
	}
	// Paths through each intersection: straight on, right from the outer lane, left from the inner lane.
	const int32 NumStreet = Lanes.Num();
	for (int32 l = 0; l < NumStreet; ++l)
	{
		const int32 Node = Lanes[l].ToNode;
		if (!Nodes.IsValidIndex(Node)) { continue; }
		TArray<int32> Straight, Right, Left;
		for (int32 o = 0; o < NumStreet; ++o)
		{
			if (Lanes[o].FromNode != Node) { continue; }
			const FHeistTrafficLane& In = Lanes[l];
			const FHeistTrafficLane& Out = Lanes[o];
			if (Out.Road == In.Road && Same(Out.StartDir, In.Dir)) { Straight.Add(o); }
			else if (Same(Out.StartDir, RightOf(In.Dir))) { Right.Add(o); }
			else if (Same(Out.StartDir, LeftOf(In.Dir))) { Left.Add(o); }
		}
		const FHeistTrafficLane& In = Lanes[l];
		const bool bOuter = In.LaneIndex == In.NumLanes - 1;
		const bool bInner = In.LaneIndex == 0;
		const bool bNoStraight = Straight.Num() == 0;
		auto Pick = [this](const TArray<int32>& Set, bool bOuterLane)
		{
			int32 Best = INDEX_NONE;
			for (int32 o : Set)
			{
				if (Best == INDEX_NONE || (bOuterLane ? Lanes[o].LaneIndex > Lanes[Best].LaneIndex : Lanes[o].LaneIndex < Lanes[Best].LaneIndex)) { Best = o; }
			}
			return Best;
		};
		TArray<TPair<int32, int32>> Moves;     // (target street lane, turn)
		for (int32 o : Straight) { if (Lanes[o].LaneIndex == FMath::Min(In.LaneIndex, Lanes[o].NumLanes - 1)) { Moves.Add({ o, 0 }); } }
		if ((bOuter || (bNoStraight && In.LaneIndex >= In.NumLanes / 2)) && Right.Num()) { Moves.Add({ Pick(Right, true), 1 }); }
		if ((bInner || (bNoStraight && In.LaneIndex < (In.NumLanes + 1) / 2)) && Left.Num()) { Moves.Add({ Pick(Left, false), -1 }); }
		if (Moves.Num() == 0 && Right.Num()) { Moves.Add({ Pick(Right, true), 1 }); }
		if (Moves.Num() == 0 && Left.Num()) { Moves.Add({ Pick(Left, false), -1 }); }
		for (const TPair<int32, int32>& M : Moves)
		{
			const FHeistTrafficLane& Out = Lanes[M.Key];
			const FVector P0 = Lanes[l].Points.Last();
			const FVector P2 = Out.Points[0];
			FHeistTrafficLane C;
			C.bConnector = true;
			C.Turn = M.Value;
			C.FromNode = Node;
			C.Road = Lanes[l].Road;
			C.bAlongX = Lanes[l].bAlongX;
			C.Dir = Lanes[l].Dir;
			C.StartDir = Lanes[l].Dir;
			C.LaneIndex = Lanes[l].LaneIndex;
			C.NumLanes = Lanes[l].NumLanes;
			C.SpeedLimit = M.Value == 0 ? Lanes[l].SpeedLimit : (M.Value > 0 ? 450.f : 600.f);
			C.Next = { M.Key };
			if (M.Value == 0)
			{
				C.Points = { P0, P2 };
			}
			else
			{
				// Quarter turn: a quadratic curve whose corner is where the two lane lines meet.
				const FVector D0(Lanes[l].Dir, 0.f);
				const FVector P1 = P0 + D0 * FVector::DotProduct(P2 - P0, D0);
				for (int32 s = 0; s <= 10; ++s)
				{
					const float T = s / 10.f;
					C.Points.Add((1 - T) * (1 - T) * P0 + 2 * (1 - T) * T * P1 + T * T * P2);
				}
			}
			const int32 Id = AddLane(MoveTemp(C));
			Lanes[l].Next.Add(Id);
		}
	}
}

FName UHeistTrafficSubsystem::PickModel() const
{
	// Mostly everyday cars, some trucks and SUVs, a few luxury and sports cars, the odd supercar.
	const TArray<FHeistVehicleSpec>& All = HeistVehicles::All();
	float Total = 0.f;
	TArray<float> W;
	for (const FHeistVehicleSpec& S : All)
	{
		float w = 10.f;
		if (S.IsSuper()) { w = 1.f; }
		else if (S.IsTruck()) { w = 7.f; }
		else if (S.Class.Contains(TEXT("Luxury")) || S.Class.Contains(TEXT("Sport sedan")) || S.Class.Contains(TEXT("Electric")) || S.Class.Contains(TEXT("Grand")) || S.Class.Contains(TEXT("Performance"))) { w = 4.f; }
		else if (S.Class.Contains(TEXT("Sports")) || S.Class.Contains(TEXT("uscle")) || S.Class.Contains(TEXT("Roadster"))) { w = 3.f; }
		if (WorkingSet.Contains(S.Id)) { w = 0.f; }
		W.Add(w);
		Total += w;
	}
	if (Total <= 0.f) { return NAME_None; }
	float R = FMath::FRand() * Total;
	for (int32 i = 0; i < All.Num(); ++i) { R -= W[i]; if (R <= 0.f && W[i] > 0.f) { return All[i].Id; } }
	return All.Last().Id;
}

EHeistSignal UHeistTrafficSubsystem::GetSignal(int32 Node, bool bAlongX) const
{
	if (!Nodes.IsValidIndex(Node) || !Nodes[Node].bSignal) { return EHeistSignal::None; }
	const float Half = Green + Yellow + AllRed;
	float T = FMath::Fmod(Time + Nodes[Node].Offset, CycleLength());
	// The first half of the cycle belongs to traffic along X, the second to traffic along Y.
	if (!bAlongX) { T = FMath::Fmod(T + Half, CycleLength()); }
	if (T < Green) { return EHeistSignal::Green; }
	if (T < Green + Yellow) { return EHeistSignal::Yellow; }
	return EHeistSignal::Red;
}

float UHeistTrafficSubsystem::GreenLeft(int32 Node, bool bAlongX) const
{
	if (!Nodes.IsValidIndex(Node) || !Nodes[Node].bSignal) { return 0.f; }
	const float Half = Green + Yellow + AllRed;
	float T = FMath::Fmod(Time + Nodes[Node].Offset, CycleLength());
	if (!bAlongX) { T = FMath::Fmod(T + Half, CycleLength()); }
	return T < Green ? Green - T : 0.f;
}

int32 UHeistTrafficSubsystem::FindNode(const FVector& Where, float MaxDistance) const
{
	int32 Best = INDEX_NONE;
	float BestD = MaxDistance;
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		const float D = FVector::Dist2D(Nodes[i].Center, Where);
		if (D < BestD) { BestD = D; Best = i; }
	}
	return Best;
}

bool UHeistTrafficSubsystem::IsTrafficCar(const AHeistVehicle* V) const
{
	for (const FHeistTrafficCar& C : Cars) { if (C.Actor.Get() == V) { return true; } }
	return false;
}

void UHeistTrafficSubsystem::HoldCar(AHeistVehicle* V, bool bHold)
{
	for (FHeistTrafficCar& C : Cars) { if (C.Actor.Get() == V) { C.bHeld = bHold; C.HeldAway = 0.f; } }
}

void UHeistTrafficSubsystem::ReleaseCar(AHeistVehicle* V)
{
	for (int32 i = Cars.Num() - 1; i >= 0; --i)
	{
		if (Cars[i].Actor.Get() == V)
		{
			Cars.RemoveAtSwap(i);
			if (V) { V->SetInTraffic(false); Loose.Add(V); }
			UE_LOG(LogTemp, Display, TEXT("Heist traffic: %s left traffic (%d cars)"), V && V->GetSpec() ? *V->GetSpec()->DisplayName() : TEXT("car"), Cars.Num());
		}
	}
}

void UHeistTrafficSubsystem::BumpCar(AHeistVehicle* V)
{
	if (!V || !IsTrafficCar(V)) { return; }
	ReleaseCar(V);
	V->WakePhysics();
}

void UHeistTrafficSubsystem::RegisterSignal(AHeistTrafficSignal* S) { Signals.AddUnique(S); }
void UHeistTrafficSubsystem::UnregisterSignal(AHeistTrafficSignal* S) { Signals.Remove(S); }
void UHeistTrafficSubsystem::RegisterParked(AHeistParkedCar* P) { Parked.AddUnique(P); }
void UHeistTrafficSubsystem::UnregisterParked(AHeistParkedCar* P) { Parked.Remove(P); }

// ------------------------------------------------------------------ cars

AHeistVehicle* UHeistTrafficSubsystem::SpawnCar(int32 LaneId, float S, FName Model)
{
	if (!Lanes.IsValidIndex(LaneId) || Model.IsNone()) { return nullptr; }
	const FHeistVehicleSpec* Spec = HeistVehicles::Find(Model);
	if (!Spec) { return nullptr; }
	FVector T;
	const FVector P = Lanes[LaneId].At(S, &T);
	const float Lift = Spec->Ride + 4.f + (Spec->Height - Spec->Ride - 4.f) * 0.5f;
	const FTransform Xf(T.Rotation(), P + FVector(0, 0, Lift));
	AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!V) { return nullptr; }
	V->ModelId = Model;
	V->PaintIndex = -1;
	V->FinishSpawning(Xf);
	V->SetInTraffic(true);
	// Drivers in plain clothes colours (the stand-in mannequin is tinted).
	static const FLinearColor Shirts[] = { FLinearColor(0.35f, 0.12f, 0.05f), FLinearColor(0.05f, 0.12f, 0.3f), FLinearColor(0.25f, 0.25f, 0.22f),
		FLinearColor(0.08f, 0.2f, 0.1f), FLinearColor(0.4f, 0.32f, 0.18f), FLinearColor(0.3f, 0.05f, 0.12f) };
	V->SetNpcDriver(true, Shirts[FMath::RandRange(0, UE_ARRAY_COUNT(Shirts) - 1)]);
	FHeistTrafficCar C;
	C.Actor = V;
	C.Model = Model;
	C.Lane = LaneId;
	C.S = S;
	C.Speed = Lanes[LaneId].SpeedLimit * 0.6f;
	C.DesiredFactor = FMath::FRandRange(0.88f, 1.08f);
	C.HalfLength = Spec->Length * 0.5f;
	C.MaxAccel = Spec->IsSuper() ? 300.f : (Spec->PowerKW > 250 ? 230.f : 170.f);
	C.Slot = FMath::Rand();
	C.NextLane = ChooseNext(C, LaneId);
	Cars.Add(C);
	return V;
}

void UHeistTrafficSubsystem::Despawn(int32 Index)
{
	if (AHeistVehicle* V = Cars[Index].Actor.Get()) { V->Destroy(); }
	Cars.RemoveAtSwap(Index);
}

int32 UHeistTrafficSubsystem::ChooseNext(const FHeistTrafficCar& C, int32 LaneId) const
{
	const FHeistTrafficLane& L = Lanes[LaneId];
	if (L.Next.Num() == 0) { return INDEX_NONE; }
	if (L.bConnector) { return L.Next[0]; }
	// Mostly straight on; some turn.
	TArray<float> W;
	float Total = 0.f;
	for (int32 n : L.Next) { const float w = Lanes[n].Turn == 0 ? 6.f : (Lanes[n].Turn > 0 ? 2.5f : 1.5f); W.Add(w); Total += w; }
	float R = FMath::FRand() * Total;
	for (int32 i = 0; i < L.Next.Num(); ++i) { R -= W[i]; if (R <= 0.f) { return L.Next[i]; } }
	return L.Next.Last();
}

bool UHeistTrafficSubsystem::NodeBoxBusy(int32 Node, int32 IgnoreCar) const
{
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		if (i == IgnoreCar) { continue; }
		const FHeistTrafficCar& O = Cars[i];
		if (Lanes.IsValidIndex(O.Lane) && Lanes[O.Lane].bConnector && Lanes[O.Lane].FromNode == Node) { return true; }
	}
	return false;
}

bool UHeistTrafficSubsystem::OncomingTraffic(const FHeistTrafficLane& Approach) const
{
	for (const FHeistTrafficCar& O : Cars)
	{
		if (!Lanes.IsValidIndex(O.Lane)) { continue; }
		const FHeistTrafficLane& L = Lanes[O.Lane];
		if (!Same(L.Dir, -Approach.Dir)) { continue; }
		if (!L.bConnector && L.ToNode == Approach.ToNode && L.Length - O.S < 3500.f && O.Speed > 100.f) { return true; }
		if (L.bConnector && L.FromNode == Approach.ToNode && L.Turn == 0) { return true; }
	}
	return false;
}

bool UHeistTrafficSubsystem::MustStopAtEnd(FHeistTrafficCar& C, float Dt)
{
	const FHeistTrafficLane& L = Lanes[C.Lane];
	if (L.bYield && L.Next.Num() && L.Length - (C.S + C.HalfLength) < 2500.f)
	{
		// Merging: wait at the end of the ramp while the lane it joins has a car close to the join.
		if (const TArray<int32>* On = CarsOnLane.Find(L.Next[0]))
		{
			for (int32 j : *On) { if (Cars[j].S - Cars[j].HalfLength < 3000.f) { return true; } }
		}
		return false;
	}
	if (L.bConnector || !Nodes.IsValidIndex(L.ToNode)) { return false; }
	const FHeistTrafficNode& N = Nodes[L.ToNode];
	const float Remaining = L.Length - (C.S + C.HalfLength);
	if (Remaining > 4000.f) { return false; }
	const int32 Me = &C - Cars.GetData();
	// Do not drive into the box if the exit is backed up.
	if (Lanes.IsValidIndex(C.NextLane))
	{
		const FHeistTrafficLane& Conn = Lanes[C.NextLane];
		const int32 Exit = Conn.Next.Num() ? Conn.Next[0] : INDEX_NONE;
		if (const TArray<int32>* OnExit = CarsOnLane.Find(Exit))
		{
			for (int32 j : *OnExit) { if (Cars[j].S - Cars[j].HalfLength < 700.f && Cars[j].Speed < 150.f) { return true; } }
		}
	}
	if (N.bSignal)
	{
		const EHeistSignal S = GetSignal(L.ToNode, L.bAlongX);
		if (S == EHeistSignal::Red) { return true; }
		if (S == EHeistSignal::Yellow) { return Remaining > C.Speed * C.Speed / (2.f * 380.f) + 100.f; }
		if (Lanes.IsValidIndex(C.NextLane) && Lanes[C.NextLane].Turn < 0 && OncomingTraffic(L)) { return true; }
		return false;
	}
	// All-way stop: come to a halt at the line, then go in arrival order when the box is clear.
	if (C.StopWait < 0.7f)
	{
		if (Remaining < 200.f && C.Speed < 40.f)
		{
			C.StopWait += Dt;
			if (C.ArrivedAt < 0.f) { C.ArrivedAt = Time; }
		}
		return true;
	}
	if (NodeBoxBusy(L.ToNode, Me)) { return true; }
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		if (i == Me) { continue; }
		const FHeistTrafficCar& O = Cars[i];
		if (!Lanes.IsValidIndex(O.Lane) || Lanes[O.Lane].bConnector || Lanes[O.Lane].ToNode != L.ToNode) { continue; }
		if (O.ArrivedAt >= 0.f && O.StopWait >= 0.7f && O.ArrivedAt < C.ArrivedAt) { return true; }
	}
	return false;
}

float UHeistTrafficSubsystem::LeaderGap(const FHeistTrafficCar& C, float& OutLeaderSpeed) const
{
	float Gap = 1.e6f;
	OutLeaderSpeed = 0.f;
	const float Front = C.S + C.HalfLength;
	auto Scan = [&](int32 LaneId, float Offset)
	{
		const TArray<int32>* On = CarsOnLane.Find(LaneId);
		if (!On) { return false; }
		bool bFound = false;
		for (int32 j : *On)
		{
			const FHeistTrafficCar& O = Cars[j];
			if (&O == &C) { continue; }
			const float Back = Offset + O.S - O.HalfLength;
			if (Back < Front - 1.f && Offset == 0.f) { continue; }
			const float G = Back - Front;
			if (G < Gap) { Gap = G; OutLeaderSpeed = O.Speed; bFound = true; }
		}
		return bFound;
	};
	const FHeistTrafficLane& L = Lanes[C.Lane];
	if (!Scan(C.Lane, 0.f) && Lanes.IsValidIndex(C.NextLane))
	{
		const float Off1 = L.Length;
		if (!Scan(C.NextLane, Off1))
		{
			const FHeistTrafficLane& N1 = Lanes[C.NextLane];
			if (N1.Next.Num()) { Scan(N1.Next[0], Off1 + N1.Length); }
		}
	}
	// People and cars that are not part of the traffic (Eli, his car, stolen or wrecked cars).
	FVector Tan;
	const FVector Pos = L.At(C.S, &Tan);
	const FVector Fwd = Tan.GetSafeNormal2D();
	const FVector FrontPos = Pos + Fwd * C.HalfLength;
	auto Obstacle = [&](const AActor* A, float Radius)
	{
		if (!A) { return; }
		const FVector Rel = A->GetActorLocation() - FrontPos;
		if (FMath::Abs(Rel.Z) > 400.f) { return; }      // under or over the viaduct
		const float Along = FVector::DotProduct(Rel, Fwd);
		if (Along < -Radius || Along > 3500.f) { return; }
		const float Lateral = FMath::Abs(FVector::DotProduct(Rel, FVector(-Fwd.Y, Fwd.X, 0.f)));
		if (Lateral > 120.f + Radius * 0.6f) { return; }
		const float G = Along - Radius;
		if (G < Gap) { Gap = G; OutLeaderSpeed = 0.f; }
	};
	if (const APawn* P = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		const AHeistVehicle* PV = Cast<AHeistVehicle>(P);
		Obstacle(P, PV && PV->GetSpec() ? PV->GetSpec()->Length * 0.5f : 60.f);
	}
	for (const TWeakObjectPtr<AHeistVehicle>& W : Loose)
	{
		if (const AHeistVehicle* V = W.Get(); V && V->GetSpec() && V != UGameplayStatics::GetPlayerPawn(GetWorld(), 0)) { Obstacle(V, V->GetSpec()->Length * 0.5f); }
	}
	return Gap;
}

void UHeistTrafficSubsystem::UpdateCar(FHeistTrafficCar& C, float Dt, const FVector& Viewer, int32 Index)
{
	AHeistVehicle* V = C.Actor.Get();
	if (!V || !Lanes.IsValidIndex(C.Lane)) { return; }
	const FHeistTrafficLane& L0 = Lanes[C.Lane];
	// Desired speed: the limit, less on turns (and slowing ahead of a turn).
	float V0 = L0.SpeedLimit * (L0.bConnector && L0.Turn != 0 ? 1.f : C.DesiredFactor);
	if (!L0.bConnector && Lanes.IsValidIndex(C.NextLane) && Lanes[C.NextLane].Turn != 0)
	{
		const float Dist = FMath::Max(0.f, L0.Length - (C.S + C.HalfLength));
		V0 = FMath::Min(V0, FMath::Sqrt(FMath::Square(Lanes[C.NextLane].SpeedLimit) + 2.f * IdmB * Dist));
	}
	float LeadV = 0.f;
	float Gap = LeaderGap(C, LeadV);
	if (MustStopAtEnd(C, Dt))
	{
		const float StopGapNow = L0.Length - (C.S + C.HalfLength) - 60.f;
		if (StopGapNow < Gap) { Gap = StopGapNow; LeadV = 0.f; }
	}
	float Acc;
	if (C.bHeld)
	{
		Acc = -700.f;
	}
	else
	{
		const float A = C.MaxAccel;
		const float S = FMath::Max(Gap, 5.f);
		const float SStar = IdmS0 + FMath::Max(0.f, C.Speed * IdmT + C.Speed * (C.Speed - LeadV) / (2.f * FMath::Sqrt(A * IdmB)));
		Acc = A * (1.f - FMath::Pow(C.Speed / FMath::Max(V0, 10.f), 4.f) - FMath::Square(SStar / S));
		Acc = FMath::Clamp(Acc, -950.f, A);
		if (Gap < 20.f) { Acc = FMath::Min(Acc, -C.Speed / FMath::Max(Dt, 0.01f)); }
	}
	C.Accel = Acc;
	C.Speed = FMath::Max(0.f, C.Speed + Acc * Dt);
	C.S += C.Speed * Dt;
	// Onto the next lane (or path through the intersection).
	int32 Guard = 0;
	while (Lanes.IsValidIndex(C.Lane) && C.S > Lanes[C.Lane].Length && Guard++ < 4)
	{
		C.S -= Lanes[C.Lane].Length;
		const bool bWasStreet = !Lanes[C.Lane].bConnector;
		if (bWasStreet && Nodes.IsValidIndex(Lanes[C.Lane].ToNode) && GetSignal(Lanes[C.Lane].ToNode, Lanes[C.Lane].bAlongX) == EHeistSignal::Red) { ++DevRedRuns; }
		C.Lane = C.NextLane;
		if (!Lanes.IsValidIndex(C.Lane)) { break; }
		C.NextLane = ChooseNext(C, C.Lane);
		if (bWasStreet) { C.StopWait = 0.f; C.ArrivedAt = -1.f; }
	}
	if (!Lanes.IsValidIndex(C.Lane)) { return; }
	// Pose: kinematic, on the lane, nose along the tangent.
	FVector Tan;
	const FHeistTrafficLane& L = Lanes[C.Lane];
	const FVector P = L.At(C.S, &Tan);
	const FHeistVehicleSpec* Spec = V->GetSpec();
	const float Lift = Spec ? Spec->Ride + 4.f + (Spec->Height - Spec->Ride - 4.f) * 0.5f : 80.f;
	const float Dist2 = FVector::DistSquared(P, Viewer);
	const bool bDetail = Dist2 < DetailDist * DetailDist;
	V->SetFarLOD(Dist2 > 9000.f * 9000.f);
	const float TargetSteer = L.bConnector ? L.Turn * 24.f : 0.f;
	C.Steer = FMath::FInterpTo(C.Steer, TargetSteer, Dt, 4.f);
	V->SetTrafficPose(P + FVector(0, 0, Lift), Tan.Rotation(), C.Speed, C.Steer, Acc < -150.f || C.Speed < 5.f, bDetail, Dt);
}

void UHeistTrafficSubsystem::SpawnAround(const FVector& Viewer, const FVector& ViewDir, bool bInitial)
{
	if (WorkingSet.Num() == 0 || StreetLanes.Num() == 0) { return; }
	int32 Spawned = 0;
	for (int32 Try = 0; Try < 30 && Cars.Num() < CarCap && Spawned < (bInitial ? 40 : 2); ++Try)
	{
		const int32 LaneId = StreetLanes[FMath::RandRange(0, StreetLanes.Num() - 1)];
		const FHeistTrafficLane& L = Lanes[LaneId];
		if (L.Length < 1200.f) { continue; }
		const float S = FMath::FRandRange(600.f, L.Length - 600.f);
		const FVector P = L.At(S);
		const float D = FVector::Dist2D(P, Viewer);
		if (D < (bInitial ? 2500.f : SpawnMin) || D > SpawnMax) { continue; }
		if (!bInitial && FVector::DotProduct((P - Viewer).GetSafeNormal2D(), ViewDir.GetSafeNormal2D()) > 0.3f && D < 18000.f) { continue; }   // out of sight
		bool bFree = true;
		if (const TArray<int32>* On = CarsOnLane.Find(LaneId))
		{
			for (int32 j : *On) { if (FMath::Abs(Cars[j].S - S) < 1800.f) { bFree = false; break; } }
		}
		if (!bFree) { continue; }
		// Only models already in memory (the working set loads in the background).
		TArray<FName> Ready;
		for (const FName& M : WorkingSet) { if (M != Retiring && HeistVehicles::IsModelLoaded(M)) { Ready.Add(M); } }
		if (Ready.Num() == 0) { return; }
		if (SpawnCar(LaneId, S, Ready[FMath::RandRange(0, Ready.Num() - 1)]))
		{
			++Spawned;
			CarsOnLane.FindOrAdd(LaneId).Add(Cars.Num() - 1);
		}
	}
}

void UHeistTrafficSubsystem::UpdateWorkingSet(float Dt)
{
	// Every 75 s one model is swapped for another: traffic changes over time, memory stays flat.
	WorkingSetTimer += Dt;
	if (!Loading.IsNone() && HeistVehicles::IsModelLoaded(Loading))
	{
		WorkingSet.Add(Loading);
		Loading = NAME_None;
	}
	if (!Retiring.IsNone())
	{
		bool bUsed = false;
		for (const FHeistTrafficCar& C : Cars) { bUsed |= C.Model == Retiring; }
		if (!bUsed)
		{
			WorkingSet.Remove(Retiring);
			HeistVehicles::ReleaseModel(Retiring);
			Retiring = NAME_None;
		}
	}
	if (WorkingSetTimer > 75.f && Loading.IsNone() && Retiring.IsNone())
	{
		WorkingSetTimer = 0.f;
		Loading = PickModel();
		if (!Loading.IsNone())
		{
			HeistVehicles::RequestModel(Loading);
			Retiring = WorkingSet.Num() ? WorkingSet[0] : NAME_None;
		}
	}
}

void UHeistTrafficSubsystem::UpdateSignals(float Dt)
{
	SignalTimer += Dt;
	if (SignalTimer < 0.2f) { return; }
	SignalTimer = 0.f;
	for (const TWeakObjectPtr<AHeistTrafficSignal>& W : Signals)
	{
		AHeistTrafficSignal* S = W.Get();
		if (!S) { continue; }
		if (S->Node == INDEX_NONE) { S->Node = FindNode(S->GetActorLocation(), 3500.f); }
		const FVector2D D = S->GetApproachDir();
		S->ShowState(GetSignal(S->Node, FMath::Abs(D.X) > FMath::Abs(D.Y)));
	}
}

void UHeistTrafficSubsystem::UpdateParked(const FVector& Viewer, float Dt)
{
	ParkedTimer += Dt;
	if (ParkedTimer < 0.3f) { return; }
	ParkedTimer = 0.f;
	for (const TWeakObjectPtr<AHeistParkedCar>& W : Parked)
	{
		AHeistParkedCar* P = W.Get();
		if (!P || P->bTaken) { continue; }
		const float D = FVector::Dist(P->GetActorLocation(), Viewer);
		if (!P->Live.IsValid() && D < 2500.f)
		{
			// Close enough to touch: load the full car (in the background) and swap it in.
			if (HeistVehicles::IsModelLoaded(P->ModelId)) { P->SwapIn(); }
			else { HeistVehicles::RequestModel(P->ModelId); }
		}
		else if (P->Live.IsValid() && D > 4500.f)
		{
			P->SwapOut();
		}
	}
}

void UHeistTrafficSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_HeistTraffic);
	const double T0 = FPlatformTime::Seconds();
	ON_SCOPE_EXIT { DevTickMsAvg = FMath::Lerp(DevTickMsAvg, float((FPlatformTime::Seconds() - T0) * 1000.0), 0.05f); };
	UWorld* W = GetWorld();
	if (!W || W->IsPaused()) { return; }
	const float Dt = FMath::Min(DeltaTime, 0.1f);
	Time += Dt;
	++FrameCount;
	APlayerController* PC = W->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) { return; }
	const FVector Viewer = Pawn->GetActorLocation();
	FVector ViewDir = Pawn->GetActorForwardVector();
	if (PC->PlayerCameraManager) { ViewDir = PC->PlayerCameraManager->GetCameraRotation().Vector(); }

	UpdateWorkingSet(Dt);
	UpdateSignals(Dt);
	UpdateParked(Viewer, Dt);

	// Remove cars first (far away and out of sight, or lost), then index who is on which lane.
	for (int32 i = Cars.Num() - 1; i >= 0; --i)
	{
		FHeistTrafficCar& C = Cars[i];
		AHeistVehicle* V = C.Actor.Get();
		if (!V || !Lanes.IsValidIndex(C.Lane)) { if (V) { V->Destroy(); } Cars.RemoveAtSwap(i); continue; }
		if (!C.bHeld && FVector::Dist2D(V->GetActorLocation(), Viewer) > DespawnDist && !V->WasRecentlyRendered(1.f)) { Despawn(i); }
	}
	CarsOnLane.Reset();
	for (int32 i = 0; i < Cars.Num(); ++i) { CarsOnLane.FindOrAdd(Cars[i].Lane).Add(i); }
#if !UE_BUILD_SHIPPING
	for (const TPair<int32, TArray<int32>>& On : CarsOnLane)
	{
		for (int32 a : On.Value)
		{
			for (int32 b : On.Value)
			{
				if (a < b && FMath::Abs(Cars[a].S - Cars[b].S) < Cars[a].HalfLength + Cars[b].HalfLength - 30.f) { ++DevOverlaps; }
			}
			const FHeistTrafficLane& L = Lanes[Cars[a].Lane];
			if (!L.bConnector && Cars[a].Speed < 20.f && L.Length - Cars[a].S - Cars[a].HalfLength < 300.f && GetSignal(L.ToNode, L.bAlongX) == EHeistSignal::Red && (FrameCount % 30) == 0) { ++DevStopsAtRed; }
		}
	}
#endif
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		FHeistTrafficCar& C = Cars[i];
		AHeistVehicle* V = C.Actor.Get();
		if (!V) { continue; }
		const float D = FVector::Dist2D(V->GetActorLocation(), Viewer);
		if (C.bHeld)
		{
			// The player walked off without taking it: the driver shuts the door and drives on.
			C.HeldAway = D > 1200.f ? C.HeldAway + Dt : 0.f;
			if (C.HeldAway > 4.f) { C.bHeld = false; V->SetDoorTarget(V->DriverDoor(), 0.f); }
		}
		// Far cars move every third frame (with the time they missed).
		C.PendingDt += Dt;
		if (D > FarUpdate && ((FrameCount + C.Slot) % 3) != 0) { continue; }
		UpdateCar(C, C.PendingDt, Viewer, i);
		C.PendingDt = 0.f;
	}
	SpawnTimer += Dt;
	if (SpawnTimer > 0.5f)
	{
		SpawnTimer = 0.f;
		SpawnAround(Viewer, ViewDir, Cars.Num() == 0 && Time < 30.f);
	}
	// Forget loose cars that are gone.
	Loose.RemoveAll([](const TWeakObjectPtr<AHeistVehicle>& Wk) { return !Wk.IsValid(); });
}

// ------------------------------------------------------------------ signals

AHeistTrafficSignal::AHeistTrafficSignal()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetMobility(EComponentMobility::Static);
}

void AHeistTrafficSignal::BeginPlay()
{
	Super::BeginPlay();
	auto MID = [this](const TCHAR* Slot) -> UMaterialInstanceDynamic*
	{
		const int32 I = Mesh->GetMaterialIndex(Slot);
		return I != INDEX_NONE ? Mesh->CreateAndSetMaterialInstanceDynamic(I) : nullptr;
	};
	Red = MID(TEXT("Signal_Red"));
	Amber = MID(TEXT("Signal_Yellow"));
	Green = MID(TEXT("Signal_Green"));
	if (UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this)) { T->RegisterSignal(this); }
}

void AHeistTrafficSignal::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this)) { T->UnregisterSignal(this); }
	Super::EndPlay(Reason);
}

FVector2D AHeistTrafficSignal::GetApproachDir() const
{
	const FVector F = GetActorForwardVector();
	return FVector2D(F.X, F.Y).GetSafeNormal();
}

void AHeistTrafficSignal::ShowState(EHeistSignal State)
{
	if (State == Shown) { return; }
	Shown = State;
	// Lit lamps glow; dark ones keep a faint tint so the lens still reads in daylight.
	if (Red) { Red->SetScalarParameterValue(TEXT("Intensity"), State == EHeistSignal::Red ? 400.f : 3.f); }
	if (Amber) { Amber->SetScalarParameterValue(TEXT("Intensity"), State == EHeistSignal::Yellow ? 300.f : 3.f); }
	if (Green) { Green->SetScalarParameterValue(TEXT("Intensity"), State == EHeistSignal::Green ? 300.f : 3.f); }
}

// ------------------------------------------------------------------ parked cars

AHeistParkedCar::AHeistParkedCar()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetBoxExtent(FVector(230.f, 90.f, 60.f));
	Box->SetCanEverAffectNavigation(false);
	RootComponent = Box;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Box);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->bCastDistanceFieldIndirectShadow = false;
	Mesh->bAffectDistanceFieldLighting = false;
	Mesh->LDMaxDrawDistance = 15000.f;
}

void AHeistParkedCar::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplySpec();
}

void AHeistParkedCar::ApplySpec()
{
	// The actor origin is the box centre; the mesh (car frame) sits on the ground below it.
	if (const FHeistVehicleSpec* S = HeistVehicles::Find(ModelId))
	{
		const float Bottom = S->Ride + 4.f;
		const float HalfZ = (S->Height - Bottom) * 0.5f;
		Box->SetBoxExtent(FVector(S->Length * 0.5f - 4.f, S->Width * 0.5f - 4.f, HalfZ));
		Mesh->SetRelativeLocation(FVector(0.f, 0.f, -(Bottom + HalfZ)));
	}
}

void AHeistParkedCar::BeginPlay()
{
	Super::BeginPlay();
	ApplySpec();
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("HeistNoParked"))) { SetActorHiddenInGame(true); SetActorEnableCollision(false); return; }
#endif
	if (const FHeistVehicleSpec* S = HeistVehicles::Find(ModelId))
	{
		const int32 Slot = Mesh->GetMaterialIndex(TEXT("Car_Paint"));
		if (Slot != INDEX_NONE && S->Paints.IsValidIndex(PaintIndex))
		{
			if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(Slot))
			{
				const FLinearColor C = S->Paints[PaintIndex];
				MID->SetVectorParameterValue(TEXT("Tint"), C);
				MID->SetScalarParameterValue(TEXT("Metallic"), C.GetLuminance() > 0.7f || C.GetLuminance() < 0.025f ? 0.05f : 0.45f);
			}
		}
	}
	if (UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this)) { T->RegisterParked(this); }
}

void AHeistParkedCar::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this)) { T->UnregisterParked(this); }
	if (AHeistVehicle* V = Live.Get(); V && !bTaken) { V->Destroy(); }
	Super::EndPlay(Reason);
}

void AHeistParkedCar::SwapIn()
{
	if (Live.IsValid()) { return; }
	const FTransform Xf = GetActorTransform();
	AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!V) { return; }
	V->ModelId = ModelId;
	V->PaintIndex = PaintIndex;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	V->FinishSpawning(Xf);
	Live = V;
	LiveStart = Xf;
}

void AHeistParkedCar::SwapOut()
{
	AHeistVehicle* V = Live.Get();
	if (!V) { return; }
	// Moved, entered or left with a door open: it is not "parked here" any more.
	const bool bTouched = FVector::Dist(V->GetActorLocation(), LiveStart.GetLocation()) > 50.f || V->GetSeat() == EHeistSeat::Player || V->GetPlayerDriver() != nullptr;
	bool bDoorOpen = false;
	for (int32 i = 0; i < V->NumDoors(); ++i) { bDoorOpen |= V->GetDoorOpen(i) > 0.01f; }
	if (bTouched || bDoorOpen)
	{
		bTaken = true;
		return;
	}
	V->Destroy();
	Live = nullptr;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
}
