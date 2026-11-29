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
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"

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
	// The vault level (Tools/City/vault_kit.py): ORIGIN in city metres; local x east, y north, z up.
	const FVector VaultOrigin(-592.0, 180.0, -40.0);
	const FVector2D KioskFront(-595.0, 197.1);
	const FVector2D DrainExit(-600.0, 101.5);
	FString CityMesh(const TCHAR* Name) { return FString::Printf(TEXT("/Game/Art/City/Meshes/%s/StaticMeshes/%s.%s"), Name, Name, Name); }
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

AHeistVaultDoor::AHeistVaultDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(GetRootComponent());
	Door = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Door"));
	Door->SetupAttachment(Hinge);
	Wheel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wheel"));
	Wheel->SetupAttachment(Door);
	Wheel->SetRelativeLocation(FVector(175.f, -37.f, 0.f));      // the door's centre, on its face
	Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Door->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *HeistStage::CityMesh(TEXT("SM_Vault_DoorBig"))));
	Wheel->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *HeistStage::CityMesh(TEXT("SM_Vault_WheelBig"))));
}

void AHeistVaultDoor::SetOpen(bool bOpen, bool bInstant)
{
	if (bOpen == bWantOpen && !bInstant) { return; }
	bWantOpen = bOpen;
	Time = bInstant ? 10.f : 0.f;
}

void AHeistVaultDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	// Open: the wheel spins for a second, then the door swings 100 degrees into the antechamber.
	const float WantSwing = bWantOpen ? FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp((Time - 1.0f) / 2.2f, 0.f, 1.f), 2.2f) : 0.f;
	Swing = bWantOpen ? WantSwing : FMath::FInterpConstantTo(Swing, 0.f, DeltaSeconds, 0.5f);
	if (bWantOpen && Time < 1.3f) { WheelAngle += DeltaSeconds * 540.f * FMath::Sin(FMath::Clamp(Time / 1.3f, 0.f, 1.f) * PI); }
	Hinge->SetRelativeRotation(FRotator(0.f, -100.f * Swing, 0.f));
	Wheel->SetRelativeRotation(FRotator(WheelAngle, 0.f, 0.f));     // about the door's axis (Y)
}

FVector AHeistStoryStage::VaultLocal(double X, double Y, double Z)
{
	return CityToWorld(HeistStage::VaultOrigin.X + X, HeistStage::VaultOrigin.Y + Y, (HeistStage::VaultOrigin.Z + Z) * 100.0);
}

