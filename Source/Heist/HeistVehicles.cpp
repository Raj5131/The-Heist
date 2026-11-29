#include "HeistVehicles.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "HeistCivilian.h"
#include "HeistPeople.h"
#include "HeistInteractionSubsystem.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Misc/PackageName.h"
#include "HeistTraffic.h"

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

	static TMap<FName, FMeshes>& MeshCache() { static TMap<FName, FMeshes> Cache; return Cache; }
	static TMap<FName, TSharedPtr<FStreamableHandle>>& Pending() { static TMap<FName, TSharedPtr<FStreamableHandle>> P; return P; }

	static FSoftObjectPath MeshPath(const FString& Name)
	{
		const FString A = FString::Printf(TEXT("/Game/Art/Vehicles/Meshes/%s/StaticMeshes/%s"), *Name, *Name);
		if (FPackageName::DoesPackageExist(A)) { return FSoftObjectPath(A + TEXT(".") + Name); }
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Art/Vehicles/Meshes/%s.%s"), *Name, *Name));
	}

	void RequestModel(FName Id)
	{
		if (MeshCache().Contains(Id) || Pending().Contains(Id)) { return; }
		const FHeistVehicleSpec* S = Find(Id);
		if (!S) { return; }
		const FString P = FString::Printf(TEXT("SM_Veh_%s_"), *Id.ToString());
		TArray<FSoftObjectPath> Paths = { MeshPath(P + TEXT("Body")), MeshPath(P + TEXT("Wheel")), MeshPath(P + TEXT("Steer")), MeshPath(P + TEXT("Parked")) };
		for (const FHeistVehicleDoorSpec& D : S->Doors) { Paths.Add(MeshPath(P + TEXT("Door_") + D.Name.ToString())); }
		Pending().Add(Id, UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate::CreateLambda([Id]()
		{
			Meshes(Id);           // everything is in memory now: this only fills the cache
			Pending().Remove(Id);
		})));
	}

	bool IsModelLoaded(FName Id)
	{
		return MeshCache().Contains(Id);
	}

	void ReleaseModel(FName Id)
	{
		if (FMeshes* M = MeshCache().Find(Id))
		{
			for (UStaticMesh* Mesh : { M->Body, M->Wheel, M->Steer, M->Merged }) { if (Mesh) { Mesh->RemoveFromRoot(); } }
			for (TPair<FName, UStaticMesh*>& D : M->Doors) { if (D.Value) { D.Value->RemoveFromRoot(); } }
			MeshCache().Remove(Id);
		}
		Pending().Remove(Id);
	}

	const FMeshes& Meshes(FName Id)
	{
		TMap<FName, FMeshes>& Cache = MeshCache();
		if (const FMeshes* Found = Cache.Find(Id)) { return *Found; }
		FMeshes M;
		const FString P = FString::Printf(TEXT("SM_Veh_%s_"), *Id.ToString());
		M.Body = LoadVehicleMesh(P + TEXT("Body"));
		M.Wheel = LoadVehicleMesh(P + TEXT("Wheel"));
		M.Steer = LoadVehicleMesh(P + TEXT("Steer"));
		M.Merged = LoadVehicleMesh(P + TEXT("Parked"));
		if (const FHeistVehicleSpec* S = Find(Id))
		{
			for (const FHeistVehicleDoorSpec& D : S->Doors) { M.Doors.Add(D.Name, LoadVehicleMesh(P + TEXT("Door_") + D.Name.ToString())); }
		}
		// Keep them alive for the session: a model's meshes are shared by every car of that model.
		for (UStaticMesh* Mesh : { M.Body, M.Wheel, M.Steer, M.Merged }) { if (Mesh) { Mesh->AddToRoot(); } }
		for (TPair<FName, UStaticMesh*>& D : M.Doors) { if (D.Value) { D.Value->AddToRoot(); } }
		return Cache.Add(Id, M);
	}

	UAnimSequence* Anim(const TCHAR* Name)
	{
		static TMap<FString, UAnimSequence*> Cache;
		if (UAnimSequence** Found = Cache.Find(Name)) { return *Found; }
		UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/Heist/%s.%s"), Name, Name));
		if (A) { A->AddToRoot(); }
		else { UE_LOG(LogTemp, Warning, TEXT("Heist: animation %s missing (run Tools/Anims/BuildMannequinAnims.py)"), Name); }
		return Cache.Add(Name, A);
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

	constexpr float GravityCm = 980.f;    // cm/s^2
}

AHeistVehicle::AHeistVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionProfileName(TEXT("Vehicle"));
	Box->SetBoxExtent(FVector(230.f, 90.f, 60.f));
	Box->SetCanEverAffectNavigation(false);
	Box->SetGenerateOverlapEvents(false);
	Box->SetLinearDamping(0.02f);
	Box->SetAngularDamping(0.6f);
	Box->BodyInstance.bUseCCD = true;
	Box->BodyInstance.bNotifyRigidBodyCollision = true;   // hit events (bumping traffic)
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

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Box);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 9.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 7.f;
	CameraBoom->ProbeSize = 14.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 75.f);
	CameraBoom->PrimaryComponentTick.bStartWithTickEnabled = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->FieldOfView = 78.f;
	Camera->bUsePawnControlRotation = false;

	AutoPossessAI = EAutoPossessAI::Disabled;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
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
	CameraBoom->SetComponentTickEnabled(false);
	UHeistInteractionSubsystem::RegisterActor(this);
}

