#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "HeistCrowd.generated.h"

class UHeistCrowdAnimInstance;
class USkeletalMeshComponent;

/** One person on the pavement: just a body and its animation (the crowd subsystem moves it). */
UCLASS(NotPlaceable, Transient)
class HEIST_API AHeistPedestrian : public AActor
{
	GENERATED_BODY()
public:
	AHeistPedestrian();
	void Dress(FName PersonId, float Phase);
	UHeistCrowdAnimInstance* GetAnim() const;
	USkeletalMeshComponent* GetBody() const { return Body; }
	FName GetPerson() const { return Person; }
	bool IsFemale() const { return bFemale; }

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;
	FName Person;
	bool bFemale = false;
};

/** A walker's place on the sidewalk network and what they are doing. */
struct FHeistWalker
{
	TWeakObjectPtr<AHeistPedestrian> Actor;
	enum class EAct : uint8 { Walk, Pause, WaitToCross, Cross, TurnBack, Flee };
	EAct Act = EAct::Walk;
	int32 Road = INDEX_NONE;      // the street whose sidewalk they are on
	int8 Side = 1;                // which side of it (+1: the higher coordinate)
	int8 Dir = 1;                 // walking toward the higher (+1) or lower (-1) coordinate along it
	float S = 0.f;                // position along the street (cm, world X or Y)
	float Lateral = 0.f;          // across the sidewalk from its centre line (cm)
	float LateralGoal = 0.f;
	float Cruise = 140.f;         // their own walking speed
	float Speed = 0.f;
	float Yaw = 0.f;
	float Z = 0.f;
	float ZTimer = 0.f;
	float ActTime = 0.f;          // time in the current act
	float ActLength = 0.f;
	float NextPause = 20.f;       // walking time until they next stop for a moment
	float TurnFrom = 0.f, TurnBy = 0.f;
	float CrossTo = 0.f;          // S at the far kerb when crossing
	int32 Node = INDEX_NONE;      // the corner they are heading for
	uint32 Slot = 0;              // spreads far updates over frames
	float PendingDt = 0.f;
	bool bShadow = true;
};

/**
 * Pedestrians on Port Alamar's sidewalks: the 18 crowd bodies (HeistPeople) walk the pavements of the
 * street grid that traffic uses, keep right, wait at corners and cross with the lights, pause to look
 * around, turn back now and then, step out of Eli's way and scatter from a car coming at them.
 *
 * Cost: walkers are moved by this one tick (no per-actor tick, no character movement, no collision);
 * their animation is a native instance (HeistPeople.h) with update-rate optimisation, no pose update
 * off screen, LODs from 7k to 0.7k triangles, shadows only within 35 m; beyond 60 m they move every
 * third frame; they are spawned out of sight 35-100 m away and recycled beyond 120 m.
 * Cap: 36 on the LOW preset, 56 on HIGH (-HeistPeds=N overrides, -HeistNoPeds turns them off).
 */
UCLASS()
class HEIST_API UHeistCrowdSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual ETickableTickType GetTickableTickType() const override { return ETickableTickType::Conditional; }
	virtual bool IsTickable() const override { return bActive; }
	static UHeistCrowdSubsystem* Get(const UObject* Context);

	int32 NumWalkers() const { return Walkers.Num(); }
	int32 MaxWalkers() const { return Cap; }
	const TArray<FHeistWalker>& GetWalkers() const { return Walkers; }
	/** Dev: puts walkers on the sidewalks around a point now (for the automated check). */
	void DevPopulateNear(const FVector& Where, int32 Count);
	float DevTickMsAvg = 0.f;
	int32 DevCrossings = 0, DevPauses = 0, DevTurnBacks = 0, DevDodges = 0, DevFlees = 0;

private:
	bool BuildLines();
	FVector WorldAt(const FHeistWalker& W) const;
	float Across(const FHeistWalker& W) const;
	bool Spawn(const FVector& Viewer, const FVector& ViewDir, bool bAnywhere, const FVector* Near = nullptr);
	void Recycle(int32 Index);
	void UpdateWalker(FHeistWalker& W, float Dt, const FVector& Player, const FVector& PlayerVel, bool bNear);
	void ArriveAtCorner(FHeistWalker& W);
	int32 NextNode(const FHeistWalker& W) const;
	float SidewalkOffset(int32 Road) const;
	AHeistPedestrian* TakeActor();

	bool bActive = false;
	bool bLinesBuilt = false;
	int32 Cap = 36;
	float SpawnTimer = 0.f;
	uint32 Frame = 0;
	FRandomStream Rng;
	TArray<FHeistWalker> Walkers;
	TArray<int32> Lines;                     // streets with sidewalks (ground level)
	TArray<TArray<int32>> RoadNodes;         // per road: node indices sorted along it
	UPROPERTY(Transient) TArray<TObjectPtr<AHeistPedestrian>> Pool;     // hidden, ready to reuse
	UPROPERTY(Transient) TArray<TObjectPtr<AHeistPedestrian>> Owned;
};
