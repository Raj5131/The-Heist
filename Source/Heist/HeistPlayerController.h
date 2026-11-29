#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "HeistSettings.h"
#include "HeistStorySubsystem.h"
#include "HeistPlayerController.generated.h"

class AHeistNPC;
class AHeistVehicle;
class AHeistPlayerCharacter;
class IHeistInteractable;
class SHeistHUD;
class SHeistPauseMenu;
class SHeistJournal;
class SWidget;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/** What the HUD needs to draw the conversation box. */
struct FHeistDialogueView
{
	bool bActive = false;
	FText Speaker;
	FText Text;
	/** Choices are shown once the opening lines are done. */
	TArray<FText> Choices;
	bool bIsTip = false;
};

/**
 * Player input (Enhanced Input, built in code), interaction, conversations, and the
 * in-game UI: HUD, pause menu (Esc), journal (J), controls panel (H).
 */
UCLASS()
class HEIST_API AHeistPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AHeistPlayerController();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;

	// Conversations
	void StartConversation(AHeistNPC* Npc);
	/** A conversation with nobody to walk up to (the crew on the radio in the vault). */
	void StartConversationWith(FName SpeakerId);
	const FHeistDialogueView& GetDialogueView() const { return DialogueView; }
	void PickDialogueChoice(int32 Index);

	// Menus
	void OpenPauseMenu();
	void ClosePauseMenu();
	/** Dev check only: pause and show the Settings page or the HIGH confirmation. */
	void DevOpenSettings(bool bConfirmHigh);
	void OpenJournal();
	void CloseJournal();
	bool IsMenuOpen() const { return PauseMenu.IsValid() || Journal.IsValid() || MapScreen.IsValid() || CarPicker.IsValid(); }
	/** Admin garage (B, dev builds): every car in the collection; picking one parks it in front of Eli. */
	void OpenCarPicker();
	void CloseCarPicker();
	/** Spawns a car of that model on the ground ahead of Eli; lands him by its door if he was flying. */
	bool SpawnCarInFront(FName ModelId);

	// Map and waypoint
	void OpenMap();
	void CloseMap();
	bool HasWaypoint() const { return bHasWaypoint; }
	FVector2D GetWaypoint() const { return Waypoint; }
	void SetWaypoint(const FVector2D& World);
	void ClearWaypoint();
	/** Saves to the active slot and reports the result on screen. */
	bool SaveGame();
	void ReturnToMainMenu(bool bSaveFirst);
	void ToggleControlsPanel();

	// Settings
	const FHeistSettings& GetSettings() const { return Settings; }
	void ApplySettings(const FHeistSettings& NewSettings);

	// Vehicles
	void BeginEnterVehicle(AHeistVehicle* Vehicle);
	/** Called by Eli once seated: control passes to the car. */
	void FinishEnterVehicle(AHeistVehicle* Vehicle);
	/** Gets out if the car is slow enough and there is room by the door. */
	bool ExitVehicle();
	AHeistVehicle* GetDrivenVehicle() const;
	/** A line someone says out loud (subtitle at the bottom). */
	void ShowSpeech(const FText& Speaker, const FText& Line);
#if !UE_BUILD_SHIPPING
	/** Dev check: hold these drive inputs (throttle -1..1, steer -1..1) as if the keys were held. */
	void DevSetDriveInput(float InThrottle, float InSteer, bool bInHandbrake) { DevDrive = FVector(InThrottle, InSteer, bInHandbrake ? 1.f : 0.f); bDevDrive = true; }
	void DevClearDriveInput() { bDevDrive = false; }
#endif

	// Admin mode (development only)
	bool IsAdminMode() const;
	float GetAdminSpeed() const;
	/** False in shipping builds: the feature is compiled out. */
	static constexpr bool AdminModeAvailable() { return !UE_BUILD_SHIPPING; }
	/** Dev check and the N key. Returns the new state. */
	bool SetAdminMode(bool bOn);

	// HUD data
	IHeistInteractable* GetFocusedInteractable() const;
	bool IsWorldReady() const { return bWorldReady; }
	float GetLoadingProgress() const { return LoadingProgress; }
	float GetFps() const { return SmoothedFps; }
	UHeistStorySubsystem* GetStory() const;
	int32 GetCash() const;

#if !UE_BUILD_SHIPPING
	/** Dev hooks for the automated visual check. */
	void DevInteract() { OnInteract(); }
	bool DevIsDialogueActive() const { return DialogueView.bActive; }
	bool DevIsCutscene() const { return VaultCutTime >= 0.f; }
	bool DevIsEndingShowing() const { return bEndingShowing; }
#endif
	bool IsEndingShowing() const { return bEndingShowing; }
	/** A cut-away is playing (the vault): the HUD steps aside, only the conversation shows. */
	bool IsInCutscene() const { return VaultCutTime >= 0.f; }

	// The vault dial: set three tumblers by pressing E as the needle crosses the lit notch.
	void BeginSafeCrack(FName ObjectId);
	void CancelSafeCrack();
	bool IsCracking() const { return bCracking; }
	float GetDialNeedle() const { return DialNeedle; }
	float GetDialTarget() const { return DialTarget; }
	float GetDialZone() const { return DialZone; }
	int32 GetTumblersSet() const { return TumblersSet; }
	/** Seconds since the last press, and whether it set a tumbler (for the click / slip flash). */
	float GetDialFeedbackAge() const { return DialFeedbackAge; }
	bool WasDialHit() const { return bDialHit; }
	static constexpr int32 TumblerCount = 3;