void AHeistVehicle::EndPlay(const EEndPlayReason::Type Reason)
{
	UHeistInteractionSubsystem::UnregisterActor(this);
	Super::EndPlay(Reason);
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
	WheelStates.Reset();
	SteeringWheel = nullptr;

	// Collision: a box from the sills to the roof. The actor origin is the box centre, so the
	// visual parts sit lower by its half height plus the ground clearance.
	const float Bottom = Spec->Ride + 4.f;
	const float HalfZ = (Spec->Height - Bottom) * 0.5f;
	Box->SetBoxExtent(FVector(Spec->Length * 0.5f - 4.f, Spec->Width * 0.5f - 4.f, HalfZ));
	Visual->SetRelativeLocation(FVector(0.f, 0.f, -(Bottom + HalfZ)));
	SuspensionTravel = Spec->IsSuper() ? 12.f : (Spec->IsTruck() ? 24.f : 17.f);

	Body->SetStaticMesh(M.Body);
	for (int32 i = 0; i < Spec->Wheels.Num(); ++i)
	{
		UStaticMeshComponent* W = MakePart(this, Visual, *FString::Printf(TEXT("Wheel%d"), i), M.Wheel, 25000.f, true);
		W->SetRelativeLocation(Spec->Wheels[i]);
		// The wheel mesh's outer face points to the car's left (-Y); right-side wheels are mirrored.
		W->SetRelativeScale3D(FVector(1.f, Spec->Wheels[i].Y > 0.f ? -1.f : 1.f, 1.f));
		Wheels.Add(W);
		FWheelState WS;
		WS.Compression = WS.LastCompression = SuspensionTravel * 0.5f;
		WheelStates.Add(WS);
	}
	for (const FHeistVehicleDoorSpec& D : Spec->Doors)
	{
		UStaticMeshComponent* C = MakePart(this, Visual, *FString::Printf(TEXT("Door%s"), *D.Name.ToString()), M.Doors.FindRef(D.Name), 60000.f, true);
		C->SetRelativeLocation(D.Hinge);
		DoorMeshes.Add(C);
		DoorStates.AddDefaulted();
	}
	SteeringWheel = MakePart(this, Visual, TEXT("Steer"), M.Steer, 2500.f, false);
	if (FarProxy) { FarProxy->DestroyComponent(); FarProxy = nullptr; }
	bFarLOD = false;
	if (M.Merged)
	{
		FarProxy = MakePart(this, Visual, TEXT("FarProxy"), M.Merged, 60000.f, true);
		FarProxy->SetVisibility(false);
	}
	SteeringWheel->SetRelativeLocationAndRotation(Spec->Steer, FRotator(-25.f, 0.f, 0.f));

	// Camera far enough behind to see the whole car.
	CameraBoom->TargetArmLength = Spec->Length * 1.05f + 260.f;
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, HalfZ * 0.5f));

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
	if (FarProxy) { Painted.Add(FarProxy); }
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
	if (Seat == EHeistSeat::Npc) { SetNpcDriver(true, NpcTint); }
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
	if (bOn == bBrakeLit) { return; }
	bBrakeLit = bOn;
	if (BrakeMID) { BrakeMID->SetScalarParameterValue(TEXT("Intensity"), bOn ? 60.f : 1.2f); }
}

// ------------------------------------------------------------------ doors

int32 AHeistVehicle::DriverDoor() const
{
	if (!Spec) { return INDEX_NONE; }
	for (int32 i = 0; i < Spec->Doors.Num(); ++i) { if (Spec->Doors[i].bFront && Spec->Doors[i].Hinge.Y < 0.f) { return i; } }
	return Spec->Doors.Num() > 0 ? 0 : INDEX_NONE;
}

FVector AHeistVehicle::DoorHandleWorld(int32 Door) const
{
	if (!Spec || !Spec->Doors.IsValidIndex(Door)) { return GetActorLocation(); }
	return Visual->GetComponentTransform().TransformPosition(Spec->Doors[Door].Handle);
}

int32 AHeistVehicle::NearestDoor(const FVector& Where) const
{
	int32 Best = INDEX_NONE;
	float BestD = BIG_NUMBER;
	if (!Spec) { return Best; }
	for (int32 i = 0; i < Spec->Doors.Num(); ++i)
	{
		const float D = FVector::DistSquared2D(DoorHandleWorld(i), Where);
		if (D < BestD) { BestD = D; Best = i; }
	}
	return Best;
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
	const float T = DoorStates[Door].Open;
	const float Eased = T * T * (3.f - 2.f * T);
	const FQuat Q(D.Axis.GetSafeNormal(), FMath::DegreesToRadians(D.OpenAngle * Eased));
	DoorMeshes[Door]->SetRelativeRotation(Q);
}

