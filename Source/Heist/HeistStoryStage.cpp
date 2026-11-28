#include "HeistStoryStage.h"

#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HeistStorySubsystem.h"
#include "HeistVaultBackdropActor.h"
#include "HeistWorldActors.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/DirectionalLight.h"

#define LOCTEXT_NAMESPACE "HeistStoryStage"

namespace HeistStage
{
	const TCHAR* CabinetMesh = TEXT("/Game/Art/City/Meshes/SM_CameraCabinet/StaticMeshes/SM_CameraCabinet.SM_CameraCabinet");
	const TCHAR* KeypadMesh = TEXT("/Game/Art/City/Meshes/SM_GateKeypad/StaticMeshes/SM_GateKeypad.SM_GateKeypad");
	// Spots in city metres (x east, y north); yaw is the facing, degrees counter-clockwise from east.
	const FVector2D BellPark(281.5, 165.5);
	const FVector2D BellTower(-446.0, 164.0);
	const FVector2D VargaTower(-446.5, 167.5);
	const FVector2D BuyerAlcazar(-557.0, 266.0);
	const FVector2D MaraGala(-591.0, 178.0);
	const FVector2D VaultAt(-625.0, 180.0);
	constexpr float CapsuleLift = 92.f;
}

AHeistStoryStage::AHeistStoryStage()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	// Gala night: Tropical Storm Ines over the bay. Darker, colder, flatter light.
	Storm = CreateDefaultSubobject<UPostProcessComponent>(TEXT("StormMood"));
	Storm->SetupAttachment(GetRootComponent());
	Storm->bUnbound = true;
	Storm->BlendWeight = 0.f;
	FPostProcessSettings& S = Storm->Settings;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = -1.6f;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(0.62f, 0.66f, 0.72f, 1.f);
	S.bOverride_ColorGain = true;
	S.ColorGain = FVector4(0.80f, 0.90f, 1.08f, 1.f);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.08f, 1.08f, 1.08f, 1.f);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.6f;
}

void AHeistStoryStage::UpdateStorm(float DeltaSeconds)
{
	// From the start of the job until you're on the boat: the storm is in.
	const UHeistStorySubsystem* S = Story();
	const FHeistMissionDef* M = S ? S->GetActiveMission() : nullptr;
	const bool bStorm = M && M->Id == TEXT("C4_MeridianJob") && S->GetState().MissionStep >= 1 && !Vault;
	StormWeight = FMath::FInterpConstantTo(StormWeight, bStorm ? 1.f : 0.f, DeltaSeconds, 0.25f);
	Storm->BlendWeight = StormWeight;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (!Sun) { continue; }
		const float* Base = SunBase.Find(Sun);
		if (!Base) { Base = &SunBase.Add(Sun, Sun->Intensity); }
		const float Want = *Base * FMath::Lerp(1.f, 0.18f, StormWeight);
		if (!FMath::IsNearlyEqual(Sun->Intensity, Want, 0.01f)) { Sun->SetIntensity(Want); }
	}
}

AHeistStoryStage* AHeistStoryStage::Get(const UObject* WorldContext)
{
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W) { return nullptr; }
	TActorIterator<AHeistStoryStage> It(W);
	return It ? *It : nullptr;
}

UHeistStorySubsystem* AHeistStoryStage::Story() const
{
	const UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UHeistStorySubsystem>() : nullptr;
}

void AHeistStoryStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateStorm(DeltaSeconds);
	if ((NextCheck -= DeltaSeconds) > 0.f) { return; }
	NextCheck = 0.5f;
	Refresh();
}

void AHeistStoryStage::EndPlay(const EEndPlayReason::Type Reason)
{
	HideVault();
	Super::EndPlay(Reason);
}

bool AHeistStoryStage::GroundAt(const FVector2D& CityXY, FVector& OutWorld) const
{
	// Only once the ground there has streamed in: a hit on the city's own static geometry. From just
	// above head height, so an awning or a tree over the spot isn't taken for the ground.
	const FVector Top = CityToWorld(CityXY.X, CityXY.Y, 400.0);
	FHitResult Hit;
	FCollisionQueryParams Q(TEXT("HeistStage"), false, this);
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Top, Top - FVector(0.f, 0.f, 5000.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q)) { return false; }
	OutWorld = Hit.ImpactPoint;
	return true;
}

