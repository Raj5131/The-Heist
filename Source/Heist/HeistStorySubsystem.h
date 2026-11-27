#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HeistWorldTypes.h"
#include "HeistStorySubsystem.generated.h"

/** One line of a conversation. */
struct FHeistDialogueLine
{
	FText Speaker;
	FText Text;
};

/** A topic the player can pick during a conversation. */
struct FHeistDialogueChoice
{
	FText Label;
	TArray<FHeistDialogueLine> Response;
	/** Picking it ends the conversation (after the response). */
	bool bEndsConversation = false;
	/** Set when the choice is picked (e.g. "Rosa_AskedAboutDad"). */
	FName Flag;
};

/** What an NPC says right now: opening lines, then optional topics. */
struct FHeistConversation
{
	TArray<FHeistDialogueLine> Lines;
	TArray<FHeistDialogueChoice> Choices;
	/** Flag set when the conversation finishes. */
	FName CompletionFlag;
};

DECLARE_MULTICAST_DELEGATE(FHeistObjectiveChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FHeistMissionCompleted, const FHeistMissionDef& /*Mission*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FHeistToast, const FText& /*Title*/, const FText& /*Body*/);

/**
 * Open-world progression for the active save slot: Storyline / Free Roam mode,
 * missions and their steps, discoveries, flags and NPC conversations.
 * Missions never start on their own: after one ends the player picks NEXT MISSION.
 */
UCLASS()
class HEIST_API UHeistStorySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void ResetForNewGame();
	void SetState(const FHeistWorldState& InState);
	const FHeistWorldState& GetState() const { return State; }
	void AddPlayTime(float Seconds) { State.PlayTimeSeconds += Seconds; }
	void CapturePlayerTransform(const FVector& Location, const FRotator& Rotation, const FString& AreaName);

	// Missions
	const TArray<FHeistMissionDef>& GetMissions() const { return Missions; }
	/** The mission being played, only in Storyline mode. */
	const FHeistMissionDef* GetActiveMission() const;
	const FHeistObjectiveStep* GetActiveStep() const;
	/** The mission NEXT MISSION would start, if any. */
	const FHeistMissionDef* GetNextMission() const;
	bool CanStartNextMission(FText* OutReason = nullptr) const;
	bool StartNextMission();
	float GetStoryProgress() const;
	FString GetProgressTitle() const;
	/** True when Id is what the current objective points at (used for markers). */
	bool IsObjectiveTarget(FName Id) const;

	// Mode
	EHeistPlayMode GetPlayMode() const { return State.PlayMode; }
	void SetPlayMode(EHeistPlayMode Mode);

	// Events from the world
	void NotifyConversationFinished(FName NpcId);
	void NotifyInteracted(FName ObjectId);
	void NotifyReachedArea(FName AreaId);
	/** Records a newly found place; returns true the first time. */
	bool DiscoverPlace(FName PlaceId, const FText& DisplayName);

	bool HasFlag(FName Flag) const { return State.Flags.Contains(Flag); }
	void SetFlag(FName Flag) { if (!Flag.IsNone()) { State.Flags.AddUnique(Flag); } }

	/** The conversation an NPC offers in the current state. */
	FHeistConversation GetConversation(FName NpcId) const;

	FHeistObjectiveChanged OnObjectiveChanged;
	FHeistMissionCompleted OnMissionCompleted;
	FHeistToast OnToast;

private:
	void BuildMissions();
	bool StepMatches(EHeistObjectiveType Type, FName Id) const;
	void AdvanceStep();
	void CompleteActiveMission();

	TArray<FHeistMissionDef> Missions;
	FHeistWorldState State;
};
