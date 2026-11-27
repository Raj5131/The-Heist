#include "HeistVehicles.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HeistInteractionSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"

#define LOCTEXT_NAMESPACE "HeistVehicle"

// ------------------------------------------------------------------ catalog

namespace HeistVehicles
{
	const TArray<FHeistVehicleSpec>& All()
	{
		static TArray<FHeistVehicleSpec> List = []()
		{
			TArray<FHeistVehicleSpec> Out;
			auto V = [&Out](const TCHAR* Id, const TCHAR* Make, const TCHAR* Model, const TCHAR* Class, float L, float W, float H, float WB, float R, float Ride,
				int32 Mass, int32 Kw, int32 Vmax, EHeistDrive Drive, bool bEv, bool bOpen, TArray<FLinearColor> Paints, TArray<FVector> Wheels,
				TArray<FHeistVehicleDoorSpec> Doors, FVector Seat, FVector Steer)
			{
				FHeistVehicleSpec S;
				S.Id = Id; S.Make = Make; S.Model = Model; S.Class = Class;
				S.Length = L; S.Width = W; S.Height = H; S.Wheelbase = WB; S.WheelRadius = R; S.Ride = Ride;
				S.Mass = Mass; S.PowerKW = Kw; S.TopSpeedKmh = Vmax; S.Drive = Drive; S.bElectric = bEv; S.bOpenTop = bOpen;
				S.Paints = MoveTemp(Paints); S.Wheels = MoveTemp(Wheels); S.Doors = MoveTemp(Doors); S.Seat = Seat; S.Steer = Steer;
				Out.Add(MoveTemp(S));
			};
#include "HeistVehicleCatalog.inl"
			return Out;
		}();
		return List;
	}

	const FHeistVehicleSpec* Find(FName Id)
	{
		for (const FHeistVehicleSpec& S : All()) { if (S.Id == Id) { return &S; } }
		return nullptr;
	}

	static UStaticMesh* LoadVehicleMesh(const FString& Name)
	{
		// The importer puts each mesh in its own folder (glTF/Interchange) or directly in Meshes.
		const FString A = FString::Printf(TEXT("/Game/Art/Vehicles/Meshes/%s/StaticMeshes/%s.%s"), *Name, *Name, *Name);
		if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *A, nullptr, LOAD_NoWarn | LOAD_Quiet)) { return M; }
		const FString B = FString::Printf(TEXT("/Game/Art/Vehicles/Meshes/%s.%s"), *Name, *Name);
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *B, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M) { UE_LOG(LogTemp, Warning, TEXT("Heist: vehicle mesh %s not found"), *Name); }
		return M;
	}

	const FMeshes& Meshes(FName Id)
	{
		static TMap<FName, FMeshes> Cache;
		if (const FMeshes* Found = Cache.Find(Id)) { return *Found; }
		FMeshes M;
		const FString P = FString::Printf(TEXT("SM_Veh_%s_"), *Id.ToString());
		M.Body = LoadVehicleMesh(P + TEXT("Body"));
		M.Wheel = LoadVehicleMesh(P + TEXT("Wheel"));
		M.Steer = LoadVehicleMesh(P + TEXT("Steer"));
		if (const FHeistVehicleSpec* S = Find(Id))
		{
			for (const FHeistVehicleDoorSpec& D : S->Doors) { M.Doors.Add(D.Name, LoadVehicleMesh(P + TEXT("Door_") + D.Name.ToString())); }
		}
		// Keep them alive for the session: a model's meshes are shared by every car of that model.
		for (UStaticMesh* Mesh : { M.Body, M.Wheel, M.Steer }) { if (Mesh) { Mesh->AddToRoot(); } }
		for (TPair<FName, UStaticMesh*>& D : M.Doors) { if (D.Value) { D.Value->AddToRoot(); } }
		return Cache.Add(Id, M);
	}
}

// ------------------------------------------------------------------ actor

