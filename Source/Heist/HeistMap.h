#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HeistMap.generated.h"

/** What a map point is. */
UENUM(BlueprintType)
enum class EHeistMapPointKind : uint8
{
	Npc,
	Area,
	Object
};

/** A place the map may need to mark (an NPC, a trigger area, a usable object), always known even
 *  when its part of the city has not streamed in. */
USTRUCT(BlueprintType)
struct FHeistMapPoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Name;
	/** World position (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) EHeistMapPointKind Kind = EHeistMapPointKind::Npc;
};

/** A straight street for routing: along world X (east-west) or Y, between Lo and Hi (cm). */
USTRUCT(BlueprintType)
struct FHeistMapStreet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bAlongX = true;
	/** The fixed coordinate (cm): world Y for a street along X, world X for one along Y. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float C = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Lo = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Hi = 0.f;
};

/**
 * Everything the minimap and the pause map need about the city: the map image's extent, the points
 * of interest and the street grid. One per city map, always loaded (placed by BuildPortAlamar.py).
 */
UCLASS()
class HEIST_API AHeistMapData : public AActor
{
	GENERATED_BODY()

public:
	AHeistMapData();

	UPROPERTY(EditAnywhere, Category = "Map") TArray<FHeistMapPoint> Points;
	UPROPERTY(EditAnywhere, Category = "Map") TArray<FHeistMapStreet> Streets;
	/** World rectangle (cm) the map image covers: X min/max, Y min/max. */
	UPROPERTY(EditAnywhere, Category = "Map") FBox2D WorldRect = FBox2D(FVector2D(-120000.f, -135000.f), FVector2D(130000.f, 115000.f));

	static AHeistMapData* Get(const UWorld* World);
	const FHeistMapPoint* FindPoint(FName Id) const;
	/** A route along the streets from A to B (world cm, XY), as a polyline including both ends. */
	TArray<FVector2D> Route(const FVector2D& From, const FVector2D& To) const;

private:
	/** Nearest point on the street grid, with the street it lies on. */
	bool Snap(const FVector2D& P, FVector2D& OutPoint, int32& OutStreet) const;
};
