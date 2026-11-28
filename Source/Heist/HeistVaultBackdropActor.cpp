#include "HeistVaultBackdropActor.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace HeistVault
{
	// Imported by Tools/ImportStartScreenAssets.py from the Blender scene.
	const TCHAR* RoomMesh = TEXT("/Game/Art/VaultStartScreen/Meshes/SM_VaultRoom/StaticMeshes/SM_VaultRoom.SM_VaultRoom");
	const TCHAR* DoorMesh = TEXT("/Game/Art/VaultStartScreen/Meshes/SM_VaultDoor/StaticMeshes/SM_VaultDoor.SM_VaultDoor");
	const TCHAR* WheelMesh = TEXT("/Game/Art/VaultStartScreen/Meshes/SM_VaultWheel/StaticMeshes/SM_VaultWheel.SM_VaultWheel");
	const TCHAR* BarsMesh = TEXT("/Game/Art/VaultStartScreen/Meshes/SM_VaultLightBars/StaticMeshes/SM_VaultLightBars.SM_VaultLightBars");
	const TCHAR* ShroudMaterial = TEXT("/Game/Art/VaultStartScreen/Meshes/SM_VaultRoom/Materials/Dark_concrete.Dark_concrete");

	// Positions match the Blender layout (Unreal X = Blender X, Y = -Blender Y, Z = Blender Z; cm).
	const FVector DoorHinge(-360.f, -550.f, 380.f);
	const TCHAR* DialMesh = TEXT("/Game/Art/VaultStartScreen/Meshes/SM_VaultDial/StaticMeshes/SM_VaultDial.SM_VaultDial");
	const TCHAR* BoltsMesh = TEXT("/Game/Art/VaultStartScreen/Meshes/SM_VaultBolts/StaticMeshes/SM_VaultBolts.SM_VaultBolts");
	// Part pivots relative to the door hinge (see Tools/SplitVaultGLB.py).
	const FVector WheelOnDoor(360.f, 25.f, -40.f);
	const FVector DialOnDoor(545.f, -6.f, 95.f);
	const FVector BoltsOnDoor(360.f, -42.f, 0.f);
	const FVector CameraHome(0.f, 870.f, 380.f);
	const FRotator CameraAim(7.4f, -90.f, 0.f);
	constexpr float BaseEmissive = 9.36f;
	constexpr float StripCandela = 420.f;

	/** The 72-frame (24 fps) flicker keyed on each strip in Blender, as a 0..1 multiplier. */
	float StripFlicker(int32 Strip, float Seconds)
	{
		const float Frame = FMath::Fmod(Seconds * 24.f, 71.f) + 1.f;
		const float Keys[][2] = {
			{1.f, 12.f}, {21.f + Strip * 7.f, 12.f}, {24.f + Strip * 7.f, 1.8f}, {26.f + Strip * 7.f, 10.f},
			{49.f + Strip * 3.f, 12.f}, {51.f + Strip * 3.f, 0.8f}, {53.f + Strip * 3.f, 12.f}, {72.f, 12.f}};
		for (int32 i = 0; i + 1 < UE_ARRAY_COUNT(Keys); ++i)
		{
			if (Frame <= Keys[i + 1][0])
			{
				const float Alpha = (Frame - Keys[i][0]) / FMath::Max(0.01f, Keys[i + 1][0] - Keys[i][0]);
				return FMath::Lerp(Keys[i][1], Keys[i + 1][1], FMath::Clamp(Alpha, 0.f, 1.f)) / 12.f;
			}
		}
		return 1.f;
	}
}

