#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "HeistTraffic.generated.h"

class AHeistVehicle;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

/** What a signal shows to one approach. */
enum class EHeistSignal : uint8 { Green, Yellow, Red, None };

/** A drivable path: a lane between two intersections, or a turn/straight path through one. */
struct FHeistTrafficLane
{
	TArray<FVector> Points;
	TArray<float> Cum;            // distance along at each point
	float Length = 0.f;
	int32 Road = INDEX_NONE;
	int32 FromNode = INDEX_NONE;
	int32 ToNode = INDEX_NONE;    // street lanes stop at this node's stop line
	bool bConnector = false;
	int32 Turn = 0;               // connectors: -1 left, 0 straight, 1 right
	bool bAlongX = true;          // travel axis (signal group)
	FVector2D Dir = FVector2D(1, 0);          // travel direction at the end
	FVector2D StartDir = FVector2D(1, 0);     // travel direction at the start
	bool bYield = false;          // merges: give way to the lane it joins
	int32 LaneIndex = 0;          // 0 = innermost (left) lane
	int32 NumLanes = 1;
	float SpeedLimit = 1100.f;    // cm/s
	TArray<int32> Next;           // street lane -> connectors; connector -> the street lane it joins

	FVector At(float S, FVector* OutTangent = nullptr) const;
};

struct FHeistTrafficNode
{
	FVector Center = FVector::ZeroVector;
	FVector2D Half = FVector2D(600, 600);   // box half-size (cm) along X and Y
	bool bSignal = false;
	float Offset = 0.f;                     // signal timing offset (green waves)
	int32 RoadX = INDEX_NONE, RoadY = INDEX_NONE;
};

struct FHeistTrafficRoad
{
	bool bAlongX = true;
	float C = 0.f, Lo = 0.f, Hi = 0.f, Width = 1200.f, Median = 0.f, Z = 0.f;
	int32 Lanes = 1;
	bool bParking = false, bSignal = false;
	float SpeedLimit = 1100.f;
	FString Name;
};

/** One car the traffic system drives (kinematically: no physics until something hits it). */
struct FHeistTrafficCar
{
	TWeakObjectPtr<AHeistVehicle> Actor;
	FName Model;
	int32 Lane = INDEX_NONE;
	float S = 0.f;                // cm along the lane
	float Speed = 0.f;            // cm/s
	float DesiredFactor = 1.f;    // drivers differ a little
	float HalfLength = 230.f;
	float MaxAccel = 180.f;       // cm/s^2
	int32 NextLane = INDEX_NONE;  // chosen connector (or street lane after a connector)
	float StopWait = 0.f;         // time stopped at a stop sign
	float ArrivedAt = -1.f;       // arrival time at an all-way stop
	bool bHeld = false;           // the player is at its door
	float HeldAway = 0.f;
	float Accel = 0.f;
	float Steer = 0.f;
	uint32 Slot = 0;              // spreads far-car updates over frames
	float PendingDt = 0.f;
};

/**
 * Port Alamar's traffic: a lane network built from HeistTrafficNet.inl (streets, intersections,
 * turn paths, stop lines), two-phase signals with yellow and all-red at signalled intersections and
 * all-way stops elsewhere, and a capped number of cars kept in a ring around the player.
 *
 * Cars follow lanes with the Intelligent Driver Model (keep a safe gap, slow for the car ahead, stop at
 * red lights and stop lines, give way when turning left, never block the box), pick turns at random,
 * and stop for Eli or his car in their path. Performance: cars are kinematic actors moved by this
 * one tick (no per-car tick, no physics); cars beyond 120 m are updated every third frame; cars are
 * spawned out of sight 90-220 m away and removed beyond 260 m, never more than the cap; only a
 * rotating working set of vehicle models is loaded (asynchronously). A car becomes a normal physics
 * car when the player hits it or pulls its driver out.
 */
