#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HeistInteractionSubsystem.generated.h"

/**
 * Registry of interactable actors (NPCs, doors, usable objects) in the current world.
 * The player controller scans only these each frame instead of every actor in the map.
 */
UCLASS()
class HEIST_API UHeistInteractionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(AActor* Actor) { if (Actor) { Actors.AddUnique(Actor); } }
	void Unregister(AActor* Actor) { Actors.RemoveSingleSwap(Actor); }
	const TArray<TWeakObjectPtr<AActor>>& Get() const { return Actors; }

	static void RegisterActor(AActor* Actor)
	{
		if (UWorld* W = Actor ? Actor->GetWorld() : nullptr)
		{
			if (UHeistInteractionSubsystem* S = W->GetSubsystem<UHeistInteractionSubsystem>()) { S->Register(Actor); }
		}
	}
	static void UnregisterActor(AActor* Actor)
	{
		if (UWorld* W = Actor ? Actor->GetWorld() : nullptr)
		{
			if (UHeistInteractionSubsystem* S = W->GetSubsystem<UHeistInteractionSubsystem>()) { S->Unregister(Actor); }
		}
	}

private:
	TArray<TWeakObjectPtr<AActor>> Actors;
};