AHeistVaultBackdropActor::AHeistVaultBackdropActor()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("VaultRoot"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RoomAsset(HeistVault::RoomMesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DoorAsset(HeistVault::DoorMesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WheelAsset(HeistVault::WheelMesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DialAsset(HeistVault::DialMesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BoltsAsset(HeistVault::BoltsMesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BarsAsset(HeistVault::BarsMesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShroudAsset(HeistVault::ShroudMaterial);

	auto AddMesh = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& At)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Mesh);
		Part->SetRelativeLocation(At);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Part;
	};

	AddMesh(TEXT("Room"), Root, RoomAsset.Object, FVector::ZeroVector);
	LightBars = AddMesh(TEXT("LightBars"), Root, BarsAsset.Object, FVector::ZeroVector);
	LightBars->CastShadow = false;

	DoorPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DoorHinge"));
	DoorPivot->SetupAttachment(Root);
	DoorPivot->SetMobility(EComponentMobility::Movable);
	DoorPivot->SetRelativeLocation(HeistVault::DoorHinge);
	Door = AddMesh(TEXT("Door"), DoorPivot, DoorAsset.Object, FVector::ZeroVector);
	Wheel = AddMesh(TEXT("Wheel"), Door, WheelAsset.Object, HeistVault::WheelOnDoor);
	Dial = AddMesh(TEXT("Dial"), Door, DialAsset.Object, HeistVault::DialOnDoor);
	Bolts = AddMesh(TEXT("LockingBolts"), Door, BoltsAsset.Object, HeistVault::BoltsOnDoor);

	// The Blender room is open toward the camera. A double-sided dark box closes it so
	// the host level's sun, sky and landscape never leak into the shot.
	UStaticMeshComponent* Shroud = AddMesh(TEXT("Shroud"), Root, CubeAsset.Object, FVector(0.f, 100.f, 380.f));
	Shroud->SetRelativeScale3D(FVector(24.f, 28.f, 13.f));
	if (ShroudAsset.Object) { Shroud->SetMaterial(0, ShroudAsset.Object); }

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("VaultCamera"));
	Camera->SetupAttachment(Root);
	Camera->SetRelativeLocation(HeistVault::CameraHome);
	Camera->SetRelativeRotation(HeistVault::CameraAim);
	Camera->FieldOfView = 62.f; // Blender's 30 mm lens on a 36 mm sensor.

	auto AddLight = [this, Root](const TCHAR* Name, const FVector& At, float Candela, const FLinearColor& Color, float Radius)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
		Light->SetupAttachment(Root);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeLocation(At);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Candela;
		Light->SetLightColor(Color);
		Light->AttenuationRadius = Radius;
		Light->SourceRadius = 40.f;
		Light->ContactShadowLength = 0.04f; // grounds bolts, seams and the wheel in tight shadow
		return Light;
	};
	// Same practical lights as the Blender scene: two strip spills, a cold door fill, two rims.
	StripLights[0] = AddLight(TEXT("StripSpillFront"), FVector(0.f, 180.f, 640.f), HeistVault::StripCandela, FLinearColor(0.56f, 0.70f, 0.80f), 1800.f);
	StripLights[1] = AddLight(TEXT("StripSpillBack"), FVector(0.f, -220.f, 640.f), HeistVault::StripCandela, FLinearColor(0.56f, 0.70f, 0.80f), 1800.f);
	for (UPointLightComponent* Strip : StripLights)
	{
		// Capsule-shaped source the length of the tube: long, realistic streak highlights on steel.
		Strip->SourceRadius = 6.f;
		Strip->SourceLength = 820.f;
	}
	AddLight(TEXT("DoorFill"), FVector(0.f, -80.f, 480.f), 520.f, FLinearColor(0.12f, 0.20f, 0.29f), 1600.f);
	AddLight(TEXT("LeftRim"), FVector(-580.f, 120.f, 340.f), 160.f, FLinearColor(0.06f, 0.11f, 0.18f), 1200.f)->CastShadows = false;
	AddLight(TEXT("RightRim"), FVector(580.f, 120.f, 340.f), 160.f, FLinearColor(0.06f, 0.11f, 0.18f), 1200.f)->CastShadows = false;
	// Warm light that floods out as the door swings open.
	VaultGlow = AddLight(TEXT("VaultGlow"), FVector(-60.f, -470.f, 390.f), 0.f, FLinearColor(1.f, 0.62f, 0.25f), 1500.f);
	VaultGlow->CastShadows = false;

	// Captures the vault interior once so the steel has a real environment to reflect
	// (Lumen is off for memory, so without this metal reflects only the screen).
	USkyLightComponent* Reflections = CreateDefaultSubobject<USkyLightComponent>(TEXT("VaultReflections"));
	Reflections->SetupAttachment(Root);
	Reflections->SetMobility(EComponentMobility::Movable);
	Reflections->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	Reflections->SetRelativeLocation(FVector(0.f, 200.f, 380.f));
	Reflections->Intensity = 0.3f;
	Reflections->bLowerHemisphereIsBlack = false;
	SkyCapture = Reflections;

	Mood = CreateDefaultSubobject<UPostProcessComponent>(TEXT("VaultMood"));
	Mood->SetupAttachment(Root);
	Mood->bUnbound = true;
	FPostProcessSettings& S = Mood->Settings;
	// Fixed exposure. Physical-camera exposure is off: with it on (the default) the
	// manual exposure assumes a daylight camera and the dim vault rendered black.
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = 0;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = -2.7f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 0.6f;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.55f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = 0.12f;
	S.bOverride_AmbientOcclusionIntensity = true;
	S.AmbientOcclusionIntensity = 0.75f;
	S.bOverride_AmbientOcclusionRadius = true;
	S.AmbientOcclusionRadius = 120.f;
	S.bOverride_SceneFringeIntensity = true;
	S.SceneFringeIntensity = 0.35f; // faint lens chromatic aberration
	S.bOverride_BloomThreshold = true;
	S.BloomThreshold = 1.2f;
}

void AHeistVaultBackdropActor::BeginPlay()
{
	Super::BeginPlay();
	if (bInWorld && SkyCapture)
	{
		SkyCapture->DestroyComponent();
		SkyCapture = nullptr;
		// The city's sky light reaches in here (no occlusion without Lumen): keep the room to its own lamps.
		if (Mood)
		{
			Mood->Priority = 10.f;
			Mood->Settings.bOverride_IndirectLightingIntensity = true;
			Mood->Settings.IndirectLightingIntensity = 0.04f;
		}
	}
	if (SkyCapture)
	{
		// Recapture once the meshes are streamed in and lit.
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]() { if (SkyCapture) { SkyCapture->RecaptureSky(); } }), 0.5f, false);
	}
	if (LightBars)
	{
		for (int32 i = 0; i < LightBars->GetNumMaterials(); ++i)
		{
			StripMaterials.Add(LightBars->CreateAndSetMaterialInstanceDynamic(i));
		}
	}
}