// ------------------------------------------------------------------ occupants

void AHeistVehicle::SetNpcDriver(bool bOn, const FLinearColor& Tint)
{
	NpcTint = Tint;
	if (!bOn)
	{
		if (NpcDriverMesh) { NpcDriverMesh->SetVisibility(false); }
		if (Seat == EHeistSeat::Npc) { Seat = EHeistSeat::Empty; }
		return;
	}
	if (!Spec) { return; }
	Seat = EHeistSeat::Npc;
	if (!NpcDriverMesh)
	{
		NpcDriverMesh = NewObject<USkeletalMeshComponent>(this, TEXT("NpcDriver"));
		NpcDriverMesh->SetupAttachment(Visual);
		NpcDriverMesh->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
		NpcDriverMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NpcDriverMesh->SetGenerateOverlapEvents(false);
		NpcDriverMesh->CastShadow = false;
		// A seated driver is only worth drawing up close; it holds one pose, so it barely ticks.
		NpcDriverMesh->LDMaxDrawDistance = 7000.f;
		NpcDriverMesh->CachedMaxDrawDistance = 7000.f;
		NpcDriverMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		NpcDriverMesh->RegisterComponent();
		AddInstanceComponent(NpcDriverMesh);
	}
	// A person from the crowd at the wheel (a new one each time a car gets a driver).
	FRandomStream Rng(int32(GetUniqueID() * 7919u) ^ int32(GFrameCounter));
	NpcBody = HeistPeople::PickCrowd(Rng);
	const bool bPerson = HeistPeople::Apply(NpcDriverMesh, NpcBody);
	if (bPerson)
	{
		HeistPeople::ConfigureComponent(NpcDriverMesh, true);
		NpcDriverMesh->LDMaxDrawDistance = 7000.f;
		NpcDriverMesh->CachedMaxDrawDistance = 7000.f;
		NpcDriverMesh->CastShadow = false;
	}
	NpcDriverMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	NpcDriverMesh->PlayAnimation(HeistVehicles::Anim(Spec->IsLow() ? TEXT("A_Heist_SitLow") : TEXT("A_Heist_SitDrive")), true);
	const FTransform Seated = GetSeatedMeshTransform().GetRelativeTransform(Visual->GetComponentTransform());
	NpcDriverMesh->SetRelativeTransform(Seated);
	for (int32 i = 0; !bPerson && i < NpcDriverMesh->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = NpcDriverMesh->CreateAndSetMaterialInstanceDynamic(i))
		{
			MID->SetVectorParameterValue(TEXT("Paint Tint"), Tint);
		}
	}
	NpcDriverMesh->SetVisibility(true);
}

FTransform AHeistVehicle::GetSeatedMeshTransform() const
{
	if (!Spec) { return GetActorTransform(); }
	const FVector P = HeistVehicles::SitPelvis(Spec->IsLow());
	// Mesh component space (+Y forward, +X left) -> car frame (+X forward, +Y right): (x, y, z) -> (y, -x, z).
	const FVector Origin = Spec->Seat - FVector(P.Y, -P.X, P.Z);
	const FTransform Local(FRotator(0.f, -90.f, 0.f), Origin);
	return Local * Visual->GetComponentTransform();
}

FTransform AHeistVehicle::GetDoorStandTransform() const
{
	if (!Spec) { return GetActorTransform(); }
	// Feet half a metre outside the driver's door, in the gap by the open door, facing along the car.
	const FVector Feet(Spec->Seat.X + 6.f, -(Spec->Width * 0.5f + 48.f), 0.f);
	const FTransform Local(FRotator(0.f, HeistVehicles::ExitClipTurn, 0.f), Feet);
	FTransform W = Local * Visual->GetComponentTransform();
	// Level, on the ground beside the car.
	FRotator R = W.Rotator();
	R.Pitch = 0.f;
	R.Roll = 0.f;
	W.SetRotation(R.Quaternion());
	return W;
}

FVector AHeistVehicle::GetDoorOutward() const
{
	// The driver's door is on the car's left (-Y in the car frame).
	return (-Visual->GetComponentTransform().GetUnitAxis(EAxis::Y)).GetSafeNormal2D();
}

