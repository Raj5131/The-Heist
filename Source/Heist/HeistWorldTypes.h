#pragma once

#include "CoreMinimal.h"
#include "HeistWorldTypes.generated.h"

/** The two ways to play. Free Roam never forces a mission on the player. */
UENUM(BlueprintType)
enum class EHeistPlayMode : uint8
{
	Storyline,
	FreeRoam
};

/** What the player has to do to finish one step of a mission. */
UENUM(BlueprintType)
enum class EHeistObjectiveType : uint8
{
	TalkTo,    // finish a conversation with an NPC (TargetId = NPC id)
	Interact,  // use an object (TargetId = interactable id)
	ReachArea  // walk into a trigger volume (TargetId = area id)
};

USTRUCT(BlueprintType)
struct FHeistObjectiveStep
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EHeistObjectiveType Type = EHeistObjectiveType::TalkTo;
	UPROPERTY(BlueprintReadOnly) FName TargetId;
	/** Short line in the objective box, e.g. "Talk to Rosa at the counter". */
	UPROPERTY(BlueprintReadOnly) FText Objective;
	/** One or two sentences of help under the objective. */
	UPROPERTY(BlueprintReadOnly) FText Help;
};

USTRUCT(BlueprintType)
struct FHeistMissionDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName Id;
	UPROPERTY(BlueprintReadOnly) FText Title;
	/** "Act I: Landfall" */
	UPROPERTY(BlueprintReadOnly) FText Act;
	UPROPERTY(BlueprintReadOnly) FText Synopsis;
	UPROPERTY(BlueprintReadOnly) TArray<FHeistObjectiveStep> Steps;
	UPROPERTY(BlueprintReadOnly) int32 CashReward = 0;
	/** False while the mission's content (area, characters) is not built yet. */
	UPROPERTY(BlueprintReadOnly) bool bPlayable = false;
};

/**
 * Everything about the open world that belongs to one save slot: story progress,
 * mode, discoveries, flags and where the player stood.
 */
USTRUCT(BlueprintType)
struct FHeistWorldState
{
	GENERATED_BODY()

	UPROPERTY() EHeistPlayMode PlayMode = EHeistPlayMode::Storyline;
	/** Index of the active mission, or of the next one when none is active. */
	UPROPERTY() int32 MissionIndex = 0;
	UPROPERTY() bool bMissionActive = true;
	UPROPERTY() int32 MissionStep = 0;
	UPROPERTY() TArray<FName> CompletedMissions;
	UPROPERTY() TArray<FName> DiscoveredPlaces;
	/** Display names for DiscoveredPlaces, in the same order (older saves may have none). */
	UPROPERTY() TArray<FString> DiscoveredPlaceNames;
	/** Dialogue and tutorial flags, items collected, doors unlocked. */
	UPROPERTY() TArray<FName> Flags;
	UPROPERTY() bool bHasPlayerTransform = false;
	UPROPERTY() FVector PlayerLocation = FVector::ZeroVector;
	UPROPERTY() FRotator PlayerRotation = FRotator::ZeroRotator;
	UPROPERTY() float PlayTimeSeconds = 0.f;
	/** Friendly name of the area the player was last in, for the save slot card. */
	UPROPERTY() FString AreaName;
};
