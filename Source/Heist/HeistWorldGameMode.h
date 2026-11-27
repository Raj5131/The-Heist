#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HeistWorldGameMode.generated.h"

/**
 * Game mode of the open world (Port Alamar). Spawns Eli where the active save slot
 * left him, or at the "NewGame" player start inside Quintero Pawn & Loan for a new game.
 */
UCLASS()
class HEIST_API AHeistWorldGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHeistWorldGameMode();
	virtual void BeginPlay() override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;

private:
#if !UE_BUILD_SHIPPING
	void RunWorldShots();
#endif
};