FTransform AHeistVehicle::GetExitPathMeshTransform(float T) const
{
	if (!Spec) { return GetActorTransform(); }
	T = FMath::Clamp(T, 0.f, 1.f);
	const bool bLow = Spec->IsLow();
	const FVector P = HeistVehicles::SitPelvis(bLow);
	const FVector O0 = Spec->Seat - FVector(P.Y, -P.X, P.Z);
	// The clip moves the body from the seat to the road beside the door; the origin stays at the seat
	// except for this car's difference from the clip's standard car (a few cm), eased in while the
	// legs are reaching down and the body slides out.
	const FVector Feet(Spec->Seat.X + 6.f, -(Spec->Width * 0.5f + 48.f), 0.f);
	const FVector E = HeistVehicles::ExitClipEnd(bLow);
	const FVector ClipFeet = O0 + FVector(E.Y, -E.X, E.Z);          // component (x, y, z) -> car (y, -x, z)
	const FVector Residual = Feet - ClipFeet;
	auto Smooth = [](float A, float B, float X) { const float U = FMath::Clamp((X - A) / (B - A), 0.f, 1.f); return U * U * (3.f - 2.f * U); };
	const FVector O = O0 + FVector(Residual.X * Smooth(0.3f, 0.9f, T), Residual.Y * Smooth(0.3f, 0.9f, T), Residual.Z * Smooth(0.25f, 0.65f, T));
	return FTransform(FRotator(0.f, -90.f, 0.f), O) * Visual->GetComponentTransform();
}

FTransform AHeistVehicle::GetDoorStandMeshTransform() const
{
	if (!Spec) { return GetActorTransform(); }
	const FTransform Stand = GetDoorStandTransform();
	return FTransform(FRotator(0.f, Stand.Rotator().Yaw - 90.f, 0.f), Stand.GetLocation());
}

void AHeistVehicle::OnPlayerSeated(AHeistPlayerCharacter* Driver)
{
	PlayerDriver = Driver;
	Seat = EHeistSeat::Player;
	for (int32 i = 0; i < DoorStates.Num(); ++i) { SetDoorTarget(i, 0.f); }
	StartSimulating();
	UpdateTickNeed();
}

void AHeistVehicle::OnPlayerLeft()
{
	PlayerDriver = nullptr;
	Seat = EHeistSeat::Empty;
	Throttle = 0.f;
	SteerInput = 0.f;
	bHandbrake = true;      // parking brake on
	SetBrakeLights(false);
	RestTime = 0.f;
	UpdateTickNeed();
}

void AHeistVehicle::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	CameraBoom->SetComponentTickEnabled(true);
	Box->SetGenerateOverlapEvents(true);      // area triggers (missions, discoveries) work while driving
}

void AHeistVehicle::UnPossessed()
{
	Super::UnPossessed();
	CameraBoom->SetComponentTickEnabled(false);
	Box->SetGenerateOverlapEvents(false);
}

// ------------------------------------------------------------------ interaction

FVector AHeistVehicle::GetInteractLocation() const
{
	const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!P || P == this) { return GetActorLocation(); }
	const int32 D = NearestDoor(P->GetActorLocation());
	return D != INDEX_NONE ? DoorHandleWorld(D) : GetActorLocation();
}

FText AHeistVehicle::GetInteractPrompt(const AHeistPlayerController* PC) const
{
	const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Spec || !P || P == this || Seat == EHeistSeat::Player || GetVelocity().Size() > 150.f) { return FText::GetEmpty(); }
	const AHeistPlayerCharacter* Eli = Cast<AHeistPlayerCharacter>(P);
	if (Eli && Eli->IsInVehicleMove()) { return FText::GetEmpty(); }
	const int32 D = NearestDoor(P->GetActorLocation());
	if (D == INDEX_NONE) { return FText::GetEmpty(); }
	if (D == DriverDoor())
	{
		if (Seat == EHeistSeat::Npc)
		{
			return IsDoorOpen(D) ? LOCTEXT("PullOut", "Pull the driver out") : LOCTEXT("OpenDoor", "Open the door");
		}
		return FText::Format(LOCTEXT("GetIn", "Get in the {0}"), FText::FromString(Spec->Model));
	}
	return IsDoorOpen(D) ? LOCTEXT("CloseDoor", "Close the door") : LOCTEXT("OpenDoor2", "Open the door");
}

bool AHeistVehicle::CanInteract(const AHeistPlayerController* PC) const
{
	return Seat != EHeistSeat::Player && GetVelocity().Size() < 150.f && (!bInTraffic || TrafficSpeed < 150.f);
}

void AHeistVehicle::Interact(AHeistPlayerController* PC)
{
	AHeistPlayerCharacter* Eli = PC ? Cast<AHeistPlayerCharacter>(PC->GetPawn()) : nullptr;
	UE_LOG(LogTemp, Display, TEXT("Heist: use %s seat=%d can=%d speed=%.0f traffic=%d"), Spec ? *Spec->DisplayName() : TEXT("?"), (int32)Seat, CanInteract(PC), GetVelocity().Size(), bInTraffic);
	if (!Spec || !Eli || !CanInteract(PC)) { return; }
	const int32 D = NearestDoor(Eli->GetActorLocation());
	if (D == INDEX_NONE) { return; }
	if (D == DriverDoor())
	{
		if (Seat == EHeistSeat::Npc)
		{
			if (!IsDoorOpen(D))
			{
				Eli->PlayReach(DoorHandleWorld(D));
				SetDoorTarget(D, 1.f);
				if (UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this)) { T->HoldCar(this, true); }
				static const TCHAR* Lines[] = { TEXT("Hey! What are you doing?"), TEXT("Whoa, whoa, hey!"), TEXT("Get away from my car!"), TEXT("Are you crazy?") };
				PC->ShowSpeech(LOCTEXT("Driver", "Driver"), FText::FromString(Lines[FMath::RandRange(0, UE_ARRAY_COUNT(Lines) - 1)]));
			}
			else
			{
				PullDriverOut(PC);
			}
			return;
		}
		PC->BeginEnterVehicle(this);
		return;
	}
	Eli->PlayReach(DoorHandleWorld(D));
	SetDoorTarget(D, IsDoorOpen(D) ? 0.f : 1.f);
}