UCLASS()
class HEIST_API UHeistTrafficSubsystem : public UTickableWorldSubsystem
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

	static UHeistTrafficSubsystem* Get(const UObject* Context);

	EHeistSignal GetSignal(int32 Node, bool bAlongX) const;
	/** Seconds of green left for traffic along that axis (0 if not green or no signal). */
	float GreenLeft(int32 Node, bool bAlongX) const;
	const TArray<FHeistTrafficRoad>& GetRoads() const { return Roads; }
	const TArray<FHeistTrafficNode>& GetNodes() const { return Nodes; }
	bool IsActive() const { return bActive; }
	int32 FindNode(const FVector& Where, float MaxDistance) const;
	bool IsTrafficCar(const AHeistVehicle* V) const;
	/** The player is at this car's door: it stays put (and the cars behind queue up). */
	void HoldCar(AHeistVehicle* V, bool bHold);
	/** The car leaves the traffic system (driver pulled out, or wrecked): it is just a car now. */
	void ReleaseCar(AHeistVehicle* V);
	/** Hit by the player's car: it turns into a physics car with its driver still in it. */
	void BumpCar(AHeistVehicle* V);

	void RegisterSignal(class AHeistTrafficSignal* S);
	void UnregisterSignal(class AHeistTrafficSignal* S);
	void RegisterParked(class AHeistParkedCar* P);
	void UnregisterParked(class AHeistParkedCar* P);

	int32 NumCars() const { return Cars.Num(); }
	int32 NumLanes() const { return Lanes.Num(); }
	int32 NumNodes() const { return Nodes.Num(); }
	int32 MaxCars() const { return CarCap; }
	const TArray<FHeistTrafficCar>& GetCars() const { return Cars; }
	const TArray<FHeistTrafficLane>& GetLanes() const { return Lanes; }
	// Dev measurements (logged by the automated check).
	int32 DevRedRuns = 0;          // cars that entered a box on red
	int32 DevOverlaps = 0;         // frames where two cars on one lane overlapped
	int32 DevStopsAtRed = 0;       // cars held at a red light (sampled)
	float DevTickMsAvg = 0.f;
	/** Loaded models traffic may spawn now. */
	const TArray<FName>& GetWorkingSet() const { return WorkingSet; }

	/** Signal timing (s). */
	static constexpr float Green = 13.f;
	static constexpr float Yellow = 3.f;
	static constexpr float AllRed = 1.5f;

private:
	void BuildNetwork();
	int32 AddLane(FHeistTrafficLane&& L);
	void UpdateCar(FHeistTrafficCar& C, float Dt, const FVector& Viewer, int32 Index);
	int32 ChooseNext(const FHeistTrafficCar& C, int32 Lane) const;
	bool MustStopAtEnd(FHeistTrafficCar& C, float Dt);
	bool NodeBoxBusy(int32 Node, int32 IgnoreCar) const;
	bool OncomingTraffic(const FHeistTrafficLane& Approach) const;
	float LeaderGap(const FHeistTrafficCar& C, float& OutLeaderSpeed) const;
	void SpawnAround(const FVector& Viewer, const FVector& ViewDir, bool bInitial);
	AHeistVehicle* SpawnCar(int32 Lane, float S, FName Model);
	void Despawn(int32 Index);
	void UpdateWorkingSet(float Dt);
	void UpdateSignals(float Dt);
	void UpdateParked(const FVector& Viewer, float Dt);
	FName PickModel() const;

	bool bActive = false;
	TArray<FHeistTrafficRoad> Roads;
	TArray<FHeistTrafficNode> Nodes;
	TArray<FHeistTrafficLane> Lanes;
	TArray<int32> StreetLanes;                // lanes cars can spawn on
	TArray<FHeistTrafficCar> Cars;
	TMap<int32, TArray<int32>> CarsOnLane;     // lane -> car indices (rebuilt every frame)
	TArray<TWeakObjectPtr<AHeistVehicle>> Loose;   // cars not in traffic but in the road (stolen, wrecked)
	TArray<TWeakObjectPtr<class AHeistTrafficSignal>> Signals;
	TArray<TWeakObjectPtr<class AHeistParkedCar>> Parked;
	TArray<FName> WorkingSet;
	FName Loading;
	FName Retiring;
	float WorkingSetTimer = 0.f;
	float SignalTimer = 0.f;
	float ParkedTimer = 0.f;
	float SpawnTimer = 0.f;
	int32 CarCap = 26;
	uint32 FrameCount = 0;
	float Time = 0.f;
};

/** A traffic signal head assembly on a mast arm: shows the phase of its intersection to one approach. */
UCLASS()
class HEIST_API AHeistTrafficSignal : public AActor
{
	GENERATED_BODY()

public:
	AHeistTrafficSignal();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void ShowState(EHeistSignal State);
	/** Which way the cars this signal faces are travelling (world, from the actor's facing). */
	FVector2D GetApproachDir() const;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;
	int32 Node = INDEX_NONE;

private:
	UPROPERTY(Transient) UMaterialInstanceDynamic* Red = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* Amber = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* Green = nullptr;
	EHeistSignal Shown = EHeistSignal::None;
};

/**
 * A parked car of the collection as one cheap actor (a merged mesh, its own paint, a collision box).
 * When the player comes close it is swapped for a full AHeistVehicle (doors, getting in, driving);
 * if the player walks away without touching it, it swaps back.
 */
UCLASS()
class HEIST_API AHeistParkedCar : public AActor
{
	GENERATED_BODY()

public:
	AHeistParkedCar();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(EditAnywhere, Category = "Heist") FName ModelId = TEXT("CorvanAvera");
	UPROPERTY(EditAnywhere, Category = "Heist") int32 PaintIndex = 0;
	UPROPERTY(VisibleAnywhere) UBoxComponent* Box;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;

	/** Full car standing in for this one (while the player is near), or one that was taken. */
	TWeakObjectPtr<AHeistVehicle> Live;
	FTransform LiveStart;
	bool bTaken = false;
	void SwapIn();
	void SwapOut();

private:
	void ApplySpec();
};