namespace
{
	UStaticMeshComponent* MakePart(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh, float CullDistance, bool bShadow)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner, MakeUniqueObjectName(Owner, UStaticMeshComponent::StaticClass(), Name));
		C->SetupAttachment(Parent);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->CastShadow = bShadow;
		C->bCastDistanceFieldIndirectShadow = false;
		C->bAffectDistanceFieldLighting = false;
		C->LDMaxDrawDistance = CullDistance;
		C->CachedMaxDrawDistance = CullDistance;
		C->RegisterComponent();
		Owner->AddInstanceComponent(C);
		return C;
	}
}

AHeistVehicle::AHeistVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionProfileName(TEXT("Vehicle"));
	Box->SetBoxExtent(FVector(230.f, 90.f, 60.f));
	Box->SetCanEverAffectNavigation(false);
	RootComponent = Box;

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Box);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Visual);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->bCastDistanceFieldIndirectShadow = false;
	Body->bAffectDistanceFieldLighting = false;
	Body->LDMaxDrawDistance = 60000.f;

	AutoPossessAI = EAutoPossessAI::Disabled;
}

void AHeistVehicle::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BuiltModel != ModelId) { Build(); }
}

void AHeistVehicle::BeginPlay()
{
	Super::BeginPlay();
	if (BuiltModel != ModelId) { Build(); }
	UHeistInteractionSubsystem::RegisterActor(this);
}

void AHeistVehicle::SetModel(FName InModelId, int32 InPaint)
{
	ModelId = InModelId;
	PaintIndex = InPaint;
	Build();
}

void AHeistVehicle::Build()
{
	Spec = HeistVehicles::Find(ModelId);
	if (!Spec) { UE_LOG(LogTemp, Warning, TEXT("Heist: unknown vehicle model %s"), *ModelId.ToString()); return; }
	BuiltModel = ModelId;
	const HeistVehicles::FMeshes& M = HeistVehicles::Meshes(ModelId);

	for (UStaticMeshComponent* C : Wheels) { if (C) { C->DestroyComponent(); } }
	for (UStaticMeshComponent* C : DoorMeshes) { if (C) { C->DestroyComponent(); } }
	if (SteeringWheel) { SteeringWheel->DestroyComponent(); }
	Wheels.Reset();
	DoorMeshes.Reset();
	DoorStates.Reset();
	SteeringWheel = nullptr;

	// Collision: a box from the sills to the roof. The actor origin is the box centre, so the
	// visual parts sit lower by its half height plus the ground clearance.
	const float Bottom = Spec->Ride + 4.f;
	const float HalfZ = (Spec->Height - Bottom) * 0.5f;
	Box->SetBoxExtent(FVector(Spec->Length * 0.5f - 4.f, Spec->Width * 0.5f - 4.f, HalfZ));
	Visual->SetRelativeLocation(FVector(0.f, 0.f, -(Bottom + HalfZ)));

	Body->SetStaticMesh(M.Body);
	for (int32 i = 0; i < Spec->Wheels.Num(); ++i)
	{
		UStaticMeshComponent* W = MakePart(this, Visual, *FString::Printf(TEXT("Wheel%d"), i), M.Wheel, 25000.f, true);
		W->SetRelativeLocation(Spec->Wheels[i]);
		// The wheel mesh's outer face points to the car's left (-Y); right-side wheels are mirrored.
		W->SetRelativeScale3D(FVector(1.f, Spec->Wheels[i].Y > 0.f ? -1.f : 1.f, 1.f));
		Wheels.Add(W);
	}
	for (const FHeistVehicleDoorSpec& D : Spec->Doors)
	{
		UStaticMeshComponent* C = MakePart(this, Visual, *FString::Printf(TEXT("Door%s"), *D.Name.ToString()), M.Doors.FindRef(D.Name), 60000.f, true);
		C->SetRelativeLocation(D.Hinge);
		DoorMeshes.Add(C);
		DoorStates.AddDefaulted();
	}
	SteeringWheel = MakePart(this, Visual, TEXT("Steer"), M.Steer, 2500.f, false);
	SteeringWheel->SetRelativeLocationAndRotation(Spec->Steer, FRotator(-25.f, 0.f, 0.f));

	// Paint and brake lights: one dynamic material per car, shared by the body and its doors.
	if (PaintIndex < 0 || !Spec->Paints.IsValidIndex(PaintIndex))
	{
		PaintIndex = Spec->Paints.Num() > 0 ? FMath::RandRange(0, Spec->Paints.Num() - 1) : 0;
	}
	PaintColor = Spec->Paints.IsValidIndex(PaintIndex) ? Spec->Paints[PaintIndex] : FLinearColor::White;
	PaintMID = nullptr;
	BrakeMID = nullptr;
	TArray<UStaticMeshComponent*> Painted = DoorMeshes;
	Painted.Add(Body);
	for (UStaticMeshComponent* C : Painted)
	{
		if (!C || !C->GetStaticMesh()) { continue; }
		const int32 PaintSlot = C->GetMaterialIndex(TEXT("Car_Paint"));
		if (PaintSlot != INDEX_NONE)
		{
			if (!PaintMID) { PaintMID = UMaterialInstanceDynamic::Create(C->GetMaterial(PaintSlot), this); }
			C->SetMaterial(PaintSlot, PaintMID);
		}
		const int32 BrakeSlot = C->GetMaterialIndex(TEXT("Car_BrakeLight"));
		if (BrakeSlot != INDEX_NONE)
		{
			if (!BrakeMID) { BrakeMID = UMaterialInstanceDynamic::Create(C->GetMaterial(BrakeSlot), this); }
			C->SetMaterial(BrakeSlot, BrakeMID);
		}
	}
	SetPaint(PaintColor);
}