void AHeistVehicle::PullDriverOut(AHeistPlayerController* PC)
{
	if (Seat != EHeistSeat::Npc) { return; }
	AHeistPlayerCharacter* Eli = PC ? Cast<AHeistPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (Eli) { Eli->PlayReach(DoorHandleWorld(DriverDoor())); }
	Seat = EHeistSeat::Empty;
	if (NpcDriverMesh) { NpcDriverMesh->SetVisibility(false); }
	if (UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this)) { T->ReleaseCar(this); }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform Start = GetSeatedMeshTransform();
	AHeistCivilian* Civ = GetWorld()->SpawnActor<AHeistCivilian>(AHeistCivilian::StaticClass(), FTransform(Start.GetRotation(), Start.GetLocation() + FVector(0, 0, 90)), P);
	if (Civ)
	{
		if (!Civ->SetBody(NpcBody)) { Civ->SetTint(NpcTint); }
		Civ->BeginExitVehicle(this, Eli);
	}
	static const TCHAR* Lines[] = { TEXT("Okay, okay! Take it!"), TEXT("Don't hurt me, it's yours!"), TEXT("You're out of your mind!"), TEXT("Fine! It's insured anyway!") };
	if (PC) { PC->ShowSpeech(LOCTEXT("Driver2", "Driver"), FText::FromString(Lines[FMath::RandRange(0, UE_ARRAY_COUNT(Lines) - 1)])); }
	UE_LOG(LogTemp, Display, TEXT("Heist: driver pulled out of %s"), *Spec->DisplayName());
}

// ------------------------------------------------------------------ driving

void AHeistVehicle::SetDriveInput(float InThrottle, float InSteer, bool bInHandbrake)
{
	Throttle = FMath::Clamp(InThrottle, -1.f, 1.f);
	SteerInput = FMath::Clamp(InSteer, -1.f, 1.f);
	bHandbrake = bInHandbrake;
}

float AHeistVehicle::GetForwardSpeed() const
{
	return FVector::DotProduct(GetVelocity(), GetActorForwardVector());
}

float AHeistVehicle::GetSpeedKmh() const
{
	return FMath::Abs(GetForwardSpeed()) * 0.036f;
}

bool AHeistVehicle::IsAtRest() const
{
	return GetVelocity().Size() < 20.f && Box->GetPhysicsAngularVelocityInDegrees().Size() < 6.f;
}

void AHeistVehicle::StartSimulating()
{
	if (bSimulating || !Spec) { return; }
	bSimulating = true;
	Box->SetMassOverrideInKg(NAME_None, Spec->Mass, true);
	Box->SetSimulatePhysics(true);
	// A low centre of mass: engine, floor pan and passengers sit well below the roof line.
	Box->SetCenterOfMass(FVector(0.f, 0.f, -Box->GetUnscaledBoxExtent().Z * 0.55f));
	RestTime = 0.f;
}

void AHeistVehicle::StopSimulating()
{
	if (!bSimulating) { return; }
	bSimulating = false;
	Box->SetSimulatePhysics(false);
	SetBrakeLights(false);
}

void AHeistVehicle::UpdateTickNeed()
{
	bool bNeed = bSimulating || Seat == EHeistSeat::Player;
	for (const FDoorState& S : DoorStates) { bNeed |= !FMath::IsNearlyEqual(S.Open, S.Target); }
	SetActorTickEnabled(bNeed);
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
	if (bSimulating)
	{
		UpdateDriving(FMath::Min(DeltaSeconds, 1.f / 20.f));
		// Left alone and still: stop simulating (no physics cost for parked cars).
		if (Seat != EHeistSeat::Player)
		{
			RestTime = IsAtRest() ? RestTime + DeltaSeconds : 0.f;
			if (RestTime > 1.5f) { StopSimulating(); }
		}
	}
	UpdateTickNeed();
}

