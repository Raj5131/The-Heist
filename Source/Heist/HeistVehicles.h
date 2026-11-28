#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "HeistInteractable.h"
#include "HeistVehicles.generated.h"

class AHeistPlayerCharacter;
class UAnimSequence;
class UBoxComponent;
class UCameraComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class USpringArmComponent;
class UStaticMesh;
class UStaticMeshComponent;

UENUM()
enum class EHeistDrive : uint8 { FWD, RWD, AWD };

UENUM()
enum class EHeistDoorStyle : uint8 { Conventional, Scissor, Dihedral };

/** One door of a model (Unreal units, car frame: +X forward, +Y right, Z up, origin on the ground). */
struct FHeistVehicleDoorSpec
{
	FName Name;             // FL, FR, RL, RR
	FVector Hinge;          // pivot of the door mesh
	FVector Axis;           // rotation axis (car frame)
	float OpenAngle;        // degrees about Axis when fully open
	EHeistDoorStyle Style;
	bool bFront;
	FVector Handle;         // where the hand goes (prompt point)
};

/** A model of the vehicle collection (generated from Tools/Vehicles/VehicleCatalog.py). */
struct FHeistVehicleSpec
{
	FName Id;
	FString Make, Model, Class;
	float Length, Width, Height, Wheelbase, WheelRadius, Ride;   // cm
	int32 Mass, PowerKW, TopSpeedKmh;
	EHeistDrive Drive;
	bool bElectric, bOpenTop;
	TArray<FLinearColor> Paints;
	TArray<FVector> Wheels;          // FL, FR, RL, RR hub centres
	TArray<FHeistVehicleDoorSpec> Doors;
	FVector Seat;                    // driver's hip point
	FVector Steer;                   // steering wheel hub

	FString DisplayName() const { return Make + TEXT(" ") + Model; }
	bool IsSuper() const { return Class.Contains(TEXT("Supercar")) || Class.Contains(TEXT("Hypercar")); }
	bool IsTruck() const { return Class.Contains(TEXT("Pickup")) || Class.Contains(TEXT("SUV")) || Class.Contains(TEXT("Off-road")) || Class.Contains(TEXT("Crossover")); }
	/** Low cars seat their driver reclined (the "low" sitting pose). */
	bool IsLow() const { return Height < 130.f; }
};

namespace HeistVehicles
{
	HEIST_API const TArray<FHeistVehicleSpec>& All();
	HEIST_API const FHeistVehicleSpec* Find(FName Id);
	/** The model's meshes (body, wheel, steering wheel, doors by name), loaded once and cached. */
	struct FMeshes { UStaticMesh* Body = nullptr; UStaticMesh* Wheel = nullptr; UStaticMesh* Steer = nullptr; UStaticMesh* Merged = nullptr; TMap<FName, UStaticMesh*> Doors; };
	HEIST_API const FMeshes& Meshes(FName Id);

	/** Seated hip (pelvis) position of the mannequin in component space, per pose (from the animation tool). */
	inline FVector SitPelvis(bool bLow) { return bLow ? FVector(0.f, -5.7f, 39.9f) : FVector(0.f, -3.7f, 45.9f); }
	/**
	 * Where the get-out clip puts the feet, from the seated mesh origin (component space: +X the door
	 * side, +Y forward, Z down to the road). The clip carries the whole movement; the game only adds the
	 * few centimetres by which a given car differs (Tools/Anims/BuildMannequinAnims.py, EXIT_END).
	 */
	inline FVector ExitClipEnd(bool bLow) { return bLow ? FVector(111.f, 2.f, -40.f) : FVector(104.f, 2.f, -51.f); }
	constexpr float ExitClipTurn = -10.f;     // yaw at the door: start of the get-in clip, end of the get-out clip (ENTER_TURN)
	constexpr float ExitSeconds = 2.2f;
	inline const TCHAR* ExitClip(bool bLow) { return bLow ? TEXT("A_Heist_CarExitLow") : TEXT("A_Heist_CarExit"); }
	inline const TCHAR* EnterClip(bool bLow) { return bLow ? TEXT("A_Heist_CarEnterLow") : TEXT("A_Heist_CarEnter"); }
	HEIST_API UAnimSequence* Anim(const TCHAR* Name);

