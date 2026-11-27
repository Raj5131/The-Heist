#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HeistCivilian.generated.h"

class AHeistVehicle;

/**
 * A passer-by with no story: for now, a driver who has just been pulled out of their car. Climbs
 * out along the car's get-out path (the same clip Eli uses), then runs from whoever took the car,
 * steering around walls, slows to a walk once safe and removes itself when far away and unseen.
 */
UCLASS()
class HEIST_API AHeistCivilian : public ACharacter
{
	GENERATED_BODY()

public:
	AHeistCivilian(const FObjectInitializer& ObjectInitializer);
	virtual void Tick(float DeltaSeconds) override;

	void SetTint(const FLinearColor& Tint);
	/** Dresses the civilian as one of the people (HeistPeople); false if that body is missing. */
	bool SetBody(FName PersonId);
	void BeginExitVehicle(AHeistVehicle* Vehicle, AActor* Threat);
	bool IsFleeing() const { return State == EState::Fleeing; }

private:
	enum class EState : uint8 { Idle, Exiting, Fleeing, Calm };
	void PlaceMeshAt(const FTransform& MeshWorld);
	void UpdateFlee(float Dt);

	EState State = EState::Idle;
	TWeakObjectPtr<AHeistVehicle> FromVehicle;
	TWeakObjectPtr<AActor> Threat;
	float StateTime = 0.f;
	float LifeTime = 0.f;
	FVector FleeDir = FVector::ForwardVector;
};
