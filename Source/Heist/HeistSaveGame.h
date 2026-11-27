#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "HeistTypes.h"
#include "HeistWorldTypes.h"
#include "HeistSaveGame.generated.h"

UCLASS()
class HEIST_API UHeistSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** 0 = planning-only saves from the strategy prototype; 2 = open-world saves. */
	static constexpr int32 CurrentVersion = 3;   // 3: chapters, decisions, crew
	UPROPERTY(VisibleAnywhere) int32 SaveVersion = 0;
	/** Which of the two title-screen slots owns this save. */
	UPROPERTY(VisibleAnywhere) int32 SlotIndex = 0;
	/** A friendly timestamp displayed in the save-select screen. */
	UPROPERTY(VisibleAnywhere) FString SavedAt;
	UPROPERTY(VisibleAnywhere) int32 Money = 0;
	UPROPERTY(VisibleAnywhere) int32 Heat = 0;
	UPROPERTY(VisibleAnywhere) int32 PlanQuality = 0;
	UPROPERTY(VisibleAnywhere) int32 Day = 1;
	UPROPERTY(VisibleAnywhere) int32 DecisionIndex = 0;
	UPROPERTY(VisibleAnywhere) bool bHeistResolved = false;
	UPROPERTY(VisibleAnywhere) bool bHeistInProgress = false;
	UPROPERTY(VisibleAnywhere) int32 ExecutionStep = 0;
	UPROPERTY(VisibleAnywhere) FHeistOutcome Outcome;
	UPROPERTY(VisibleAnywhere) TMap<FName, FHeistMemberState> Members;
	UPROPERTY(VisibleAnywhere) TSet<FName> ScoutedLocations;
	UPROPERTY(VisibleAnywhere) TArray<FString> EventLog;

	/** Open-world progress: mission, mode, discoveries, flags and the player's position. */
	UPROPERTY(VisibleAnywhere) FHeistWorldState World;
	/** Shown on the save-slot card without rebuilding the mission list. */
	UPROPERTY(VisibleAnywhere) FString MissionTitle;
	/** 0-1 share of the storyline completed, for the slot card. */
	UPROPERTY(VisibleAnywhere) float StoryProgress = 0.f;
};
