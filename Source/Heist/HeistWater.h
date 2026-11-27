#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HeistWater.generated.h"

class UBoxComponent;

/**
 * A box of swimmable water (the bay, the channels around the city). The top of the box is the
 * water surface. Placed by Tools/City/BuildPortAlamar.py; always loaded. The player character asks
 * FindWaterAt() each frame instead of relying on brush volumes, so the boxes need no geometry.
 */
UCLASS()
class HEIST_API AHeistWaterBody : public AActor
{
	GENERATED_BODY()

public:
	AHeistWaterBody();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Water") UBoxComponent* Bounds;

	/** True when Point lies inside any water body; OutSurfaceZ is that body's surface height. */
	static bool FindWaterAt(const UWorld* World, const FVector& Point, float& OutSurfaceZ);
};
