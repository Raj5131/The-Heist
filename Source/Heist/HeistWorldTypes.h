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
	ReachArea, // walk (or drive) into a trigger volume (TargetId = area id)
	Follow,    // tail an NPC along their route without being seen or losing them (TargetId = NPC id)
	GetVehicle // be at the wheel of a car (TargetId = "Any" or "Fast")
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
	/** Seconds to finish this step (0 = no limit). Running out restarts from RetryStep. */
	UPROPERTY(BlueprintReadOnly) float TimeLimit = 0.f;
	/** Step to go back to when the time runs out or a tail is blown (-1 = this step). */
	UPROPERTY(BlueprintReadOnly) int32 RetryStep = -1;
	/** Follow steps: the route the NPC walks (world cm), and how fast (cm/s). */
	UPROPERTY(BlueprintReadOnly) TArray<FVector> Route;
	UPROPERTY(BlueprintReadOnly) float RouteSpeed = 150.f;
	/** Skipped when the target crew member has walked away (TalkTo a crew member). */
	UPROPERTY(BlueprintReadOnly) bool bSkipIfLost = false;
	/** Only part of the mission when Decisions[OnlyIfDecision] == OnlyIfValue (a branch of the story). */
	UPROPERTY(BlueprintReadOnly) FName OnlyIfDecision;
	UPROPERTY(BlueprintReadOnly) FName OnlyIfValue;
};

USTRUCT(BlueprintType)
struct FHeistMissionDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName Id;
	UPROPERTY(BlueprintReadOnly) FText Title;
	/** Chapter number (1-based) this mission belongs to. */
	UPROPERTY(BlueprintReadOnly) int32 Chapter = 1;
	/** "Act I: Landfall" (kept for older saves and the story bible; not shown in the UI). */
	UPROPERTY(BlueprintReadOnly) FText Act;
	/** The NPC who hands out this mission. Talking to them when the mission is next starts it
	 *  (its first step is a TalkTo with the giver). Only one giver is available at a time. */
	UPROPERTY(BlueprintReadOnly) FName GiverId;
	/** Gives the mission instead when GiverId has walked away from the crew (Lost). */
	UPROPERTY(BlueprintReadOnly) FName FallbackGiverId;
	UPROPERTY(BlueprintReadOnly) FText FallbackPlace;
	/** Where to find the giver, e.g. "Café Marisol, Las Palmas". */
	UPROPERTY(BlueprintReadOnly) FText GiverPlace;
	UPROPERTY(BlueprintReadOnly) FText Synopsis;
	UPROPERTY(BlueprintReadOnly) TArray<FHeistObjectiveStep> Steps;
	UPROPERTY(BlueprintReadOnly) int32 CashReward = 0;
	/** False while the mission's content (area, characters) is not built yet. */
	UPROPERTY(BlueprintReadOnly) bool bPlayable = false;
};

/** A chapter of the campaign: a stretch of story made of several missions. */
USTRUCT(BlueprintType)
struct FHeistChapterDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 Number = 1;
	UPROPERTY(BlueprintReadOnly) FText Title;
	/** One line shown on the chapter card. */
	UPROPERTY(BlueprintReadOnly) FText Tagline;
	/** False until the chapter's missions are built (its card then says so). */
	UPROPERTY(BlueprintReadOnly) bool bPlayable = false;
};

/** Someone who could join the crew. Whether they do is decided by what the player chooses. */
USTRUCT(BlueprintType)
struct FHeistCrewDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName Id;
	UPROPERTY(BlueprintReadOnly) FText Name;
	UPROPERTY(BlueprintReadOnly) FText Role;
	/** What they want, in one line, as Eli would put it once he knows them. */
	UPROPERTY(BlueprintReadOnly) FText Want;
	/** Chapter in which you can first meet them. */
	UPROPERTY(BlueprintReadOnly) int32 Chapter = 1;
};

/** Where a crew candidate stands. */
UENUM(BlueprintType)
enum class EHeistCrewStatus : uint8
{
	Unmet,
	Met,        // met, not committed either way
	Recruited,
	Lost        // a choice closed this door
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

	// Chapters, decisions and the crew (save version 3).
	/** The chapter being played (1-based). */
	UPROPERTY() int32 Chapter = 1;
	UPROPERTY() TArray<int32> CompletedChapters;
	/** Important choices: decision id -> the option taken (e.g. "June_Offer" -> "Help"). */
	UPROPERTY() TMap<FName, FName> Decisions;
	/** Crew candidates by id -> status. */
	UPROPERTY() TMap<FName, EHeistCrewStatus> Crew;

	// Side jobs: one can run alongside the main mission.
	UPROPERTY() FName ActiveSideQuest;
	UPROPERTY() int32 SideQuestStep = 0;
	UPROPERTY() TArray<FName> CompletedSideQuests;
};
