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
	/** An important choice: records Decisions[DecisionId] = DecisionValue and applies its consequences. */
	FName DecisionId;
	FName DecisionValue;
	/** Hidden unless the player has at least this much cash (e.g. "Pay him $150"). */
	int32 CostsCash = 0;
};

/** What an NPC says right now: opening lines, then optional topics. */
struct FHeistConversation
{
	TArray<FHeistDialogueLine> Lines;
	TArray<FHeistDialogueChoice> Choices;
	/** Flag set when the conversation finishes. */
	FName CompletionFlag;
};

/** How the story ended: the card shown after the last mission. */
struct FHeistEnding
{
	FName Id;
	FText Title;
	FText Subtitle;
	TArray<FText> Paragraphs;
};

DECLARE_MULTICAST_DELEGATE(FHeistObjectiveChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FHeistStoryEnded, const FHeistEnding& /*Ending*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FHeistMissionCompleted, const FHeistMissionDef& /*Mission*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FHeistToast, const FText& /*Title*/, const FText& /*Body*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FHeistChapterCompleted, const FHeistChapterDef& /*Chapter*/);

/**
 * Open-world progression for the active save slot: chapters and their missions, decisions and
 * the crew they shape, Storyline / Free Roam mode, discoveries, flags and NPC conversations.
 *
 * Missions never start on their own and never out of order: each has a giver NPC, and only the
 * giver of the next mission offers it (the others just talk). Finishing the last mission of a
 * chapter completes the chapter and opens the next.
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

	// Chapters
	const TArray<FHeistChapterDef>& GetChapters() const { return Chapters; }
	const FHeistChapterDef* GetChapter(int32 Number) const { return Chapters.IsValidIndex(Number - 1) ? &Chapters[Number - 1] : nullptr; }
	const FHeistChapterDef* GetCurrentChapter() const { return GetChapter(State.Chapter); }
	/** Indices into GetMissions() of the missions in a chapter, in order. */
	TArray<int32> GetChapterMissionIndices(int32 Number) const;

	// Crew and decisions
	const TArray<FHeistCrewDef>& GetCrewDefs() const { return CrewDefs; }
	EHeistCrewStatus GetCrewStatus(FName Id) const { const EHeistCrewStatus* S = State.Crew.Find(Id); return S ? *S : EHeistCrewStatus::Unmet; }
	FName GetDecision(FName DecisionId) const { const FName* V = State.Decisions.Find(DecisionId); return V ? *V : NAME_None; }
	/** Applies a picked dialogue choice: its flag, and its decision with consequences. */
	void ApplyChoice(const FHeistDialogueChoice& Choice);

	// Mission givers (one at a time)
	/** The NPC who offers the next mission right now, or None (a mission is active, or none is ready). */
	FName GetAvailableGiver() const;
	/** "Meet June Lindquist at Café Marisol." for the objective box when no mission is active. */
	FText GetNextStepText() const;

	// Side jobs (any number of givers at once; one job running alongside the main mission)
	const TArray<FHeistMissionDef>& GetSideQuests() const { return SideQuests; }
	const FHeistMissionDef* GetActiveSideQuest() const;
	const FHeistObjectiveStep* GetActiveSideStep() const;
	bool IsSideQuestAvailable(FName QuestId) const;

	// Missions
	const TArray<FHeistMissionDef>& GetMissions() const { return Missions; }
	/** The mission being played, only in Storyline mode. */
	const FHeistMissionDef* GetActiveMission() const;
	const FHeistObjectiveStep* GetActiveStep() const;
	/** The mission whose giver is waiting, if any. */
	const FHeistMissionDef* GetNextMission() const;
	/** True when the next mission exists and is built (its giver can start it). */
	bool CanStartNextMission(FText* OutReason = nullptr) const;
	/** Starts the next mission (called when its giver's conversation ends). */
	bool StartNextMission();
	float GetStoryProgress() const;
	FString GetProgressTitle() const;

	// Mode
	EHeistPlayMode GetPlayMode() const { return State.PlayMode; }
	void SetPlayMode(EHeistPlayMode Mode);

	/** Runs the parts of a mission that take time (step timers, tailing someone, being in a car).
	 *  Called every frame by the player controller with the player's pawn (Eli or his car). */
	void Update(float DeltaSeconds, APawn* PlayerPawn);
	/** Seconds left on a timed step (-1 without a limit). */
	float GetStepTimeLeft() const;
	/** Tailing: distance to the target (m, -1 when not tailing) and whether he's looking back. */
	float GetTailDistance() const { return TailDistance; }
	bool IsTailTargetLookingBack() const { return bTailGlance; }
	/** The giver of a mission right now (the fallback when the giver has walked away). */
	FName EffectiveGiver(const FHeistMissionDef& M) const;