void AHeistVehicle::UpdateDriving(float Dt)
{
	if (!Spec || Wheels.Num() == 0) { return; }
	const FTransform CarXf = Visual->GetComponentTransform();
	const FVector Up = CarXf.GetUnitAxis(EAxis::Z);
	const FVector Fwd = CarXf.GetUnitAxis(EAxis::X);
	const float Mass = Spec->Mass;
	const float Speed = FVector::DotProduct(Box->GetPhysicsLinearVelocity(), Fwd);   // cm/s
	const float SpeedKmh = FMath::Abs(Speed) * 0.036f;
	const bool bDriven = Seat == EHeistSeat::Player;
	const float In = bDriven ? Throttle : 0.f;

	// Body slip (how sideways the car is moving) and yaw rate, for steering limits, drifting and the assist.
	const FVector VelNow = Box->GetPhysicsLinearVelocity();
	const float Vlong = FVector::DotProduct(VelNow, Fwd);
	const float Vlat = FVector::DotProduct(VelNow, CarXf.GetUnitAxis(EAxis::Y));
	const float BetaDeg = FMath::Abs(Vlong) > 300.f ? FMath::RadiansToDegrees(FMath::Atan2(Vlat, FMath::Abs(Vlong))) : 0.f;
	const float YawRate = FVector::DotProduct(Box->GetPhysicsAngularVelocityInRadians(), Up);     // rad/s
	if (bDriven && bHandbrake && SpeedKmh > 25.f) { DriftTime = 1.2f; }
	else { DriftTime = FMath::Max(0.f, DriftTime - Dt); }
	const bool bDrifting = DriftTime > 0.f;                                    // handbrake drift: assist off
	const bool bCounter = FMath::Abs(BetaDeg) > 10.f && SteerInput * BetaDeg > 0.f;   // steering into a slide

	// Steering: the lock the tyres can actually use at this speed (about 1.6 g of cornering plus a
	// little for the tyres' slip), so a tap at 150 km/h is a lane change, not a spin. Counter-steering
	// into a slide (or drifting on the handbrake) opens the lock up so the slide can be held and caught.
	const float Wb = FMath::Max(Spec->Wheelbase, 150.f);
	const float GripSteer = FMath::RadiansToDegrees(FMath::Atan(1.6f * GravityCm * Wb / FMath::Max(Speed * Speed, 1.f))) + 1.5f;
	float MaxSteer = FMath::Clamp(GripSteer, 2.5f, 36.f);
	if (bDrifting || bCounter) { MaxSteer = FMath::Max(MaxSteer, FMath::Min(FMath::Abs(BetaDeg) + 10.f, 32.f)); }
	const float SteerRate = FMath::Lerp(150.f, 45.f, FMath::Clamp(SpeedKmh / 140.f, 0.f, 1.f)) * ((bDrifting || bCounter) ? 2.5f : 1.f);
	SteerAngle = FMath::FInterpConstantTo(SteerAngle, (bDriven ? SteerInput : 0.f) * MaxSteer, Dt, SteerRate);

	// Drive and brake demand.
	float Drive = 0.f;       // -1..1 of the available drive force
	float BrakeAmt = 0.f;
	if (In > 0.05f)
	{
		if (Speed < -100.f) { BrakeAmt = In; } else { Drive = In; }
	}
	else if (In < -0.05f)
	{
		if (Speed > 100.f) { BrakeAmt = -In; }
		else if (Speed > -700.f) { Drive = In * 0.55f; }      // reverse, about 25 km/h at most
	}
	const bool bHand = bHandbrake || !bDriven;
	SetBrakeLights(bDriven && (BrakeAmt > 0.1f || (bHandbrake && SpeedKmh > 3.f)));

	const float PowerUU = Spec->PowerKW * 1000.f * 1.0e4f;            // W -> kg cm^2 / s^3
	const float GripBase = Spec->IsSuper() ? 1.25f : (Spec->IsTruck() ? 0.92f : 1.05f);
	const float AccelCap = Spec->IsSuper() ? 0.95f : (Spec->PowerKW > 300 ? 0.75f : 0.5f);
	const float DriveForce = Drive * FMath::Min(Mass * GravityCm * AccelCap, PowerUU / FMath::Max(FMath::Abs(Speed), 400.f));
	const int32 NumDriven = Spec->Drive == EHeistDrive::AWD ? 4 : 2;

	const float T = SuspensionTravel;
	const float R = Spec->WheelRadius;
	const float RestC = T * 0.5f;
	const float K = (Mass * GravityCm * 0.25f) / RestC;
	const float Damp = 2.f * 0.45f * FMath::Sqrt(K * Mass * 0.25f);

	FCollisionQueryParams Q(TEXT("HeistWheel"), false, this);
	if (PlayerDriver.IsValid()) { Q.AddIgnoredActor(PlayerDriver.Get()); }
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		FWheelState& W = WheelStates[i];
		const bool bFront = Spec->Wheels[i].X > 0.f;
		const FVector Start = CarXf.TransformPosition(Spec->Wheels[i] + FVector(0.f, 0.f, RestC));
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, Start - Up * (T + R), ECC_Visibility, Q);
		W.LastCompression = W.Compression;
		W.bGrounded = bHit;
		W.Compression = bHit ? FMath::Clamp(T + R - Hit.Distance, 0.f, T) : 0.f;
		if (!bHit) { continue; }
		const float CompVel = (W.Compression - W.LastCompression) / Dt;
		const float Load = FMath::Max(0.f, K * W.Compression + Damp * CompVel + (W.Compression >= T ? Mass * GravityCm * 0.25f * 0.5f : 0.f));
		const FVector Contact = Hit.ImpactPoint;
		const FVector N = Hit.ImpactNormal;
		Box->AddForceAtLocation(Up * Load, Start - Up * (Hit.Distance - R));

		// Tyre axes on the ground plane.
		FVector WFwd = bFront ? Fwd.RotateAngleAxis(SteerAngle, Up) : Fwd;
		WFwd = (WFwd - N * FVector::DotProduct(WFwd, N)).GetSafeNormal();
		const FVector WSide = FVector::CrossProduct(N, WFwd).GetSafeNormal();
		const FVector V = Box->GetPhysicsLinearVelocityAtPoint(Contact);
		const float Vf = FVector::DotProduct(V, WFwd);
		const float Vs = FVector::DotProduct(V, WSide);

		const bool bRear = !bFront;
		// Tyres: grip falls a little as the load on a tyre rises (weight transfer cannot glue the outside
		// tyres down), the rears hold slightly more than the fronts (stable at speed: the car pushes wide
		// before the tail steps out), and the handbrake breaks the rears loose for a drift.
		const float StaticLoad = Mass * GravityCm * 0.25f;
		float Mu = GripBase * FMath::Clamp(1.f - 0.12f * (Load / StaticLoad - 1.f), 0.8f, 1.1f);
		float MuLat = Mu * (bRear ? 1.1f : 1.f);
		if (bHand && bRear && bDriven) { MuLat *= 0.45f; }
		// Lateral: slip angle -> force. Rises to its peak at ~7 degrees, then eases off to 80 % as the tyre
		// slides (a real tyre's curve): past the limit the car slides progressively instead of snapping.
		const float Alpha = FMath::Atan2(Vs, FMath::Abs(Vf) + 150.f);
		const float X = FMath::Abs(Alpha) / 0.12f;
		const float Curve = X <= 1.f ? X * (2.f - X) : FMath::Max(0.8f, 1.f - 0.1f * (X - 1.f));
		float Fy = -FMath::Sign(Alpha) * MuLat * Load * Curve;
		// Longitudinal: drive, brakes, rolling resistance, parking hold.
		float Fx = 0.f;
		const bool bDrivenWheel = Spec->Drive == EHeistDrive::AWD || (Spec->Drive == EHeistDrive::FWD ? bFront : bRear);
		if (bDrivenWheel) { Fx += DriveForce / NumDriven; }
		const float BrakeCap = Mu * Load * 0.9f;
		if (BrakeAmt > 0.f) { Fx -= FMath::Sign(Vf) * FMath::Min(BrakeCap * BrakeAmt, FMath::Abs(Vf) * Mass * 0.25f / Dt); }
		if (bHand && bRear) { Fx -= FMath::Sign(Vf) * FMath::Min(BrakeCap * 0.8f, FMath::Abs(Vf) * Mass * 0.25f / Dt); }
		if (FMath::Abs(Drive) < 0.05f) { Fx -= Vf * Mass * 0.25f * 0.12f + FMath::Sign(Vf) * FMath::Min(0.012f * Load, FMath::Abs(Vf) * Mass * 0.25f / Dt); }
		// Friction circle: the tyre can only give so much in total (wheelspin, slides).
		const float Limit = Mu * Load;
		const float Total = FMath::Sqrt(Fx * Fx + Fy * Fy);
		if (Total > Limit && Total > 0.f) { Fx *= Limit / Total; Fy *= Limit / Total; }
		Box->AddForceAtLocation(WFwd * Fx + WSide * Fy, Contact);
	}

	// Stability assist (like ESC): above town speeds, damp yaw the steering did not ask for, so the tail
	// does not swing out on its own. It eases right off for a handbrake drift so that can be held.
	if (bDriven && SpeedKmh > 35.f && WheelsGrounded() >= 3)
	{
		const float WantYaw = Speed * FMath::Tan(FMath::DegreesToRadians(SteerAngle)) / Wb;
		const float Err = YawRate - WantYaw;
		const float Strength = (bDrifting ? 0.1f : (bCounter ? 0.35f : 0.7f)) * FMath::Clamp((SpeedKmh - 35.f) / 40.f, 0.f, 1.f);
		const float Izz = Mass * (Spec->Length * Spec->Length + Spec->Width * Spec->Width) / 12.f;     // kg cm^2
		Box->AddTorqueInRadians(-Up * Err * Izz * Strength * 12.f);
	}

	// Aerodynamic drag sets the top speed for the power; supercars get a little downforce.
	const FVector Vel = Box->GetPhysicsLinearVelocity();
	const float VmaxUU = Spec->TopSpeedKmh / 0.036f;
	const float Cd = PowerUU / (VmaxUU * VmaxUU * VmaxUU);
	Box->AddForce(-Vel * Vel.Size() * Cd);
	if (Spec->IsSuper()) { Box->AddForce(-Up * Cd * 0.6f * Vel.SizeSquared()); }

	// Back on its wheels if it ends up on its roof or side.
	UpsideDownTime = (Up.Z < 0.25f && Vel.Size() < 300.f) ? UpsideDownTime + Dt : 0.f;
	if (UpsideDownTime > 2.5f)
	{
		UpsideDownTime = 0.f;
		const FRotator Yaw(0.f, GetActorRotation().Yaw, 0.f);
		SetActorLocationAndRotation(GetActorLocation() + FVector(0, 0, 120.f), Yaw, false, nullptr, ETeleportType::ResetPhysics);
	}
	UpdateWheelVisuals(Dt);
}