	// Model streaming: traffic keeps a working set of models in memory and swaps them over time.
	/** Starts loading a model's meshes in the background (no hitch); Meshes() is instant once loaded. */
	HEIST_API void RequestModel(FName Id);
	HEIST_API bool IsModelLoaded(FName Id);
	/** Lets the model's meshes go (they stay while any car still uses them). */
	HEIST_API void ReleaseModel(FName Id);
}

/** Who is in the driver's seat. */
enum class EHeistSeat : uint8 { Empty, Npc, Player };

/**
 * A car of the collection, assembled from its catalog entry: body, doors on their hinges, four
 * wheels, the steering wheel and a collision box. Paint and the brake lights are per-car dynamic
 * materials.
 *
 * On foot the car is something to use: each door can be opened and closed, a driver can be pulled
 * out, and the player can get in (E). Driven by the player it is a raycast-suspension vehicle on a
 * simulated box: four springs, tyre grip with a friction circle, power-limited drive, brakes,
 * handbrake, speed-sensitive steering. Parked it does not simulate or tick at all.
 */
UCLASS()
class HEIST_API AHeistVehicle : public APawn, public IHeistInteractable
{
	GENERATED_BODY()

public:
	AHeistVehicle();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;

	// IHeistInteractable: the nearest door to the player.
	virtual FText GetInteractPrompt(const AHeistPlayerController* PC) const override;
	virtual bool CanInteract(const AHeistPlayerController* PC) const override;
	virtual void Interact(AHeistPlayerController* PC) override;
	virtual FVector GetInteractLocation() const override;

	const FHeistVehicleSpec* GetSpec() const { return Spec; }
	FName GetModelId() const { return ModelId; }

	// Doors
	void SetDoorTarget(int32 Door, float Open01);
	float GetDoorOpen(int32 Door) const { return DoorStates.IsValidIndex(Door) ? DoorStates[Door].Open : 0.f; }
	bool IsDoorOpen(int32 Door) const { return DoorStates.IsValidIndex(Door) && DoorStates[Door].Target > 0.5f; }
	int32 NumDoors() const { return DoorStates.Num(); }
	int32 DriverDoor() const;
	/** Door whose handle is closest to a point (INDEX_NONE without doors). */
	int32 NearestDoor(const FVector& Where) const;
	FVector DoorHandleWorld(int32 Door) const;

	void SetBrakeLights(bool bOn);
	void SetPaint(const FLinearColor& Color);

	// Occupants
	EHeistSeat GetSeat() const { return Seat; }
	/** Puts a seated driver in (traffic) or takes them away (no animation). */
	void SetNpcDriver(bool bOn, const FLinearColor& Tint = FLinearColor(0.2f, 0.25f, 0.3f));
	/** Which person is at the wheel (HeistPeople id). */
	FName NpcBody;
	/** Where a person's feet go to stand outside the driver's door (world), facing away from the car. */
	FTransform GetDoorStandTransform() const;
	/** Level direction out of the driver's door, away from the car (the stand transform faces along the car). */
	FVector GetDoorOutward() const;
	/** World transform of the mannequin's mesh origin while seated (the seated clip puts the hips on the seat). */
	FTransform GetSeatedMeshTransform() const;
	/** Mesh origin along the get-out path, T 0 (seated) .. 1 (standing by the door). Reverse for getting in. */
	FTransform GetExitPathMeshTransform(float T) const;
	/** Mesh transform of someone standing at the door, turned as the get-out clip ends (start of getting in). */
	FTransform GetDoorStandMeshTransform() const;
	/** Player in / out (called by the character when its getting-in / getting-out moves finish or start). */
	void OnPlayerSeated(AHeistPlayerCharacter* Driver);
	void OnPlayerLeft();
	AHeistPlayerCharacter* GetPlayerDriver() const { return PlayerDriver.Get(); }