#if !UE_BUILD_SHIPPING
	/** Dev checks: finish every mission before chapter N (default choices) and stand at its start. */
	void DevJumpToChapter(int32 Number);
	void DevSetCrew(FName Id, EHeistCrewStatus Status) { SetCrewStatus(Id, Status, false); }
	void DevSetDecision(FName Id, FName Value) { State.Decisions.Add(Id, Value); }
#endif

	// Events from the world
	void NotifyEnteredVehicle(float TopSpeedKmh);
	void NotifyConversationFinished(FName NpcId);
	void NotifyInteracted(FName ObjectId);
	/** True while the active step is "use this object" (objects that only matter to one step). */
	bool IsInteractStep(FName ObjectId) const { return StepMatches(EHeistObjectiveType::Interact, ObjectId); }
	void NotifyReachedArea(FName AreaId);
	/** Records a newly found place; returns true the first time. */
	bool DiscoverPlace(FName PlaceId, const FText& DisplayName);

	bool HasFlag(FName Flag) const { return State.Flags.Contains(Flag); }
	void SetFlag(FName Flag) { if (!Flag.IsNone()) { State.Flags.AddUnique(Flag); } }
	void ClearFlag(FName Flag) { State.Flags.Remove(Flag); }

	/** The conversation an NPC offers in the current state. */
	FHeistConversation GetConversation(FName NpcId) const;

	// The ending (Chapter 5)
	/** True once the last mission is done. */
	bool IsStoryFinished() const;
	/** The ending the player's choices add up to (valid once the vault choice is made). */
	FHeistEnding GetEnding() const;
	/** The active step is a cut-away with no one to walk up to (the vault): the controller plays it. */
	bool IsCutsceneStep(FName Id) const { return IsTalkStep(Id); }
	FHeistStoryEnded OnStoryEnded;

	FHeistObjectiveChanged OnObjectiveChanged;
	FHeistMissionCompleted OnMissionCompleted;
	FHeistChapterCompleted OnChapterCompleted;
	FHeistToast OnToast;

private:
	void BuildMissions();
	void ApplyDecision(FName DecisionId, FName Value);
	void SetCrewStatus(FName Id, EHeistCrewStatus Status, bool bToast = true);
	FHeistConversation RosaConversation() const;
	FHeistConversation JuneConversation() const;
	FHeistConversation SalesRepConversation() const;
	FHeistConversation KenjiConversation() const;
	FHeistConversation DominicConversation() const;
	FHeistConversation BennyConversation() const;
	FHeistConversation OrtegaConversation() const;
	FHeistConversation MaraConversation() const;
	FHeistConversation HarlanConversation() const;
	FHeistConversation GuardConversation() const;
	FHeistConversation AlexConversation() const;
	/** Chapters 4 and 5 (HeistStoryFinale.cpp): their missions, and what everyone says during them. */
	void BuildFinaleMissions();
	bool FinaleConversation(FName NpcId, FHeistConversation& Out) const;
	/** A step that drops out of the mission (a crew member who walked away, a branch not taken). */
	bool IsStepSkipped(const FHeistObjectiveStep& S) const;
	void FailStep(const FText& Title, const FText& Body);
	void UpdateTail(float Dt, APawn* PlayerPawn);
	bool SideStepMatches(EHeistObjectiveType Type, FName Id) const;
	void AdvanceSideStep();
	/** True when the active step is "talk to NpcId". */
	bool IsTalkStep(FName NpcId) const;
	bool StepMatches(EHeistObjectiveType Type, FName Id) const;
	void AdvanceStep();
	void CompleteActiveMission();

	TArray<FHeistMissionDef> Missions;
	TArray<FHeistMissionDef> SideQuests;
	TArray<FHeistChapterDef> Chapters;
	TArray<FHeistCrewDef> CrewDefs;
	FHeistWorldState State;

	// Not saved: a timed step or a tail restarts when the game is loaded.
	float StepTime = 0.f;
	int32 TimedStepKey = -1;
	float TailDistance = -1.f;
	bool bTailGlance = false;
	float TailTooClose = 0.f;
	float TailTooFar = 0.f;
	bool bTailStarted = false;
	float LastTopSpeed = -1.f;
	TWeakObjectPtr<class AHeistAreaVolume> StepArea;
	float AreaSearch = 0.f;
	FName NextMissionId() const;
	FName ActiveMissionId() const;
	void SkipLostSteps();
	void CheckVehicleStep(bool bJustGotIn);
public:
	/** "Get something fast": top speed at least this (km/h). */
	static constexpr float FastCarKmh = 260.f;
private:
	TWeakObjectPtr<class AHeistNPC> TailTarget;
};
