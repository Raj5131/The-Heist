#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HeistWorldGameMode.generated.h"

namespace HeistDevShots { class FSequence; }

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
	/** Checks for the expansion-2 features (admin mode, vehicles, traffic, ...). Sections are named;
	 *  -HeistOnly=admin,vehicles runs just those (with -HeistSkipFront, no save slot is touched). */
	void AddExpansionShots(TSharedRef<class HeistDevShots::FSequence> Seq, const TArray<FString>& Only);
	/** Chapters 2 and 3 played start to finish (HeistChapterShots.cpp). */
	void AddChapterShots(TSharedRef<class HeistDevShots::FSequence> Seq);
	/** The people pass: bodies, crowd, car doors, swimming (HeistPeopleShots.cpp). */
	void AddPeopleShots(TSharedRef<class HeistDevShots::FSequence> Seq);
	/** Chapters 4 and 5, both endings (-HeistOnly=finale). */
	void AddFinaleShots(TSharedRef<class HeistDevShots::FSequence> Seq);
	/** Drive a real car up every I-9 ramp (-HeistOnly=ramps). */
	void AddRampShots(TSharedRef<class HeistDevShots::FSequence> Seq);
	/** The admin garage (-HeistOnly=garage). */
	void AddGarageShots(TSharedRef<class HeistDevShots::FSequence> Seq);
#endif
};