#if !UE_BUILD_SHIPPING
	void DevCrackAll() { while (bCracking) { DialNeedle = DialTarget; PressDial(); } }
#endif
	/** Fade out, put Eli at Location facing Yaw, fade back in. */
	void TeleportWithFade(const FVector& Location, float Yaw);
	/** The crew on the radio after the crown or the ledger is taken. */
	void OnStoryObjectTaken(FName Value);

private:
	void BuildInput();
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLookPad(const FInputActionValue& Value);
	void OnJumpStarted();
	void OnJumpCompleted();
	void OnSprint(bool bOn);
	void OnCrouch();
	void OnInteract();
	void OnPause();
	void OnJournal();
	void OnChoice(int32 Index);
	/** Admin mode (dev builds only): N toggles flying; Space / Ctrl or Q up and down; wheel or +/- speed. */
	void OnAdminToggle();

	void UpdateFocus();
	void UpdateWorldLoading(float DeltaTime);
	void ShowLine();
	void EndConversation();
	void RefreshInputMode();
	void ShowMenuWidget(const TSharedRef<SWidget>& Widget, int32 ZOrder);
	void RemoveMenuWidget(TSharedPtr<SWidget>& Widget);
	AHeistPlayerCharacter* GetHeistCharacter() const;
	FString CurrentAreaName() const;

	void HandleMissionCompleted(const FHeistMissionDef& Mission);
	void HandleToast(const FText& Title, const FText& Body);
	void HandleStoryEnded(const FHeistEnding& Ending);
	/** The vault cut-away: the door opens, then the choice. */
	void UpdateVaultCutscene(float DeltaTime);

	UPROPERTY() UInputMappingContext* Mapping;
	UPROPERTY() UInputAction* MoveAction;
	UPROPERTY() UInputAction* LookAction;
	UPROPERTY() UInputAction* JumpAction;
	UPROPERTY() UInputAction* SprintAction;
	UPROPERTY() UInputAction* LookPadAction;
	UPROPERTY() UInputAction* CrouchAction;
	UPROPERTY() UInputAction* InteractAction;
	UPROPERTY() UInputAction* PauseAction;
	UPROPERTY() UInputAction* QuickSaveAction;
	UPROPERTY() UInputAction* JournalAction;
	UPROPERTY() UInputAction* MapAction;
	UPROPERTY() UInputAction* ControlsAction;
	UPROPERTY() TArray<UInputAction*> ChoiceActions;
	UPROPERTY() UInputAction* AdminToggleAction;
	UPROPERTY() UInputAction* AdminVerticalAction;
	UPROPERTY() UInputAction* AdminSpeedAction;
	UPROPERTY() UInputAction* GarageAction;

	TSharedPtr<SHeistHUD> Hud;
	TSharedPtr<SWidget> HudHost;
	TSharedPtr<SWidget> PauseMenu;
	TSharedPtr<SWidget> Journal;
	TSharedPtr<SWidget> MapScreen;
	TSharedPtr<SWidget> CarPicker;
	/** The last car the garage made: replaced by the next one unless you're driving it. */
	TWeakObjectPtr<AHeistVehicle> GarageCar;
	bool bHasWaypoint = false;
	FVector2D Waypoint = FVector2D::ZeroVector;

	TWeakInterfacePtr<IHeistInteractable> Focused;
	TWeakObjectPtr<AActor> FocusedActor;

	// Conversation state
	TWeakObjectPtr<AHeistNPC> TalkingTo;
	FName TalkingId;
	float VaultCutTime = -1.f;
	void PressDial();
	void NewTumbler();
	bool bCracking = false;
	FName CrackObject;
	float DialNeedle = 0.f;
	float DialTarget = 0.f;
	float DialZone = 14.f;
	float DialSpeed = 150.f;
	int32 TumblersSet = 0;
	float DialFeedbackAge = 100.f;
	bool bDialHit = false;
	FTimerHandle TeleportTimer;
	TArray<FHeistDialogueLine> RadioLines;
	float RadioTime = 0.f;
	bool bEndingShowing = false;
	float EndingTime = 0.f;
	FHeistConversation Conversation;
	/** Conversation.Choices index for each reply on screen (topics already asked are hidden). */
	TArray<int32> VisibleChoices;
	TArray<FHeistDialogueLine> Queue;
	bool bChoicesShowing = false;
	bool bEndAfterQueue = false;
	FHeistDialogueView DialogueView;

	FHeistSettings Settings;
	bool bWorldReady = false;
	float LoadingProgress = 0.f;
	float LoadingTime = 0.f;
	float ReadyTime = 0.f;
	float SmoothedFps = 0.f;
	float AreaRefreshTimer = 0.f;

	// Driving input gathered this frame (applied after input processing), camera recentring.
	FVector2D PendingDrive = FVector2D::ZeroVector;
	bool bHandbrakeHeld = false;
	float LastLookTime = -100.f;
	TWeakObjectPtr<AHeistPlayerCharacter> EliRef;
	FVector DevDrive = FVector::ZeroVector;
	bool bDevDrive = false;
};
