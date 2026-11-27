#include "HeistMap.h"

#include "EngineUtils.h"

AHeistMapData::AHeistMapData()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetHidden(true);
}

AHeistMapData* AHeistMapData::Get(const UWorld* World)
{
	if (!World) { return nullptr; }
	TActorIterator<AHeistMapData> It(const_cast<UWorld*>(World));
	return It ? *It : nullptr;
}

const FHeistMapPoint* AHeistMapData::FindPoint(FName Id) const
{
	return Points.FindByPredicate([Id](const FHeistMapPoint& P) { return P.Id == Id; });
}

bool AHeistMapData::Snap(const FVector2D& P, FVector2D& OutPoint, int32& OutStreet) const
{
	float Best = TNumericLimits<float>::Max();
	OutStreet = INDEX_NONE;
	for (int32 i = 0; i < Streets.Num(); ++i)
	{
		const FHeistMapStreet& S = Streets[i];
		const FVector2D Q = S.bAlongX ? FVector2D(FMath::Clamp(P.X, S.Lo, S.Hi), S.C) : FVector2D(S.C, FMath::Clamp(P.Y, S.Lo, S.Hi));
		const float D = FVector2D::DistSquared(P, Q);
		if (D < Best) { Best = D; OutPoint = Q; OutStreet = i; }
	}
	return OutStreet != INDEX_NONE;
}

TArray<FVector2D> AHeistMapData::Route(const FVector2D& From, const FVector2D& To) const
{
	TArray<FVector2D> Out;
	FVector2D A, B;
	int32 SA, SB;
	if (!Snap(From, A, SA) || !Snap(To, B, SB)) { return { From, To }; }

	// Nodes: every crossing of two streets, plus the two snapped ends. Edges: neighbours along a street.
	TArray<FVector2D> Nodes;
	TArray<TArray<int32>> OnStreet;
	OnStreet.SetNum(Streets.Num());
	for (int32 i = 0; i < Streets.Num(); ++i)
	{
		for (int32 j = i + 1; j < Streets.Num(); ++j)
		{
			const FHeistMapStreet& S = Streets[i];
			const FHeistMapStreet& T = Streets[j];
			if (S.bAlongX == T.bAlongX) { continue; }
			const FHeistMapStreet& EW = S.bAlongX ? S : T;
			const FHeistMapStreet& NS = S.bAlongX ? T : S;
			if (NS.C < EW.Lo || NS.C > EW.Hi || EW.C < NS.Lo || EW.C > NS.Hi) { continue; }
			const int32 N = Nodes.Add(FVector2D(NS.C, EW.C));
			OnStreet[i].Add(N);
			OnStreet[j].Add(N);
		}
	}
	const int32 NA = Nodes.Add(A);
	OnStreet[SA].Add(NA);
	const int32 NB = Nodes.Add(B);
	OnStreet[SB].Add(NB);

	TArray<TArray<TPair<int32, float>>> Adj;
	Adj.SetNum(Nodes.Num());
	for (int32 i = 0; i < Streets.Num(); ++i)
	{
		TArray<int32>& L = OnStreet[i];
		const bool bX = Streets[i].bAlongX;
		L.Sort([&Nodes, bX](int32 X, int32 Y) { return bX ? Nodes[X].X < Nodes[Y].X : Nodes[X].Y < Nodes[Y].Y; });
		for (int32 k = 0; k + 1 < L.Num(); ++k)
		{
			const float D = FVector2D::Distance(Nodes[L[k]], Nodes[L[k + 1]]);
			Adj[L[k]].Add({ L[k + 1], D });
			Adj[L[k + 1]].Add({ L[k], D });
		}
	}
	// Dijkstra (a few hundred nodes at most).
	TArray<float> Dist;
	Dist.Init(TNumericLimits<float>::Max(), Nodes.Num());
	TArray<int32> Prev;
	Prev.Init(INDEX_NONE, Nodes.Num());
	TArray<bool> Done;
	Done.Init(false, Nodes.Num());
	Dist[NA] = 0.f;
	for (int32 Iter = 0; Iter < Nodes.Num(); ++Iter)
	{
		int32 U = INDEX_NONE;
		for (int32 i = 0; i < Nodes.Num(); ++i) { if (!Done[i] && (U == INDEX_NONE || Dist[i] < Dist[U])) { U = i; } }
		if (U == INDEX_NONE || Dist[U] == TNumericLimits<float>::Max() || U == NB) { break; }
		Done[U] = true;
		for (const TPair<int32, float>& E : Adj[U])
		{
			if (Dist[U] + E.Value < Dist[E.Key]) { Dist[E.Key] = Dist[U] + E.Value; Prev[E.Key] = U; }
		}
	}
	if (Prev[NB] == INDEX_NONE && NA != NB) { return { From, To }; }
	TArray<FVector2D> Back;
	for (int32 N = NB; N != INDEX_NONE; N = Prev[N]) { Back.Add(Nodes[N]); }
	Out.Add(From);
	for (int32 i = Back.Num() - 1; i >= 0; --i) { Out.Add(Back[i]); }
	Out.Add(To);
	return Out;
}
