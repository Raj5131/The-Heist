#include "HeistWater.h"

#include "Components/BoxComponent.h"
#include "EngineUtils.h"

AHeistWaterBody::AHeistWaterBody()
{
	PrimaryActorTick.bCanEverTick = false;
	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetGenerateOverlapEvents(false);
	Bounds->bHiddenInGame = true;
	RootComponent = Bounds;
}

bool AHeistWaterBody::FindWaterAt(const UWorld* World, const FVector& Point, float& OutSurfaceZ)
{
	if (!World) { return false; }
	for (TActorIterator<AHeistWaterBody> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const FBox Box = It->Bounds->Bounds.GetBox();
		if (Box.IsInsideOrOn(Point))
		{
			OutSurfaceZ = Box.Max.Z;
			return true;
		}
	}
	return false;
}