void AHeistStoryStage::RefreshVaultLevel()
{
	using namespace HeistStage;
	UHeistStorySubsystem* S = Story();
	if (!S) { return; }
	UWorld* W = GetWorld();
	if (!bVaultLevelBuilt)
	{
		bVaultLevelBuilt = true;
		auto Usable = [this, W](const TCHAR* Key, const TCHAR* Id, const FText& Prompt, const FVector& At, bool bObjective) -> AHeistUsableActor*
		{
			const FTransform X(FRotator::ZeroRotator, At);
			AHeistUsableActor* U = W->SpawnActorDeferred<AHeistUsableActor>(AHeistUsableActor::StaticClass(), X, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!U) { return nullptr; }
			U->UsableId = FName(Id);
			U->Prompt = Prompt;
			U->bObjectiveOnly = bObjective;
			U->FinishSpawning(X);
			U->SetActorEnableCollision(false);
			Things.Add(FName(Key), U);
			return U;
		};
		const FVector TopLanding = VaultLocal(0.0, 16.6, 4.5) + FVector(0.f, 0.f, CapsuleLift + 5.f);
		// Into the vault level: the head-house door on the forecourt, while the job is on.
		FVector KioskGround = CityToWorld(KioskFront.X, KioskFront.Y, 0.0);
		if (AHeistUsableActor* U = Usable(TEXT("VaultHatch"), TEXT("VaultHatch"), LOCTEXT("Hatch", "Take the service stairs down"), KioskGround + FVector(0.f, 0.f, 100.f), false))
		{
			U->RequiredFlag = TEXT("Heist_Open");
			U->bTeleports = true;
			U->TeleportLocation = TopLanding;
			U->TeleportYaw = 90.f;             // facing south, down the stairs
		}
		if (AHeistUsableActor* U = Usable(TEXT("StairsUp"), TEXT("StairsUp"), LOCTEXT("Up", "Back up to the forecourt"), VaultLocal(0.0, 18.2, 4.5) + FVector(0.f, 0.f, 110.f), false))
		{
			U->bTeleports = true;
			U->TeleportLocation = KioskGround + FVector(0.f, 250.f, CapsuleLift + 20.f);
			U->TeleportYaw = 90.f;
		}
		if (AHeistUsableActor* U = Usable(TEXT("VaultDoor"), TEXT("VaultDoor"), LOCTEXT("Crack", "Crack the vault"), VaultLocal(0.0, -13.5, 1.4), true)) { U->bSafeCrack = true; }
		if (AHeistUsableActor* U = Usable(TEXT("LootCrown"), TEXT("Loot"), LOCTEXT("TakeCrown", "Take the Delphine Crown"), VaultLocal(0.0, -18.15, 1.3), true))
		{
			U->ChoiceDecision = TEXT("Vault_Take");
			U->ChoiceValue = TEXT("Crown");
		}
		if (AHeistUsableActor* U = Usable(TEXT("LootLedger"), TEXT("Loot"), LOCTEXT("TakeLedger", "Take Varga's ledger"), VaultLocal(2.6, -20.45, 1.1), true))
		{
			U->ChoiceDecision = TEXT("Vault_Take");
			U->ChoiceValue = TEXT("Ledger");
		}
		if (AHeistUsableActor* U = Usable(TEXT("TunnelExit"), TEXT("TunnelExit"), LOCTEXT("Climb", "Climb out through the storm drain"), VaultLocal(7.0, -83.8, 4.5) + FVector(0.f, 0.f, 120.f), true))
		{
			U->bTeleports = true;
			U->TeleportLocation = CityToWorld(DrainExit.X, DrainExit.Y, 0.0) + FVector(0.f, 0.f, CapsuleLift + 30.f);
			U->TeleportYaw = -90.f;            // facing north, back toward the Pavilion
		}
		// The door, the bars across the tunnel, the crown and the ledger case.
		VaultDoor = W->SpawnActor<AHeistVaultDoor>(AHeistVaultDoor::StaticClass(), FTransform(FRotator::ZeroRotator, VaultLocal(-1.75, -14.05, 1.8)));
		auto Prop = [W](const TCHAR* Mesh, const FVector& At, bool bCollide) -> AStaticMeshActor*
		{
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, At));
			if (!A) { return nullptr; }
			A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *CityMesh(Mesh)));
			A->GetStaticMeshComponent()->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
			return A;
		};
		TunnelGate = Prop(TEXT("SM_Vault_TunnelGate"), VaultLocal(4.15, -18.5, 0.0), true);
		CrownProp = Prop(TEXT("SM_Vault_Crown"), VaultLocal(0.0, -18.8, 1.025), false);
		LedgerProp = Prop(TEXT("SM_Vault_LedgerCase"), VaultLocal(2.6, -21.0, 0.9), false);
		// Lamps: the power is cut on the night, so the emergency circuit (red) and the vault's own gold.
		auto Lamp = [W](const FVector& At, const FLinearColor& Color, float Candela, float Radius, bool bShadows)
		{
			APointLight* L = W->SpawnActor<APointLight>(APointLight::StaticClass(), FTransform(FRotator::ZeroRotator, At));
			if (!L) { return; }
			UPointLightComponent* C = Cast<UPointLightComponent>(L->GetLightComponent());
			C->SetMobility(EComponentMobility::Movable);
			C->SetIntensityUnits(ELightUnits::Candelas);
			C->SetIntensity(Candela);
			C->SetLightColor(Color);
			C->SetAttenuationRadius(Radius);
			C->SetCastShadows(bShadows);
		};
		// The city's exposure is set for daylight, so the lamps are bright enough to read the room by.
		const FLinearColor Red(1.f, 0.28f, 0.14f), Amber(1.f, 0.6f, 0.32f), Gold(1.f, 0.74f, 0.42f), Cold(0.6f, 0.75f, 1.f);
		const float K = 7.f;
		Lamp(VaultLocal(0.0, 16.5, 7.2), Red, 60.f * K, 1100.f, true);
		Lamp(VaultLocal(0.0, 9.0, 4.5), Red, 45.f * K, 1000.f, false);
		Lamp(VaultLocal(0.0, 5.0, 2.2), Amber, 25.f * K, 700.f, false);
		Lamp(VaultLocal(0.0, 0.0, 2.8), Amber, 30.f * K, 800.f, false);
		Lamp(VaultLocal(-2.5, -8.0, 4.2), Red, 55.f * K, 1100.f, true);
		Lamp(VaultLocal(3.6, -7.0, 1.6), Cold, 15.f * K, 500.f, false);       // the guard's monitors
		Lamp(VaultLocal(0.0, -11.5, 4.0), Amber, 45.f * K, 900.f, false);
		Lamp(VaultLocal(0.0, -18.8, 3.4), Gold, 90.f * K, 1000.f, true);
		Lamp(VaultLocal(-2.5, -20.5, 3.0), Gold, 45.f * K, 800.f, false);
		Lamp(VaultLocal(2.5, -20.5, 3.0), Gold, 40.f * K, 800.f, false);
		Lamp(VaultLocal(0.0, -16.0, 3.0), Gold, 35.f * K, 700.f, false);
		for (double Y = -24.0; Y > -75.0; Y -= 10.0) { Lamp(VaultLocal(7.0, Y, 2.2), Red, 26.f * K, 800.f, false); }
		Lamp(VaultLocal(7.0, -79.0, 6.8), Red, 45.f * K, 1000.f, false);
		Lamp(VaultLocal(7.0, -83.0, 7.0), Cold, 30.f * K, 700.f, false);       // street light through the drain grate
		// Indoors: the city's sky light stays out.
		AHeistInteriorVolume* V = W->SpawnActor<AHeistInteriorVolume>(AHeistInteriorVolume::StaticClass(), FTransform(FRotator::ZeroRotator, VaultLocal(1.5, -33.0, 3.5)));
		if (V && V->Box)
		{
			V->InteriorSkyScale = 0.02f;
			V->Box->SetBoxExtent(FVector(1100.f, 5400.f, 700.f));
		}
	}
	// Open while the job is on: the head-house door; after the dial: the vault door; after the loot: the tunnel.
	const FHeistMissionDef* M = S->GetActiveMission();
	const bool bJob = M && M->Id == TEXT("C4_MeridianJob");
	const int32 Step = S->GetState().MissionStep;
	const bool bJobDone = S->GetState().CompletedMissions.Contains(TEXT("C4_MeridianJob"));
	if (bJob && Step >= 8 && Step <= 10) { S->SetFlag(TEXT("Heist_Open")); } else { S->ClearFlag(TEXT("Heist_Open")); }
	const bool bDoorOpen = bJobDone || (bJob && Step >= 9);
	if (VaultDoor && VaultDoor->IsOpen() != bDoorOpen) { VaultDoor->SetOpen(bDoorOpen, !(bJob && Step == 9)); }
	const bool bGateOpen = bJobDone || (bJob && Step >= 10);
	if (TunnelGate)
	{
		TunnelGate->SetActorHiddenInGame(bGateOpen);
		TunnelGate->SetActorEnableCollision(!bGateOpen);
	}
	const FName Took = S->GetDecision(TEXT("Vault_Take"));
	if (CrownProp) { CrownProp->SetActorHiddenInGame(Took == TEXT("Crown")); }
	if (LedgerProp) { LedgerProp->SetActorHiddenInGame(Took == TEXT("Ledger")); }
}

void AHeistStoryStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateStorm(DeltaSeconds);
	if ((NextCheck -= DeltaSeconds) > 0.f) { return; }
	NextCheck = 0.25f;
	Refresh();
	RefreshVaultLevel();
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