	// Driving
	void SetDriveInput(float InThrottle, float InSteer, bool bInHandbrake);
	float GetSpeedKmh() const;
	float GetForwardSpeed() const;          // cm/s, signed
	/** True when nothing moves and no one is at the wheel: physics and tick can go to sleep. */
	bool IsAtRest() const;

	// Traffic: moved kinematically by UHeistTrafficSubsystem (no tick, no physics) until released.
	void SetInTraffic(bool bOn);
	bool IsInTraffic() const { return bInTraffic; }
	/** Places the car on its lane; bDetail also turns the wheels and the steering wheel. */
	void SetTrafficPose(const FVector& BoxCentre, const FRotator& Rotation, float Speed, float SteerDeg, bool bBrake, bool bDetail, float Dt);
	/** Far away: one merged mesh (8 draws) instead of body, doors, wheels and steering wheel (~38). */
	void SetFarLOD(bool bFar);
	/** Starts simulating (a bump from the player's car, or released on a slope). */
	void WakePhysics() { StartSimulating(); UpdateTickNeed(); }
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

	UPROPERTY(EditAnywhere, Category = "Heist") FName ModelId = TEXT("CorvanAvera");
	UPROPERTY(EditAnywhere, Category = "Heist") int32 PaintIndex = -1;

	UPROPERTY(VisibleAnywhere) UBoxComponent* Box;
	UPROPERTY(VisibleAnywhere) USceneComponent* Visual;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Body;
	UPROPERTY(VisibleAnywhere) USpringArmComponent* CameraBoom;
	UPROPERTY(VisibleAnywhere) UCameraComponent* Camera;
	UPROPERTY(Transient) TArray<UStaticMeshComponent*> Wheels;
	UPROPERTY(Transient) TArray<UStaticMeshComponent*> DoorMeshes;
	UPROPERTY(Transient) UStaticMeshComponent* SteeringWheel = nullptr;
	UPROPERTY(Transient) USkeletalMeshComponent* NpcDriverMesh = nullptr;
	UPROPERTY(Transient) UStaticMeshComponent* FarProxy = nullptr;

#if !UE_BUILD_SHIPPING
	/** Dev checks: wheel contact count and the last frame's suspension compression (0..1). */
	int32 DevWheelsOnGround() const;
#endif

protected:
	void Build();
	void ApplyDoor(int32 Door);
	void UpdateTickNeed();
	void UpdateDriving(float Dt);
	void UpdateWheelVisuals(float Dt);
	int32 WheelsGrounded() const;
	void StartSimulating();
	void StopSimulating();
	void PullDriverOut(AHeistPlayerController* PC);

	const FHeistVehicleSpec* Spec = nullptr;
	FName BuiltModel;
	struct FDoorState { float Open = 0.f; float Target = 0.f; float AutoCloseTime = 0.f; };
	TArray<FDoorState> DoorStates;
	UPROPERTY(Transient) UMaterialInstanceDynamic* PaintMID = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* BrakeMID = nullptr;
	FLinearColor PaintColor = FLinearColor::White;
	bool bBrakeLit = false;

	EHeistSeat Seat = EHeistSeat::Empty;
	TWeakObjectPtr<AHeistPlayerCharacter> PlayerDriver;
	FLinearColor NpcTint = FLinearColor(0.2f, 0.25f, 0.3f);

	// Driving state
	float Throttle = 0.f;       // -1 (reverse / brake) .. 1
	float SteerInput = 0.f;     // -1 left .. 1 right
	bool bHandbrake = false;
	float SteerAngle = 0.f;     // degrees, smoothed
	float DriftTime = 0.f;      // seconds of drift handling left (handbrake pulled at speed)
	bool bSimulating = false;
	float RestTime = 0.f;
	float UpsideDownTime = 0.f;
	struct FWheelState { float Compression = 0.f; float LastCompression = 0.f; bool bGrounded = false; float Spin = 0.f; float VisualDrop = 0.f; };
	TArray<FWheelState> WheelStates;
	float SuspensionTravel = 18.f;
	bool bInTraffic = false;
	bool bFarLOD = false;
	float TrafficSpeed = 0.f;
};