void AHeistVehicle::UpdateWheelVisuals(float Dt)
{
	if (!Spec) { return; }
	const float RestC = SuspensionTravel * 0.5f;
	const FVector Fwd = GetActorForwardVector();
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		FWheelState& W = WheelStates[i];
		const bool bFront = Spec->Wheels[i].X > 0.f;
		const float Target = W.bGrounded ? (W.Compression - RestC) : -RestC;
		W.VisualDrop = FMath::FInterpTo(W.VisualDrop, Target, Dt, 25.f);
		const FVector HubVel = Box->GetPhysicsLinearVelocityAtPoint(Wheels[i]->GetComponentLocation());
		const float Vf = FVector::DotProduct(HubVel, Fwd);
		W.Spin = FMath::Fmod(W.Spin + FMath::RadiansToDegrees(Vf / FMath::Max(Spec->WheelRadius, 10.f)) * Dt, 360.f);
		Wheels[i]->SetRelativeLocationAndRotation(Spec->Wheels[i] + FVector(0.f, 0.f, W.VisualDrop), FRotator(-W.Spin, bFront ? SteerAngle : 0.f, 0.f));
	}
	if (SteeringWheel) { SteeringWheel->SetRelativeRotation(FRotator(-25.f, 0.f, SteerAngle * 9.f)); }
}

