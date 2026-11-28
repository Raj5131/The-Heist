#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HeistVaultBackdropActor.generated.h"

class UCameraComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;
class USkyLightComponent;

/**
 * Start-screen vault built from the Blender scene (Content/Art/VaultStartScreen).
 * Idle: the lock wheel rocks, the ceiling bars flicker and the camera drifts.
 * BeginUnlock(): the dial turns, the wheel spins, the bolts retract and the door swings open.
 */
UCLASS()
class HEIST_API AHeistVaultBackdropActor : public AActor
{
	GENERATED_BODY()

public:
	AHeistVaultBackdropActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Spin the wheel and swing the door open. Takes about UnlockDuration seconds. */
	void BeginUnlock();
	static constexpr float UnlockDuration = 3.2f;
	/** Set before BeginPlay when used inside the city (the heist cut-away): no sky light of its own,
	 *  so the city's sky light stays the only one. */
	bool bInWorld = false;

private:
	UPROPERTY() UCameraComponent* Camera;
	UPROPERTY() USceneComponent* DoorPivot;
	UPROPERTY() UStaticMeshComponent* Door;
	UPROPERTY() UStaticMeshComponent* Wheel;
	UPROPERTY() UStaticMeshComponent* Dial;
	UPROPERTY() UStaticMeshComponent* Bolts;
	UPROPERTY() UStaticMeshComponent* LightBars;
	UPROPERTY() UPointLightComponent* StripLights[2];
	UPROPERTY() UPointLightComponent* VaultGlow;
	UPROPERTY() USkyLightComponent* SkyCapture;
	UPROPERTY() TArray<UMaterialInstanceDynamic*> StripMaterials;
	UPROPERTY() class UPostProcessComponent* Mood;

	float Time = 0.f;
	float UnlockTime = -1.f;
	float WheelAngle = 0.f;
	float DialAngle = 0.f;
};