void AHeistVaultBackdropActor::BeginUnlock()
{
	if (UnlockTime < 0.f) { UnlockTime = 0.f; }
}

void AHeistVaultBackdropActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;

	for (int32 i = 0; i < 2; ++i)
	{
		const float Flicker = HeistVault::StripFlicker(i, Time + i * 0.37f);
		if (StripLights[i]) { StripLights[i]->SetIntensity(HeistVault::StripCandela * (0.25f + 0.75f * Flicker)); }
		if (StripMaterials.IsValidIndex(i) && StripMaterials[i])
		{
			StripMaterials[i]->SetScalarParameterValue(TEXT("EmissiveStrength"), HeistVault::BaseEmissive * Flicker);
		}
	}

	float DoorOpen = 0.f;
	float PushIn = 0.f;
	float BoltsIn = 0.f;
	if (UnlockTime >= 0.f)
	{
		UnlockTime += DeltaSeconds;
		const float T = UnlockTime;
		// 0.0-0.9 s  dial the combination (right, left, right)
		// 0.7-1.7 s  spin the handle wheel
		// 1.3-1.8 s  locking bolts retract into the door
		// 1.75-3.2 s door swings open
		const float DialPhase = FMath::Clamp(T / 0.9f, 0.f, 1.f);
		const float DialDir = DialPhase < 0.4f ? 1.f : (DialPhase < 0.75f ? -1.f : 1.f);
		DialAngle += DeltaSeconds * DialDir * 620.f * FMath::Sin(DialPhase * PI);
		WheelAngle += DeltaSeconds * 900.f * FMath::Sin(FMath::Clamp((T - 0.7f) / 1.f, 0.f, 1.f) * PI);
		BoltsIn = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp((T - 1.3f) / 0.5f, 0.f, 1.f), 2.f);
		DoorOpen = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp((T - 1.75f) / 1.45f, 0.f, 1.f), 2.2f);
		PushIn = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(T / UnlockDuration, 0.f, 1.f), 2.f);
	}
	else
	{
		// Idle: someone is quietly testing the wheel and feeling out the dial.
		WheelAngle = 14.f * FMath::Sin(Time * 0.7f) + 4.f * FMath::Sin(Time * 2.3f);
		DialAngle = 40.f * FMath::Sin(Time * 0.35f) + 8.f * FMath::Sin(Time * 1.7f);
	}

	if (Wheel) { Wheel->SetRelativeRotation(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(WheelAngle))); }
	if (Dial) { Dial->SetRelativeRotation(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(DialAngle))); }
	// Radial scale about the door centre pulls every bolt back inside the door edge.
	if (Bolts) { const float R = 1.f - 0.12f * BoltsIn; Bolts->SetRelativeScale3D(FVector(R, 1.f, R)); }
	if (DoorPivot) { DoorPivot->SetRelativeRotation(FRotator(0.f, 78.f * DoorOpen, 0.f)); }
	if (VaultGlow) { VaultGlow->SetIntensity(1400.f * DoorOpen); }
	if (Camera)
	{
		const FVector Drift(18.f * FMath::Sin(Time * 0.23f), -12.f * FMath::Sin(Time * 0.17f), 8.f * FMath::Sin(Time * 0.31f));
		Camera->SetRelativeLocation(HeistVault::CameraHome + Drift * (1.f - PushIn) + FVector(0.f, -220.f * PushIn, -20.f * PushIn));
		Camera->SetRelativeRotation(HeistVault::CameraAim + FRotator(-4.f * PushIn, 0.4f * FMath::Sin(Time * 0.2f), 0.f));
	}
}