// ------------------------------------------------------------------ traffic

void AHeistVehicle::SetFarLOD(bool bFar)
{
	if (bFar == bFarLOD || !FarProxy) { return; }
	bFarLOD = bFar;
	FarProxy->SetVisibility(bFar);
	Body->SetVisibility(!bFar);
	for (UStaticMeshComponent* C : Wheels) { if (C) { C->SetVisibility(!bFar); } }
	for (UStaticMeshComponent* C : DoorMeshes) { if (C) { C->SetVisibility(!bFar); } }
	if (SteeringWheel) { SteeringWheel->SetVisibility(!bFar); }
	if (NpcDriverMesh && bFar) { NpcDriverMesh->SetVisibility(false); }
}

void AHeistVehicle::SetInTraffic(bool bOn)
{
	bInTraffic = bOn;
	if (bOn) { StopSimulating(); }
	else
	{
		TrafficSpeed = 0.f;
		Box->ComponentVelocity = FVector::ZeroVector;
		SetBrakeLights(false);
		SetFarLOD(false);
	}
	UpdateTickNeed();
}

void AHeistVehicle::SetTrafficPose(const FVector& BoxCentre, const FRotator& Rotation, float Speed, float SteerDeg, bool bBrake, bool bDetail, float Dt)
{
	SetActorLocationAndRotation(BoxCentre, Rotation, false, nullptr, ETeleportType::None);
	TrafficSpeed = Speed;
	Box->ComponentVelocity = Rotation.Vector() * Speed;     // GetVelocity() for prompts and other drivers
	SetBrakeLights(bBrake);
	if (NpcDriverMesh) { NpcDriverMesh->SetVisibility(Seat == EHeistSeat::Npc && bDetail); }
	if (!bDetail || !Spec) { return; }
	SteerAngle = SteerDeg;
	for (int32 i = 0; i < Wheels.Num() && i < WheelStates.Num(); ++i)
	{
		FWheelState& W = WheelStates[i];
		W.Spin = FMath::Fmod(W.Spin + FMath::RadiansToDegrees(Speed / FMath::Max(Spec->WheelRadius, 10.f)) * Dt, 360.f);
		Wheels[i]->SetRelativeRotation(FRotator(-W.Spin, Spec->Wheels[i].X > 0.f ? SteerDeg : 0.f, 0.f));
	}
	if (SteeringWheel) { SteeringWheel->SetRelativeRotation(FRotator(-25.f, 0.f, SteerDeg * 9.f)); }
}

void AHeistVehicle::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
	// The player's car hitting a traffic car knocks it out of traffic: it becomes a physics car.
	if (Seat == EHeistSeat::Player)
	{
		if (AHeistVehicle* V = Cast<AHeistVehicle>(Other); V && V->IsInTraffic())
		{
			if (UHeistTrafficSubsystem* T = UHeistTrafficSubsystem::Get(this)) { T->BumpCar(V); }
		}
	}
}

#if !UE_BUILD_SHIPPING
int32 AHeistVehicle::DevWheelsOnGround() const
{
	return WheelsGrounded();
}
#endif

int32 AHeistVehicle::WheelsGrounded() const
{
	int32 N = 0;
	for (const FWheelState& W : WheelStates) { N += W.bGrounded ? 1 : 0; }
	return N;
}

#undef LOCTEXT_NAMESPACE