void AHeistStoryStage::Refresh()
{
	UHeistStorySubsystem* S = Story();
	if (!S) { return; }
	using namespace HeistStage;

	// People who only matter late in the story.
	const FPerson Persons[] = {
		{ TEXT("Bell"), LOCTEXT("Bell", "Det. Marcus Bell"), BellPark, -90.f },
		{ TEXT("Varga"), LOCTEXT("Varga", "Celeste Varga"), VargaTower, 0.f },
		{ TEXT("Buyer"), LOCTEXT("Buyer", "Mr. Calloway"), BuyerAlcazar, 180.f },
	};
	for (const FPerson& P : Persons)
	{
		if (const TObjectPtr<AHeistNPC>* Have = People.Find(P.Id); Have && IsValid(*Have)) { continue; }
		FVector G;
		if (!GroundAt(P.Home, G)) { continue; }
		const FTransform X(FRotator(0.f, -P.Yaw, 0.f), G + FVector(0.f, 0.f, CapsuleLift));
		AHeistNPC* N = GetWorld()->SpawnActorDeferred<AHeistNPC>(AHeistNPC::StaticClass(), X, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!N) { continue; }
		N->NpcId = P.Id;
		N->DisplayName = P.Name;
		N->FinishSpawning(X);
		N->SetPresent(false);
		People.Add(P.Id, N);
	}

	// The heist's objects (only usable while their step is active, like the city's own story objects).
	const FThing Objects[] = {
		{ TEXT("Breaker"), LOCTEXT("Breaker", "Pull the breaker"), CabinetMesh, FVector2D(-607.5, 205.0), 90.f },
		{ TEXT("VaultHatch"), LOCTEXT("Hatch", "Take the service stairs down"), KeypadMesh, FVector2D(-595.0, 196.5), 0.f },
	};
	for (const FThing& T : Objects)
	{
		if (const TObjectPtr<AHeistUsableActor>* Have = Things.Find(T.Id); Have && IsValid(*Have)) { continue; }
		FVector G;
		if (!GroundAt(T.At, G)) { continue; }
		const FTransform X(FRotator(0.f, -T.Yaw, 0.f), G);
		AHeistUsableActor* U = GetWorld()->SpawnActorDeferred<AHeistUsableActor>(AHeistUsableActor::StaticClass(), X, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!U) { continue; }
		U->UsableId = T.Id;
		U->Prompt = T.Prompt;
		U->bObjectiveOnly = true;
		U->BodyMesh = LoadObject<UStaticMesh>(nullptr, T.Mesh);
		U->FinishSpawning(X);
		Things.Add(T.Id, U);
	}

	// Who is where right now.
	const FHeistMissionDef* M = S->GetActiveMission();
	const FName Active = M ? M->Id : NAME_None;
	const int32 Step = S->GetState().MissionStep;
	const int32 Chapter = S->GetState().Chapter;
	const bool bLedger = S->GetDecision(TEXT("Vault_Take")) == TEXT("Ledger");
	auto Stand = [this](AHeistNPC* N, const FVector2D& XY, float Yaw)
	{
		FVector G;
		if (!N || !GroundAt(XY, G)) { return; }
		const FVector L = G + FVector(0.f, 0.f, CapsuleLift);
		if (!N->GetHome().Equals(L, 30.f)) { N->SetHome(L, FRotator(0.f, -Yaw, 0.f)); }
	};
	if (AHeistNPC* Bell = People.FindRef(TEXT("Bell")))
	{
		Bell->SetPresent(Chapter >= 5);
		const bool bAtTower = bLedger && (Active == TEXT("C5_OpenWater") || S->IsStoryFinished());
		Stand(Bell, bAtTower ? BellTower : BellPark, bAtTower ? 90.f : -90.f);
	}
	if (AHeistNPC* Varga = People.FindRef(TEXT("Varga")))
	{
		Varga->SetPresent(Active == TEXT("C5_OpenWater") && bLedger);
	}
	if (AHeistNPC* Buyer = People.FindRef(TEXT("Buyer")))
	{
		Buyer->SetPresent(Chapter >= 5 && S->GetDecision(TEXT("Sale")) == TEXT("Self") && !S->IsStoryFinished());
	}
	// Mara works the gala on the night (if you went in the front), then goes back to the Alcazar.
	for (TActorIterator<AHeistNPC> It(GetWorld()); It; ++It)
	{
		AHeistNPC* N = *It;
		if (N->NpcId != TEXT("Mara")) { continue; }
		if (!PlacedHomes.Contains(N->NpcId)) { PlacedHomes.Add(N->NpcId, TPair<FVector, FRotator>(N->GetHome(), N->GetActorRotation())); }
		const bool bGala = Active == TEXT("C4_MeridianJob") && S->GetDecision(TEXT("Approach")) == TEXT("Gala") && Step <= 6;
		if (bGala) { Stand(N, MaraGala, 180.f); }
		else if (const TPair<FVector, FRotator>* Home = PlacedHomes.Find(N->NpcId); Home && !N->GetHome().Equals(Home->Key, 30.f)) { N->SetHome(Home->Key, Home->Value); }
	}
}

AHeistVaultBackdropActor* AHeistStoryStage::ShowVault()
{
	if (Vault) { return Vault; }
	const FTransform X(FRotator::ZeroRotator, CityToWorld(HeistStage::VaultAt.X, HeistStage::VaultAt.Y, 100000.0));
	Vault = GetWorld()->SpawnActorDeferred<AHeistVaultBackdropActor>(AHeistVaultBackdropActor::StaticClass(), X, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Vault)
	{
		Vault->bInWorld = true;
		Vault->FinishSpawning(X);
	}
	return Vault;
}

void AHeistStoryStage::HideVault()
{
	if (Vault) { Vault->Destroy(); }
	Vault = nullptr;
}

#undef LOCTEXT_NAMESPACE
