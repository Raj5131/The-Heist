#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HeistStoryStage.generated.h"

class AHeistNPC;
class AHeistUsableActor;
class AHeistVaultBackdropActor;
class UHeistStorySubsystem;

/** The vault door under the Pavilion: the wheel spins, the bolts let go and the door swings into the antechamber. */
UCLASS()
class HEIST_API AHeistVaultDoor : public AActor
{
	GENERATED_BODY()

public:
	AHeistVaultDoor();
	virtual void Tick(float DeltaSeconds) override;
	void SetOpen(bool bOpen, bool bInstant);
	bool IsOpen() const { return bWantOpen; }

private:
	UPROPERTY() TObjectPtr<USceneComponent> Hinge;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Door;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Wheel;
	bool bWantOpen = false;
	float Time = 0.f;
	float Swing = 0.f;
	float WheelAngle = 0.f;
};

/**
 * Chapters 4 and 5 in the city, without rebuilding it: the people who only appear late in the story
 * (Detective Bell, Celeste Varga, the buyer), the objects of the heist (the breaker, the service
 * stairs down to the vault), people moved for a scene (Mara at the gala, Bell at the tower), and the
 * vault under the Pavilion for the cut-away. Spawned by the world game mode; checks the story twice
 * a second and puts everyone where the current step needs them.
 */
UCLASS()
class HEIST_API AHeistStoryStage : public AActor
{
	GENERATED_BODY()

public:
	AHeistStoryStage();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	static AHeistStoryStage* Get(const UObject* WorldContext);

	/** The vault under the Pavilion (built for the cut-away, high above the city where nothing else is). */
	AHeistVaultBackdropActor* ShowVault();
	void HideVault();
	AHeistVaultBackdropActor* GetVault() const { return Vault; }

	/** City metres (x east, y north) to world centimetres at height Z (cm). */
	static FVector CityToWorld(double X, double Y, double Z = 0.0) { return FVector(X * 100.0, -Y * 100.0, Z); }

private:
	void Refresh();
	/** The vault level 40 m under the forecourt (built by Tools/City/vault_kit.py): its objects, lamps and the
	 *  door, gate, crown and ledger that change as the job goes. */
	void RefreshVaultLevel();
	static FVector VaultLocal(double X, double Y, double Z);
	void UpdateStorm(float DeltaSeconds);
	bool GroundAt(const FVector2D& CityXY, FVector& OutWorld) const;
	UHeistStorySubsystem* Story() const;

	struct FPerson { FName Id; FText Name; FVector2D Home; float Yaw; };
	struct FThing { FName Id; FText Prompt; const TCHAR* Mesh; FVector2D At; float Yaw; };

	UPROPERTY() TMap<FName, TObjectPtr<AHeistNPC>> People;
	UPROPERTY() TMap<FName, TObjectPtr<AHeistUsableActor>> Things;
	UPROPERTY() TObjectPtr<AHeistVaultBackdropActor> Vault;
	/** Where map-placed people (Mara) stand when the story isn't moving them. */
	TMap<FName, TPair<FVector, FRotator>> PlacedHomes;
	float NextCheck = 0.f;
	UPROPERTY() TObjectPtr<AHeistVaultDoor> VaultDoor;
	UPROPERTY() TObjectPtr<class AStaticMeshActor> TunnelGate;
	UPROPERTY() TObjectPtr<class AStaticMeshActor> CrownProp;
	UPROPERTY() TObjectPtr<class AStaticMeshActor> LedgerProp;
	bool bVaultLevelBuilt = false;
	UPROPERTY() TObjectPtr<class UPostProcessComponent> Storm;
	float StormWeight = 0.f;
	TMap<TWeakObjectPtr<class UDirectionalLightComponent>, float> SunBase;
};
