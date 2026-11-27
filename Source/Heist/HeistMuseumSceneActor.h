#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HeistMuseumSceneActor.generated.h"

class UCameraComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/** The playable draft's campaign backdrop: a guarded museum gallery and crown display. */
UCLASS()
class HEIST_API AHeistMuseumSceneActor : public AActor
{
	GENERATED_BODY()

public:
	AHeistMuseumSceneActor();
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() UCameraComponent* Camera;
	UPROPERTY() UPointLightComponent* AlarmLight;
	UPROPERTY() UStaticMeshComponent* Crown;
	float Time = 0.f;
};
