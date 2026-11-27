#include "HeistMuseumSceneActor.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AHeistMuseumSceneActor::AHeistMuseumSceneActor()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("MuseumRoot"));
	SetRootComponent(Root);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("MuseumCamera"));
	Camera->SetupAttachment(Root);
	Camera->SetRelativeLocation(FVector(-1250.f, -850.f, 370.f));
	Camera->SetRelativeRotation(FRotator(-9.f, 34.f, 0.f));
	Camera->FieldOfView = 56.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	UStaticMesh* Cube = CubeMesh.Object;

	auto AddCube = [this, Cube](const TCHAR* Name, FVector Position, FVector Scale)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Cube);
		Part->SetRelativeLocation(Position);
		Part->SetRelativeScale3D(Scale);
		Part->SetMobility(EComponentMobility::Movable);
		return Part;
	};
	auto AddMesh = [this](const TCHAR* Name, UStaticMesh* Mesh, FVector Position, FVector Scale)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Mesh);
		Part->SetRelativeLocation(Position);
		Part->SetRelativeScale3D(Scale);
		Part->SetMobility(EComponentMobility::Movable);
		return Part;
	};

	// A gallery with enough depth to read beneath the strategy interface.
	AddCube(TEXT("GalleryFloor"), FVector(250.f, 0.f, -100.f), FVector(23.f, 17.f, 0.30f));
	AddCube(TEXT("GalleryCeiling"), FVector(250.f, 0.f, 750.f), FVector(23.f, 17.f, 0.20f));
	AddCube(TEXT("GalleryBackWall"), FVector(850.f, 0.f, 320.f), FVector(0.25f, 17.f, 8.f));
	AddCube(TEXT("GalleryLeftWall"), FVector(250.f, -850.f, 320.f), FVector(17.f, 0.20f, 8.f));
	AddCube(TEXT("GalleryRightWall"), FVector(250.f, 850.f, 320.f), FVector(17.f, 0.20f, 8.f));

	// Crown display: plinth, glass-case frame, and an abstract crown made of cones/spheres.
	AddCube(TEXT("CentralPlinth"), FVector(260.f, 0.f, 0.f), FVector(2.2f, 2.2f, 1.0f));
	AddCube(TEXT("CaseTop"), FVector(260.f, 0.f, 430.f), FVector(2.3f, 2.3f, 0.08f));
	for (int32 X : {-1, 1}) for (int32 Y : {-1, 1})
	{
		AddCube(*FString::Printf(TEXT("CaseCorner_%d_%d"), X, Y), FVector(260.f + X * 205.f, Y * 205.f, 225.f), FVector(0.05f, 0.05f, 2.1f));
	}
	Crown = AddMesh(TEXT("MeridianCrownCore"), SphereMesh.Object, FVector(260.f, 0.f, 285.f), FVector(0.85f, 0.85f, 0.48f));
	for (int32 i = -2; i <= 2; ++i)
	{
		AddMesh(*FString::Printf(TEXT("CrownPoint%d"), i), ConeMesh.Object, FVector(260.f, i * 48.f, 355.f - FMath::Abs(i) * 12.f), FVector(0.22f, 0.22f, 0.48f));
	}

	// Peripheral display cases and discreet security-laser beams.
	for (int32 i = 0; i < 3; ++i)
	{
		const float Y = -570.f + i * 570.f;
		AddCube(*FString::Printf(TEXT("SideCase%d"), i), FVector(530.f, Y, 70.f), FVector(1.4f, 1.4f, 0.70f));
		AddCube(*FString::Printf(TEXT("LaserA%d"), i), FVector(40.f + i * 180.f, Y, 210.f), FVector(0.06f, 7.5f, 0.035f));
	}

	UPointLightComponent* GalleryLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GalleryLight"));
	GalleryLight->SetupAttachment(Root);
	GalleryLight->SetRelativeLocation(FVector(50.f, 0.f, 630.f));
	GalleryLight->SetIntensity(5200.f);
	GalleryLight->SetAttenuationRadius(2600.f);
	GalleryLight->SetLightColor(FLinearColor(0.34f, 0.48f, 0.82f));

	AlarmLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AlarmLight"));
	AlarmLight->SetupAttachment(Root);
	AlarmLight->SetRelativeLocation(FVector(540.f, -620.f, 520.f));
	AlarmLight->SetIntensity(4000.f);
	AlarmLight->SetAttenuationRadius(1250.f);
	AlarmLight->SetLightColor(FLinearColor(1.f, 0.06f, 0.02f));

	UPostProcessComponent* Mood = CreateDefaultSubobject<UPostProcessComponent>(TEXT("MuseumMood"));
	Mood->SetupAttachment(Root);
	Mood->bUnbound = true;
	Mood->Settings.bOverride_AutoExposureMethod = true;
	Mood->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	Mood->Settings.bOverride_AutoExposureBias = true;
	Mood->Settings.AutoExposureBias = 0.f;
	// Without this, manual exposure assumes a daylight camera and the gallery renders black.
	Mood->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Mood->Settings.AutoExposureApplyPhysicalCameraExposure = 0;
}

void AHeistMuseumSceneActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (AlarmLight)
	{
		AlarmLight->SetIntensity(2300.f + 3600.f * FMath::Square(0.5f + 0.5f * FMath::Sin(Time * 2.2f)));
	}
	if (Crown)
	{
		Crown->AddLocalRotation(FRotator(0.f, DeltaSeconds * 9.f, 0.f));
	}
}
