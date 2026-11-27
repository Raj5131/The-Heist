#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HeistTypes.h"
#include "HeistCampaignSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHeistMemberEvent, FName, MemberId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHeistStatsChanged);

/** What a save-slot card shows. */
struct FHeistSlotInfo
{
	bool bUsed = false;
	/** Saved by the planning-only prototype: it loads, but the open world starts at Mission 1. */
	bool bLegacy = false;
	bool bReadable = true;
	FString MissionTitle;
	FString ModeName;
	FString AreaName;
	FString SavedAt;
	int32 Cash = 0;
	float PlayTimeSeconds = 0.f;
	float StoryProgress = 0.f;
};

/**
 * The brain of the game: roster, trust, relationships, heat, plan quality, decisions,
 * scouting, betrayal and the final heist. All content is built in code, so the game
 * works with no DataTables. Lives as long as the GameInstance.
 */
UCLASS()
class HEIST_API UHeistCampaignSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Resets money, heat, trust and every decision. */
	UFUNCTION(BlueprintCallable, Category = "Heist")
	void StartNewCampaign();

	/** Optional: replace the built-in roster with one from a DataTable (row type FHeistMemberRow). */
	UFUNCTION(BlueprintCallable, Category = "Heist")
	void LoadRosterFromTable(UDataTable* InRoster);

	UFUNCTION(BlueprintCallable, Category = "Heist") bool RecruitMember(FName MemberId);
	/** Recruited through the story (a choice, not a purchase). Ignores ids the planning model doesn't know. */
	void RecruitFromStory(FName MemberId);
	/** Reveals the member's secret motive and whether they are compromised. */
	UFUNCTION(BlueprintCallable, Category = "Heist") bool InvestigateMember(FName MemberId);
	UFUNCTION(BlueprintCallable, Category = "Heist") bool ScoutLocation(FName LocationId);
	/** Picks an option of the current decision, then a day passes. */
	UFUNCTION(BlueprintCallable, Category = "Heist") bool ChooseOption(int32 ChoiceIndex);
	UFUNCTION(BlueprintCallable, Category = "Heist") void ResolveHeist();
	/** Starts the playable three-beat vault run after planning is complete. */
	UFUNCTION(BlueprintCallable, Category = "Heist") bool BeginHeist();
	/** 0 = cautious / lower heat, 1 = fast / higher reward. */
	UFUNCTION(BlueprintCallable, Category = "Heist") bool ChooseExecutionApproach(int32 ChoiceIndex);

	UFUNCTION(BlueprintCallable, Category = "Heist") bool SaveCampaign();
	UFUNCTION(BlueprintCallable, Category = "Heist") bool LoadCampaign();
	UFUNCTION(BlueprintPure, Category = "Heist") bool HasSave() const;
	/** Two persistent title-screen saves: 0 = Slot A, 1 = Slot B. */
	UFUNCTION(BlueprintCallable, Category = "Heist") bool SaveCampaignToSlot(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "Heist") bool LoadCampaignFromSlot(int32 SlotIndex);
	UFUNCTION(BlueprintPure, Category = "Heist") bool HasSaveSlot(int32 SlotIndex) const;
	FString GetSaveSlotSummary(int32 SlotIndex) const;
	FHeistSlotInfo GetSlotInfo(int32 SlotIndex) const;

	/**
	 * Makes SlotIndex the active slot for this session: loads it when it holds a save,
	 * otherwise starts a fresh game and writes it to the slot straight away.
	 * Every later save (pause menu, autosave) goes to this slot.
	 */
	bool BeginSessionInSlot(int32 SlotIndex);
	/** Saves everything (planning + open world) to the active slot. */
	bool SaveActiveSlot();
	int32 GetActiveSlot() const { return ActiveSlot; }
	/** Keeps a prefetched world package alive across the map change (cleared by the world). */
	void SetPendingWorldPackage(UPackage* Package) { PendingWorldPackage = Package; }
	static FString SlotLetter(int32 SlotIndex) { return SlotIndex == 0 ? TEXT("A") : TEXT("B"); }

	UFUNCTION(BlueprintPure, Category = "Heist") bool CanLaunchHeist() const;
	UFUNCTION(BlueprintPure, Category = "Heist") int32 GetTeamSize() const;
	UFUNCTION(BlueprintPure, Category = "Heist") int32 GetNumDecisions() const { return Decisions.Num(); }

	/** Chance (0-1) the heist succeeds. With bIncludeHiddenTraitors=false it is the player's visible estimate. */
	UFUNCTION(BlueprintPure, Category = "Heist")
	float ComputeSuccessChance(bool bIncludeHiddenTraitors = false) const;

	// Plain C++ accessors used by the UI.
	const TArray<FName>& GetRosterOrder() const { return RosterOrder; }
	const FHeistMemberRow* FindRow(FName Id) const { return RosterData.Find(Id); }
	const FHeistMemberState* FindState(FName Id) const { return Members.Find(Id); }
	const TArray<FHeistLocation>& GetLocations() const { return Locations; }
	bool IsScouted(FName LocationId) const { return ScoutedLocations.Contains(LocationId); }
	const FHeistDecisionRow* GetCurrentDecision() const { return Decisions.IsValidIndex(DecisionIndex) ? &Decisions[DecisionIndex] : nullptr; }
	const TArray<FString>& GetEventLog() const { return EventLog; }

	static constexpr int32 InvestigateCost = 250;
	static constexpr int32 MinTeamSize = 3;

	UPROPERTY(BlueprintAssignable) FHeistMemberEvent OnMemberRecruited;
	UPROPERTY(BlueprintAssignable) FHeistMemberEvent OnBetrayal;
	UPROPERTY(BlueprintAssignable) FHeistStatsChanged OnStatsChanged;

	UPROPERTY(BlueprintReadOnly, Category = "Heist") int32 Money = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Heist") int32 Heat = 0;          // 0-100, police attention
	UPROPERTY(BlueprintReadOnly, Category = "Heist") int32 PlanQuality = 0;   // 0-100
	UPROPERTY(BlueprintReadOnly, Category = "Heist") int32 Day = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Heist") int32 DecisionIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Heist") bool bHeistResolved = false;
	UPROPERTY(BlueprintReadOnly, Category = "Heist") bool bHeistInProgress = false;
	UPROPERTY(BlueprintReadOnly, Category = "Heist") int32 ExecutionStep = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Heist") FHeistOutcome Outcome;

private:
	void BuildDefaultContent();
	void MarkRecruited(FName MemberId);
	void ApplyEffect(const FHeistEffect& Effect);
	void ModifyTrust(FName MemberId, int32 Delta);
	void ModifyRapport(FName A, FName B, int32 Delta);
	void RevealSecret(FName MemberId);
	void AdvanceDay();
	void AddLog(const FString& Line);

	UPROPERTY() TMap<FName, FHeistMemberRow> RosterData;
	UPROPERTY() TArray<FName> RosterOrder;
	UPROPERTY() TArray<FHeistDecisionRow> Decisions;
	UPROPERTY() TArray<FHeistLocation> Locations;
	UPROPERTY() TMap<FName, FHeistMemberState> Members;
	UPROPERTY() TSet<FName> ScoutedLocations;
	UPROPERTY() TArray<FString> EventLog;

	FRandomStream Stream;
	int32 ActiveSlot = INDEX_NONE;
	UPROPERTY() TObjectPtr<UPackage> PendingWorldPackage;
	static FString GetSaveSlotName(int32 SlotIndex);
};
