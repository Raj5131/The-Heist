#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "HeistInteractable.h"
#include "HeistVehicles.generated.h"

class UBoxComponent;
class UMaterialInstanceDynamic;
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
	bool IsSuper() const { return Class.Contains(TEXT("car")) && (Class.Contains(TEXT("Super")) || Class.Contains(TEXT("Hyper"))); }
};

namespace HeistVehicles
{
	HEIST_API const TArray<FHeistVehicleSpec>& All();
	HEIST_API const FHeistVehicleSpec* Find(FName Id);
	/** The model's meshes (body, wheel, steering wheel, doors by name), loaded once and cached. */
	struct FMeshes { UStaticMesh* Body = nullptr; UStaticMesh* Wheel = nullptr; UStaticMesh* Steer = nullptr; TMap<FName, UStaticMesh*> Doors; };
	HEIST_API const FMeshes& Meshes(FName Id);
}

/**
 * A car of the collection, assembled from its catalog entry: body, doors on their hinges, four
 * wheels, the steering wheel and a collision box. Paint and the brake lights are per-car dynamic
 * materials. Ticks only while something on it moves (a door swinging, being driven).
 */
UCLASS()
class HEIST_API AHeistVehicle : public APawn, public IHeistInteractable
{
	GENERATED_BODY()

public:
	AHeistVehicle();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// IHeistInteractable (door use, entering) is completed in the driving stage.
	virtual FText GetInteractPrompt(const AHeistPlayerController* PC) const override;
	virtual void Interact(AHeistPlayerController* PC) override;
	virtual FVector GetInteractLocation() const override;

	/** Builds the car for a model (and paint index; -1 picks one from the model's palette). */
	void SetModel(FName InModelId, int32 InPaint = -1);
	const FHeistVehicleSpec* GetSpec() const { return Spec; }
	FName GetModelId() const { return ModelId; }

	/** Opens (1) or closes (0) a door; it swings there over ~0.6 s. */
	void SetDoorTarget(int32 Door, float Open01);
	float GetDoorOpen(int32 Door) const { return DoorStates.IsValidIndex(Door) ? DoorStates[Door].Open : 0.f; }
	int32 NumDoors() const { return DoorStates.Num(); }
	void SetBrakeLights(bool bOn);
	void SetPaint(const FLinearColor& Color);

	UPROPERTY(EditAnywhere, Category = "Heist") FName ModelId = TEXT("CorvanAvera");
	UPROPERTY(EditAnywhere, Category = "Heist") int32 PaintIndex = -1;

	UPROPERTY(VisibleAnywhere) UBoxComponent* Box;
	UPROPERTY(VisibleAnywhere) USceneComponent* Visual;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Body;
	UPROPERTY(Transient) TArray<UStaticMeshComponent*> Wheels;
	UPROPERTY(Transient) TArray<UStaticMeshComponent*> DoorMeshes;
	UPROPERTY(Transient) UStaticMeshComponent* SteeringWheel = nullptr;

protected:
	void Build();
	void ApplyDoor(int32 Door);
	void UpdateTickNeed();

	const FHeistVehicleSpec* Spec = nullptr;
	FName BuiltModel;
	struct FDoorState { float Open = 0.f; float Target = 0.f; };
	TArray<FDoorState> DoorStates;
	UPROPERTY(Transient) UMaterialInstanceDynamic* PaintMID = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* BrakeMID = nullptr;
	FLinearColor PaintColor = FLinearColor::White;
};