void AHeistVehicle::SetPaint(const FLinearColor& Color)
{
	PaintColor = Color;
	if (PaintMID)
	{
		PaintMID->SetVectorParameterValue(TEXT("Tint"), Color);
		// Metallic paints for most colours; flat solids for white, black and the classic reds.
		const float Lum = Color.GetLuminance();
		PaintMID->SetScalarParameterValue(TEXT("Metallic"), Lum > 0.7f || Lum < 0.025f ? 0.05f : 0.45f);
	}
}

void AHeistVehicle::SetBrakeLights(bool bOn)
{
	if (BrakeMID) { BrakeMID->SetScalarParameterValue(TEXT("Intensity"), bOn ? 60.f : 1.2f); }
}

void AHeistVehicle::SetDoorTarget(int32 Door, float Open01)
{
	if (!DoorStates.IsValidIndex(Door)) { return; }
	DoorStates[Door].Target = FMath::Clamp(Open01, 0.f, 1.f);
	UpdateTickNeed();
}

void AHeistVehicle::ApplyDoor(int32 Door)
{
	if (!Spec || !DoorMeshes.IsValidIndex(Door) || !Spec->Doors.IsValidIndex(Door)) { return; }
	const FHeistVehicleDoorSpec& D = Spec->Doors[Door];
	// Ease in and out of the swing; conventional doors check a little at the end like real hinges.
	const float T = DoorStates[Door].Open;
	const float Eased = T * T * (3.f - 2.f * T);
	const FQuat Q(D.Axis.GetSafeNormal(), FMath::DegreesToRadians(D.OpenAngle * Eased));
	DoorMeshes[Door]->SetRelativeRotation(Q);
}

void AHeistVehicle::UpdateTickNeed()
{
	bool bMoving = false;
	for (const FDoorState& S : DoorStates) { bMoving |= !FMath::IsNearlyEqual(S.Open, S.Target); }
	SetActorTickEnabled(bMoving);
}

void AHeistVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 i = 0; i < DoorStates.Num(); ++i)
	{
		FDoorState& S = DoorStates[i];
		if (FMath::IsNearlyEqual(S.Open, S.Target)) { continue; }
		S.Open = FMath::FInterpConstantTo(S.Open, S.Target, DeltaSeconds, 1.7f);
		ApplyDoor(i);
	}
	UpdateTickNeed();
}

FText AHeistVehicle::GetInteractPrompt(const AHeistPlayerController* PC) const
{
	return FText::GetEmpty();      // vehicle interaction arrives with the driving stage
}

void AHeistVehicle::Interact(AHeistPlayerController* PC)
{
}

FVector AHeistVehicle::GetInteractLocation() const
{
	return GetActorLocation();
}

#undef LOCTEXT_NAMESPACE
