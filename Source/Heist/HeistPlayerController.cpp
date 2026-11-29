#include "HeistPlayerController.h"
#include "HeistStoryStage.h"
#include "SHeistCarPicker.h"
#include "HeistWater.h"
#include "HeistVaultBackdropActor.h"

#include "SHeistMapScreen.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeistCampaignSubsystem.h"
#include "HeistInteractionSubsystem.h"
#include "HeistMaps.h"
#include "HeistPlayerCharacter.h"
#include "HeistWorldActors.h"
#include "HeistVehicles.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "SHeistHUD.h"
#include "SHeistJournal.h"
#include "SHeistLoadingScreen.h"
#include "SHeistPauseMenu.h"
#include "SHeistStartScreen.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

#define LOCTEXT_NAMESPACE "HeistPC"

namespace
{
	constexpr float InteractReach = 230.f;
}

AHeistPlayerController::AHeistPlayerController()
{
	bShowMouseCursor = false;
}

UHeistStorySubsystem* AHeistPlayerController::GetStory() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UHeistStorySubsystem>() : nullptr;
}

int32 AHeistPlayerController::GetCash() const
{
	const UGameInstance* GI = GetGameInstance();
	const UHeistCampaignSubsystem* C = GI ? GI->GetSubsystem<UHeistCampaignSubsystem>() : nullptr;
	return C ? C->Money : 0;
}

AHeistPlayerCharacter* AHeistPlayerController::GetHeistCharacter() const
{
	return Cast<AHeistPlayerCharacter>(GetPawn());
}

void AHeistPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) { return; }

	Settings = FHeistSettings::Load();
	Settings.ApplyGraphics();
	Settings.ApplyToWorld(GetWorld());
	LoadingProgress = SHeistStartScreen::HandOffProgress;

	if (UHeistStorySubsystem* Story = GetStory())
	{
		Story->OnMissionCompleted.AddUObject(this, &AHeistPlayerController::HandleMissionCompleted);
		Story->OnChapterCompleted.AddLambda([this](const FHeistChapterDef& Chapter)
		{
			if (Hud.IsValid()) { Hud->ShowChapterComplete(Chapter); }
			SaveGame();
		});
		Story->OnToast.AddUObject(this, &AHeistPlayerController::HandleToast);
		Story->OnStoryEnded.AddUObject(this, &AHeistPlayerController::HandleStoryEnded);
	}

	if (GEngine && GEngine->GameViewport)
	{
		Hud = SNew(SHeistHUD).Owner(this);
		HudHost = Hud;
		GEngine->GameViewport->AddViewportWidgetContent(HudHost.ToSharedRef(), 10);
	}
	RefreshInputMode();
}

void AHeistPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHeistStorySubsystem* Story = GetStory())
	{
		Story->OnMissionCompleted.RemoveAll(this);
		Story->OnToast.RemoveAll(this);
		Story->OnStoryEnded.RemoveAll(this);
	}
	if (AHeistStoryStage* Stage = AHeistStoryStage::Get(this)) { Stage->HideVault(); }
	if (GEngine && GEngine->GameViewport)
	{
		for (TSharedPtr<SWidget>* W : { &HudHost, &PauseMenu, &Journal, &CarPicker })
		{
			if (W->IsValid()) { GEngine->GameViewport->RemoveViewportWidgetContent(W->ToSharedRef()); }
			W->Reset();
		}
	}
	Hud.Reset();
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------------ Input

void AHeistPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	BuildInput();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input) { UE_LOG(LogTemp, Error, TEXT("Heist: Enhanced Input component missing")); return; }

	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AHeistPlayerController::OnMove);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHeistPlayerController::OnLook);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AHeistPlayerController::OnJumpStarted);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &AHeistPlayerController::OnJumpCompleted);
	Input->BindActionValueLambda(SprintAction, ETriggerEvent::Started, [this](const FInputActionValue&) { OnSprint(true); });
	Input->BindActionValueLambda(SprintAction, ETriggerEvent::Completed, [this](const FInputActionValue&) { OnSprint(false); });
	Input->BindAction(LookPadAction, ETriggerEvent::Triggered, this, &AHeistPlayerController::OnLookPad);
	Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &AHeistPlayerController::OnCrouch);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AHeistPlayerController::OnInteract);
	Input->BindAction(PauseAction, ETriggerEvent::Started, this, &AHeistPlayerController::OnPause);
	Input->BindActionValueLambda(MapAction, ETriggerEvent::Started, [this](const FInputActionValue&)
	{
		if (MapScreen.IsValid()) { CloseMap(); }
		else if (bWorldReady && !PauseMenu.IsValid() && !Journal.IsValid() && !DialogueView.bActive) { OpenMap(); }
	});
	// F5: save to your slot any time you're free to move (not mid-conversation, not in a menu).
	Input->BindActionValueLambda(QuickSaveAction, ETriggerEvent::Started, [this](const FInputActionValue&)
	{
		if (bWorldReady && !IsMenuOpen() && !DialogueView.bActive) { SaveGame(); }
	});
	Input->BindAction(JournalAction, ETriggerEvent::Started, this, &AHeistPlayerController::OnJournal);
	Input->BindAction(ControlsAction, ETriggerEvent::Started, this, &AHeistPlayerController::ToggleControlsPanel);
	if (AdminModeAvailable())
	{
		Input->BindAction(AdminToggleAction, ETriggerEvent::Started, this, &AHeistPlayerController::OnAdminToggle);
		Input->BindActionValueLambda(AdminVerticalAction, ETriggerEvent::Triggered, [this](const FInputActionValue& V)
		{
			if (AHeistPlayerCharacter* C = GetHeistCharacter(); C && C->IsAdminFlying() && !IsMenuOpen()) { C->SetAdminVertical(V.Get<float>()); }
		});
		Input->BindActionValueLambda(GarageAction, ETriggerEvent::Started, [this](const FInputActionValue&)
		{
			if (CarPicker.IsValid()) { CloseCarPicker(); }
			else if (bWorldReady && !IsMenuOpen() && !DialogueView.bActive && !GetDrivenVehicle() && !bEndingShowing && VaultCutTime < 0.f) { OpenCarPicker(); }
		});
		Input->BindActionValueLambda(AdminSpeedAction, ETriggerEvent::Triggered, [this](const FInputActionValue& V)
		{
			if (AHeistPlayerCharacter* C = GetHeistCharacter(); C && C->IsAdminFlying() && !IsMenuOpen()) { C->AdjustAdminSpeed(FMath::Sign(V.Get<float>())); }
		});
	}
	for (int32 i = 0; i < ChoiceActions.Num(); ++i)
	{
		Input->BindActionValueLambda(ChoiceActions[i], ETriggerEvent::Started, [this, i](const FInputActionValue&) { OnChoice(i); });
	}
}

void AHeistPlayerController::BuildInput()
{
	// Actions and the mapping context are built in code, so no input assets are needed.
	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Heist"));
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type, bool bWhenPaused = false)
	{
		UInputAction* A = NewObject<UInputAction>(this, Name);
		A->ValueType = Type;
		A->bTriggerWhenPaused = bWhenPaused;
		return A;
	};
	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	SprintAction = MakeAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	LookPadAction = MakeAction(TEXT("IA_LookPad"), EInputActionValueType::Axis2D);
	CrouchAction = MakeAction(TEXT("IA_Crouch"), EInputActionValueType::Boolean);
	InteractAction = MakeAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);
	PauseAction = MakeAction(TEXT("IA_Pause"), EInputActionValueType::Boolean, true);
	QuickSaveAction = MakeAction(TEXT("IA_QuickSave"), EInputActionValueType::Boolean);
	MapAction = MakeAction(TEXT("IA_Map"), EInputActionValueType::Boolean, true);
	JournalAction = MakeAction(TEXT("IA_Journal"), EInputActionValueType::Boolean, true);
	ControlsAction = MakeAction(TEXT("IA_Controls"), EInputActionValueType::Boolean, true);

	// WASD -> 2D axis (X = right, Y = forward).
	auto Swizzle = [this]() { return NewObject<UInputModifierSwizzleAxis>(Mapping); };
	auto Negate = [this]() { return NewObject<UInputModifierNegate>(Mapping); };
	Mapping->MapKey(MoveAction, EKeys::W).Modifiers.Add(Swizzle());
	{ FEnhancedActionKeyMapping& S = Mapping->MapKey(MoveAction, EKeys::S); S.Modifiers.Add(Swizzle()); S.Modifiers.Add(Negate()); }
	Mapping->MapKey(MoveAction, EKeys::A).Modifiers.Add(Negate());
	Mapping->MapKey(MoveAction, EKeys::D);
	{ FEnhancedActionKeyMapping& L = Mapping->MapKey(MoveAction, EKeys::Gamepad_Left2D); L.Modifiers.Add(NewObject<UInputModifierDeadZone>(Mapping)); }
	// Gamepad driving: right trigger accelerates, left trigger brakes / reverses (they do nothing on foot).
	Mapping->MapKey(MoveAction, EKeys::Gamepad_RightTriggerAxis).Modifiers.Add(Swizzle());
	{ FEnhancedActionKeyMapping& LT = Mapping->MapKey(MoveAction, EKeys::Gamepad_LeftTriggerAxis); LT.Modifiers.Add(Swizzle()); LT.Modifiers.Add(Negate()); }
	Mapping->MapKey(LookAction, EKeys::Mouse2D);
	{ FEnhancedActionKeyMapping& R = Mapping->MapKey(LookPadAction, EKeys::Gamepad_Right2D); R.Modifiers.Add(NewObject<UInputModifierDeadZone>(Mapping)); }
	Mapping->MapKey(JumpAction, EKeys::SpaceBar);
	Mapping->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	Mapping->MapKey(SprintAction, EKeys::LeftShift);
	Mapping->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	Mapping->MapKey(CrouchAction, EKeys::C);
	Mapping->MapKey(CrouchAction, EKeys::Gamepad_RightThumbstick);
	Mapping->MapKey(InteractAction, EKeys::E);
	Mapping->MapKey(InteractAction, EKeys::F);
	Mapping->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Left);
	Mapping->MapKey(QuickSaveAction, EKeys::F5);
	Mapping->MapKey(MapAction, EKeys::M);
	Mapping->MapKey(MapAction, EKeys::Gamepad_Special_Left);
	Mapping->MapKey(PauseAction, EKeys::Escape);
	Mapping->MapKey(PauseAction, EKeys::P);
	Mapping->MapKey(PauseAction, EKeys::Gamepad_Special_Right);
	Mapping->MapKey(JournalAction, EKeys::J);
	Mapping->MapKey(JournalAction, EKeys::Gamepad_Special_Left);
	Mapping->MapKey(ControlsAction, EKeys::H);
	static const FKey ChoiceKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
	for (int32 i = 0; i < UE_ARRAY_COUNT(ChoiceKeys); ++i)
	{
		UInputAction* A = MakeAction(*FString::Printf(TEXT("IA_Choice%d"), i + 1), EInputActionValueType::Boolean);
		Mapping->MapKey(A, ChoiceKeys[i]);
		ChoiceActions.Add(A);
	}
	// Space and Enter also advance conversations (handled in OnJumpStarted / here).
	Mapping->MapKey(InteractAction, EKeys::Enter);

	// Admin mode (development only).
	AdminToggleAction = MakeAction(TEXT("IA_AdminToggle"), EInputActionValueType::Boolean);
	AdminVerticalAction = MakeAction(TEXT("IA_AdminVertical"), EInputActionValueType::Axis1D);
	AdminSpeedAction = MakeAction(TEXT("IA_AdminSpeed"), EInputActionValueType::Axis1D);
	GarageAction = MakeAction(TEXT("IA_Garage"), EInputActionValueType::Boolean);
	if (AdminModeAvailable())
	{
		Mapping->MapKey(AdminToggleAction, EKeys::N);
		Mapping->MapKey(GarageAction, EKeys::B);
		Mapping->MapKey(AdminVerticalAction, EKeys::SpaceBar);
		Mapping->MapKey(AdminVerticalAction, EKeys::E);
		Mapping->MapKey(AdminVerticalAction, EKeys::LeftControl).Modifiers.Add(Negate());
		Mapping->MapKey(AdminVerticalAction, EKeys::Q).Modifiers.Add(Negate());
		Mapping->MapKey(AdminSpeedAction, EKeys::MouseWheelAxis);
		Mapping->MapKey(AdminSpeedAction, EKeys::Equals);
		Mapping->MapKey(AdminSpeedAction, EKeys::Add);
		Mapping->MapKey(AdminSpeedAction, EKeys::Hyphen).Modifiers.Add(Negate());
		Mapping->MapKey(AdminSpeedAction, EKeys::Subtract).Modifiers.Add(Negate());
	}

	if (ULocalPlayer* LP = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Sub->ClearAllMappings();
			Sub->AddMappingContext(Mapping, 0);
		}
	}
}

void AHeistPlayerController::OnMove(const FInputActionValue& Value)
{
	if (GetDrivenVehicle())
	{
		// Driving: W/S throttle and brake/reverse, A/D steering (applied once per frame in PlayerTick).
		PendingDrive = Value.Get<FVector2D>();
		return;
	}
	if (const AHeistPlayerCharacter* Busy = GetHeistCharacter(); Busy && Busy->IsInVehicle()) { return; }
	AHeistPlayerCharacter* C = GetHeistCharacter();
	if (!C || C->IsMovementLocked() || DialogueView.bActive) { return; }
	const FVector2D Axis = Value.Get<FVector2D>();
	if (C->IsAdminFlying())
	{
		// Fly where the camera looks (pitch included); strafe level.
		const FRotator View = GetControlRotation();
		C->AddMovementInput(View.Vector(), Axis.Y);
		C->AddMovementInput(FRotationMatrix(FRotator(0.f, View.Yaw, 0.f)).GetUnitAxis(EAxis::Y), Axis.X);
		return;
	}
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	C->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
	C->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
}

void AHeistPlayerController::OnLook(const FInputActionValue& Value)
{
	if (DialogueView.bActive || !bWorldReady) { return; }
	if (!Value.Get<FVector2D>().IsNearlyZero()) { LastLookTime = GetWorld()->GetTimeSeconds(); }
	const FVector2D Axis = Value.Get<FVector2D>() * Settings.MouseSensitivity;
	AddYawInput(Axis.X);
	AddPitchInput(Settings.bInvertY ? Axis.Y : -Axis.Y);
}

void AHeistPlayerController::OnLookPad(const FInputActionValue& Value)
{
	// A stick reports a position, not a distance: scale by time so turning speed does not
	// depend on the frame rate (about 150 degrees per second at full tilt).
	if (DialogueView.bActive || !bWorldReady) { return; }
	if (!Value.Get<FVector2D>().IsNearlyZero()) { LastLookTime = GetWorld()->GetTimeSeconds(); }
	const float Dt = GetWorld()->GetDeltaSeconds();
	const FVector2D Axis = Value.Get<FVector2D>() * Settings.MouseSensitivity * 150.f * Dt / FMath::Max(InputYawScale_DEPRECATED, 0.01f);
	AddYawInput(Axis.X);
	AddPitchInput(Settings.bInvertY ? Axis.Y : -Axis.Y);
}

void AHeistPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// Saved settings that live on the pawn (field of view) are applied as soon as there is one.
	if (AHeistPlayerCharacter* C = Cast<AHeistPlayerCharacter>(InPawn))
	{
		EliRef = C;
		if (!C->IsInVehicle()) { C->SetFieldOfView(FHeistSettings::Load().FieldOfView); }
	}
}

void AHeistPlayerController::OnJumpStarted()
{
	if (DialogueView.bActive) { OnInteract(); return; }
	if (GetDrivenVehicle()) { bHandbrakeHeld = true; return; }
	AHeistPlayerCharacter* C = GetHeistCharacter();
	if (C && !C->IsMovementLocked() && !C->IsAdminFlying())
	{
		if (C->bIsCrouched) { C->UnCrouch(); }
		else { C->Jump(); }
	}
}

void AHeistPlayerController::OnJumpCompleted()
{
	bHandbrakeHeld = false;
	if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->StopJumping(); }
}

void AHeistPlayerController::OnSprint(bool bOn) { if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetSprinting(bOn); } }
void AHeistPlayerController::OnCrouch()
{
	AHeistPlayerCharacter* C = GetHeistCharacter();
	if (C && !C->IsMovementLocked() && !DialogueView.bActive) { C->ToggleCrouch(); }
}

void AHeistPlayerController::OnInteract()
{
	if (!bWorldReady || IsMenuOpen()) { return; }
	if (bCracking) { PressDial(); return; }
	if (bEndingShowing)
	{
		// The ending card closes after a moment; then Port Alamar is yours.
		if (EndingTime > SHeistHUD::EndingDelay + 4.f)
		{
			bEndingShowing = false;
			if (Hud.IsValid()) { Hud->HideEnding(); }
			if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetMovementLocked(false); }
		}
		return;
	}
	if (VaultCutTime >= 0.f && !DialogueView.bActive) { return; }
	if (DialogueView.bActive)
	{
		if (!bChoicesShowing) { ShowLine(); }
		return;
	}
	if (GetDrivenVehicle()) { ExitVehicle(); return; }
	IHeistInteractable* Target = GetFocusedInteractable();
	if (Target && Target->CanInteract(this)) { Target->Interact(this); }
}

void AHeistPlayerController::OnPause()
{
	if (CarPicker.IsValid()) { CloseCarPicker(); return; }
	if (bCracking) { CancelSafeCrack(); return; }
	if (Journal.IsValid()) { CloseJournal(); return; }
	if (PauseMenu.IsValid()) { ClosePauseMenu(); return; }
	if (bWorldReady) { OpenPauseMenu(); }
}

void AHeistPlayerController::OnJournal()
{
	if (Journal.IsValid()) { CloseJournal(); return; }
	if (!PauseMenu.IsValid() && bWorldReady && !DialogueView.bActive) { OpenJournal(); }
}

void AHeistPlayerController::OnAdminToggle()
{
	if (!bWorldReady || IsMenuOpen() || DialogueView.bActive || GetDrivenVehicle()) { return; }
	SetAdminMode(!IsAdminMode());
}

bool AHeistPlayerController::IsAdminMode() const
{
	const AHeistPlayerCharacter* C = GetHeistCharacter();
	return C && C->IsAdminFlying();
}

float AHeistPlayerController::GetAdminSpeed() const
{
	const AHeistPlayerCharacter* C = GetHeistCharacter();
	return C ? C->GetAdminSpeed() : 0.f;
}

bool AHeistPlayerController::SetAdminMode(bool bOn)
{
	AHeistPlayerCharacter* C = GetHeistCharacter();
	if (!AdminModeAvailable() || !C || C->IsMovementLocked()) { return IsAdminMode(); }
	if (C->IsAdminFlying() == bOn) { return bOn; }
	if (!C->SetAdminFlying(bOn))
	{
		HandleToast(LOCTEXT("AdminNoLand", "Can't land here"), bOn ? LOCTEXT("AdminBusy", "Try again in a second.")
			: LOCTEXT("AdminNoLandBody", "Nothing below has loaded yet. Fly lower or somewhere else."));
		return IsAdminMode();
	}
	UE_LOG(LogTemp, Display, TEXT("Heist: admin mode %s at %s"), bOn ? TEXT("on") : TEXT("off"), *C->GetActorLocation().ToString());
	if (!bOn) { HandleToast(LOCTEXT("AdminOff", "Admin mode off"), LOCTEXT("AdminOffBody", "Back on your feet.")); }
	return bOn;
}

// ------------------------------------------------------------------ Vehicles

AHeistVehicle* AHeistPlayerController::GetDrivenVehicle() const
{
	return Cast<AHeistVehicle>(GetPawn());
}

void AHeistPlayerController::BeginEnterVehicle(AHeistVehicle* Vehicle)
{
	AHeistPlayerCharacter* C = GetHeistCharacter();
	if (!C || !Vehicle || C->IsInVehicle() || C->IsAdminFlying()) { return; }
	C->BeginEnterVehicle(Vehicle);
	UE_LOG(LogTemp, Display, TEXT("Heist: getting into the %s"), Vehicle->GetSpec() ? *Vehicle->GetSpec()->DisplayName() : TEXT("car"));
}

void AHeistPlayerController::FinishEnterVehicle(AHeistVehicle* Vehicle)
{
	AHeistPlayerCharacter* C = GetHeistCharacter();
	if (!C || !Vehicle) { return; }
	EliRef = C;
	Vehicle->OnPlayerSeated(C);
	const FRotator View(-9.f, Vehicle->GetActorRotation().Yaw, 0.f);
	Possess(Vehicle);
	SetControlRotation(View);
	// Ease from Eli's shoulder camera to the chase camera instead of cutting.
	if (PlayerCameraManager)
	{
		PlayerCameraManager->SetViewTarget(C);
		SetViewTargetWithBlend(Vehicle, 0.7f, VTBlend_EaseInOut, 2.f);
	}
	if (Hud.IsValid() && Vehicle->GetSpec()) { Hud->ShowVehicleName(FText::FromString(Vehicle->GetSpec()->Make), FText::FromString(Vehicle->GetSpec()->Model)); }
	if (UHeistStorySubsystem* Story = GetStory()) { Story->NotifyEnteredVehicle(Vehicle->GetSpec() ? float(Vehicle->GetSpec()->TopSpeedKmh) : 150.f); }
	UE_LOG(LogTemp, Display, TEXT("Heist: driving the %s"), Vehicle->GetSpec() ? *Vehicle->GetSpec()->DisplayName() : TEXT("car"));
}

bool AHeistPlayerController::ExitVehicle()
{
	AHeistVehicle* V = GetDrivenVehicle();
	AHeistPlayerCharacter* C = EliRef.Get();
	if (!V || !C) { return false; }
	if (V->GetSpeedKmh() > 12.f)
	{
		HandleToast(LOCTEXT("TooFast", "Slow down"), LOCTEXT("TooFastBody", "Stop the car to get out."));
		return false;
	}
	if (!C->CanExitVehicle())
	{
		HandleToast(LOCTEXT("NoRoom", "No room"), LOCTEXT("NoRoomBody", "Something's blocking the door."));
		return false;
	}
	const FRotator View = GetControlRotation();
	if (UHeistStorySubsystem* Story = GetStory()) { Story->NotifyEnteredVehicle(-1.f); }
	V->OnPlayerLeft();
	Possess(C);
	SetControlRotation(View);
	if (PlayerCameraManager)
	{
		PlayerCameraManager->SetViewTarget(V);
		SetViewTargetWithBlend(C, 0.6f, VTBlend_EaseInOut, 2.f);
	}
	C->BeginExitVehicle();
	C->SetFieldOfView(Settings.FieldOfView);
	return true;
}

void AHeistPlayerController::ShowSpeech(const FText& Speaker, const FText& Line)
{
	if (Hud.IsValid()) { Hud->ShowSpeech(Speaker, Line); }
}

void AHeistPlayerController::OnChoice(int32 Index)
{
	if (DialogueView.bActive && bChoicesShowing) { PickDialogueChoice(Index); }
}

void AHeistPlayerController::ToggleControlsPanel()
{
	Settings.bShowControls = !Settings.bShowControls;
	Settings.Save();
}

// ------------------------------------------------------------------ Tick

void AHeistPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!IsLocalController()) { return; }
	SmoothedFps = FMath::Lerp(SmoothedFps, DeltaTime > 0.f ? 1.f / DeltaTime : 0.f, 0.08f);
	UpdateWorldLoading(DeltaTime);
	if (!bWorldReady) { return; }

	if (UHeistStorySubsystem* Story = GetStory())
	{
		if (!IsPaused())
		{
			Story->AddPlayTime(DeltaTime);
			Story->Update(DeltaTime, GetPawn());
		}
	}
	UpdateVaultCutscene(DeltaTime);
	if (bEndingShowing) { EndingTime += DeltaTime; }
	if (bCracking && !IsPaused())
	{
		DialNeedle = FMath::Fmod(DialNeedle + DialSpeed * DeltaTime, 360.f);
		// The vault's window closed (the step timed out and went back to the breaker): stop.
		if (UHeistStorySubsystem* S = GetStory(); !S || !S->IsInteractStep(CrackObject)) { CancelSafeCrack(); }
	}
	DialFeedbackAge += DeltaTime;
	if (RadioLines.Num() > 0 && (RadioTime -= DeltaTime) <= 0.f)
	{
		const FHeistDialogueLine L = RadioLines[0];
		RadioLines.RemoveAt(0);
		ShowSpeech(L.Speaker, L.Text);
		RadioTime = 3.6f;
	}
	UpdateFocus();
	if (AHeistVehicle* V = GetDrivenVehicle())
	{
		FVector2D In = PendingDrive;
		bool bHand = bHandbrakeHeld;
#if !UE_BUILD_SHIPPING
		if (bDevDrive) { In = FVector2D(DevDrive.Y, DevDrive.X); bHand = DevDrive.Z > 0.5f; }
#endif
		V->SetDriveInput(IsPaused() ? 0.f : In.Y, IsPaused() ? 0.f : In.X, bHand);
		// The camera settles back behind the car when the mouse is left alone.
		if (GetWorld()->GetTimeSeconds() - LastLookTime > 1.4f && V->GetSpeedKmh() > 8.f)
		{
			FRotator CR = GetControlRotation();
			const FRotator Want(-9.f, V->GetActorRotation().Yaw, 0.f);
			CR = FMath::RInterpTo(CR, Want, DeltaTime, 2.2f);
			SetControlRotation(CR);
		}
	}
	PendingDrive = FVector2D::ZeroVector;
	// Arriving at a waypoint clears it.
	if (bHasWaypoint && GetPawn() && FVector2D::Distance(FVector2D(GetPawn()->GetActorLocation()), Waypoint) < 1500.f)
	{
		ClearWaypoint();
		HandleToast(LOCTEXT("Arrived", "Waypoint"), LOCTEXT("ArrivedBody", "You're here."));
	}
}

void AHeistPlayerController::UpdateWorldLoading(float DeltaTime)
{
	if (bWorldReady) { return; }
	LoadingTime += DeltaTime;
	AHeistPlayerCharacter* C = GetHeistCharacter();
	if (C && !C->IsMovementLocked()) { C->SetMovementLocked(true); }

	// Real progress: World Partition cells and streaming levels around the player.
	UWorld* World = GetWorld();
	int32 Want = 0, Ready = 0;
	for (ULevelStreaming* LS : World->GetStreamingLevels())
	{
		if (LS && LS->ShouldBeLoaded())
		{
			++Want;
			if (LS->IsLevelVisible()) { ++Ready; }
		}
	}
	UWorldPartitionSubsystem* WP = World->GetSubsystem<UWorldPartitionSubsystem>();
	const bool bStreamed = (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading() && Ready == Want;
	const float Fraction = bStreamed ? 1.f : (Want > 0 ? 0.95f * float(Ready) / float(Want) : 0.3f);
	const float Hand = SHeistStartScreen::HandOffProgress;
	LoadingProgress = FMath::Max(LoadingProgress, Hand + (1.f - Hand) * FMath::Min(Fraction, FMath::Clamp(LoadingTime / 1.2f, 0.f, 1.f)));

	// Never release the player before there is a floor under them (unless something is wrong).
	bool bFloor = false;
	if (C)
	{
		FHitResult Hit;
		const FVector Start = C->GetActorLocation();
		bFloor = World->LineTraceSingleByChannel(Hit, Start, Start - FVector(0.f, 0.f, 400.f), ECC_Visibility, FCollisionQueryParams(TEXT("HeistFloor"), false, C));
	}
	const bool bBarFull = Hud.IsValid() && Hud->GetLoadingDisplayed() >= 0.999f;
	if ((bStreamed && bFloor && bBarFull && LoadingTime > 1.f) || LoadingTime > 30.f)
	{
		if (LoadingTime > 30.f) { UE_LOG(LogTemp, Warning, TEXT("Heist: world streaming timed out (floor=%d streamed=%d)"), bFloor, bStreamed); }
		bWorldReady = true;
		LoadingProgress = 1.f;
		if (C) { C->SetMovementLocked(false); }
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UHeistCampaignSubsystem* Campaign = GI->GetSubsystem<UHeistCampaignSubsystem>()) { Campaign->SetPendingWorldPackage(nullptr); }
		}
		UE_LOG(LogTemp, Display, TEXT("Heist: world ready after %.1fs (%d/%d streaming levels)"), LoadingTime, Ready, Want);
	}
}

void AHeistPlayerController::UpdateFocus()
{
	Focused = nullptr;
	FocusedActor = nullptr;
	const APawn* P = GetPawn();
	if (!P || DialogueView.bActive || IsMenuOpen() || IsAdminMode() || GetDrivenVehicle()) { return; }
	if (const AHeistPlayerCharacter* Eli = Cast<AHeistPlayerCharacter>(P); Eli && Eli->IsInVehicle()) { return; }

	FVector ViewLoc; FRotator ViewRot;
	GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector ViewDir = ViewRot.Vector();
	const FVector Feet = P->GetActorLocation();

	float BestScore = -1.f;
	const UHeistInteractionSubsystem* Registry = GetWorld()->GetSubsystem<UHeistInteractionSubsystem>();
	if (!Registry) { return; }
	for (const TWeakObjectPtr<AActor>& Weak : Registry->Get())
	{
		AActor* Actor = Weak.Get();
		IHeistInteractable* I = Cast<IHeistInteractable>(Actor);
		if (!I || Actor == P) { continue; }
		const FVector Point = I->GetInteractLocation();
		const float Dist = FVector::Dist2D(Point, Feet);
		if (Dist > InteractReach || FMath::Abs(Point.Z - Feet.Z) > 180.f) { continue; }
		if (I->GetInteractPrompt(this).IsEmpty()) { continue; }
		// Prefer what the camera is pointing at, then what is closest.
		const float Facing = FVector::DotProduct(ViewDir.GetSafeNormal2D(), (Point - Feet).GetSafeNormal2D());
		if (Facing < 0.25f) { continue; }
		// Nothing solid between the player and the object.
		FHitResult Hit;
		FCollisionQueryParams Params(TEXT("HeistInteract"), false, P);
		Params.AddIgnoredActor(Actor);
		// From eye height, so a counter between Eli and the person behind it does not block the prompt.
		if (GetWorld()->LineTraceSingleByChannel(Hit, P->GetPawnViewLocation(), Point, ECC_Visibility, Params)) { continue; }
		const float Score = Facing * 2.f - Dist / InteractReach;
		if (Score > BestScore)
		{
			BestScore = Score;
			Focused = TWeakInterfacePtr<IHeistInteractable>(Actor);
			FocusedActor = Actor;
		}
	}
}

IHeistInteractable* AHeistPlayerController::GetFocusedInteractable() const
{
	return FocusedActor.IsValid() ? Cast<IHeistInteractable>(FocusedActor.Get()) : nullptr;
}

// ------------------------------------------------------------------ Conversations

void AHeistPlayerController::StartConversationWith(FName SpeakerId)
{
	UHeistStorySubsystem* Story = GetStory();
	if (SpeakerId.IsNone() || !Story || DialogueView.bActive) { return; }
	Conversation = Story->GetConversation(SpeakerId);
	if (Conversation.Lines.Num() == 0 && Conversation.Choices.Num() == 0) { return; }
	TalkingTo = nullptr;
	TalkingId = SpeakerId;
	Queue = Conversation.Lines;
	bChoicesShowing = false;
	bEndAfterQueue = Conversation.Choices.Num() == 0;
	DialogueView = FHeistDialogueView();
	DialogueView.bActive = true;
	if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetMovementLocked(true); }
	ShowLine();
}

void AHeistPlayerController::StartConversation(AHeistNPC* Npc)
{
	UHeistStorySubsystem* Story = GetStory();
	if (!Npc || !Story || DialogueView.bActive) { return; }
	Conversation = Story->GetConversation(Npc->NpcId);
	if (Conversation.Lines.Num() == 0 && Conversation.Choices.Num() == 0) { return; }
	TalkingTo = Npc;
	TalkingId = Npc->NpcId;
	Queue = Conversation.Lines;
	bChoicesShowing = false;
	bEndAfterQueue = Conversation.Choices.Num() == 0;
	DialogueView = FHeistDialogueView();
	DialogueView.bActive = true;
	if (AHeistPlayerCharacter* C = GetHeistCharacter())
	{
		C->SetMovementLocked(true);
		C->FaceTowards(Npc->GetActorLocation());
		Npc->SetTalking(true, C->GetActorLocation());
	}
	ShowLine();
}

void AHeistPlayerController::ShowLine()
{
	if (Queue.Num() > 0)
	{
		const FHeistDialogueLine Line = Queue[0];
		Queue.RemoveAt(0);
		DialogueView.Speaker = Line.Speaker;
		DialogueView.Text = Line.Text;
		DialogueView.bIsTip = Line.Speaker.ToString() == TEXT("TIP");
		DialogueView.Choices.Reset();
		bChoicesShowing = false;
		return;
	}
	if (bEndAfterQueue || Conversation.Choices.Num() == 0)
	{
		EndConversation();
		return;
	}
	// Replies: topics already talked through drop off the list, like a real conversation.
	DialogueView.Choices.Reset();
	VisibleChoices.Reset();
	const UHeistStorySubsystem* Story = GetStory();
	for (int32 i = 0; i < Conversation.Choices.Num(); ++i)
	{
		const FHeistDialogueChoice& Choice = Conversation.Choices[i];
		if (!Choice.bEndsConversation && !Choice.Flag.IsNone() && Story && Story->HasFlag(Choice.Flag)) { continue; }
		if (Choice.CostsCash > 0 && GetCash() < Choice.CostsCash) { continue; }   // can't offer money you don't have
		DialogueView.Choices.Add(Choice.Label);
		VisibleChoices.Add(i);
	}
	DialogueView.bIsTip = false;
	bChoicesShowing = true;
}

void AHeistPlayerController::PickDialogueChoice(int32 Index)
{
	if (!bChoicesShowing || !VisibleChoices.IsValidIndex(Index)) { return; }
	const FHeistDialogueChoice& Choice = Conversation.Choices[VisibleChoices[Index]];
	if (UHeistStorySubsystem* Story = GetStory()) { Story->ApplyChoice(Choice); }
	Queue = Choice.Response;
	Queue.Insert(FHeistDialogueLine{ LOCTEXT("Eli", "Eli"), Choice.Label }, 0);
	bEndAfterQueue = Choice.bEndsConversation;
	bChoicesShowing = false;
	ShowLine();
}

void AHeistPlayerController::EndConversation()
{
	const FName NpcId = TalkingId;
	if (TalkingTo.IsValid()) { TalkingTo->SetTalking(false, FVector::ZeroVector); }
	TalkingTo = nullptr;
	TalkingId = NAME_None;
	DialogueView = FHeistDialogueView();
	bChoicesShowing = false;
	Queue.Reset();
	if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetMovementLocked(false); }
	if (UHeistStorySubsystem* Story = GetStory())
	{
		Story->SetFlag(Conversation.CompletionFlag);
		Story->NotifyConversationFinished(NpcId);
	}
	Conversation = FHeistConversation();
	if (NpcId == TEXT("Vault") && VaultCutTime >= 0.f)
	{
		// Back up the stairs: the run starts where Eli left the car.
		VaultCutTime = -1.f;
		if (GetPawn()) { SetViewTargetWithBlend(GetPawn(), 0.f); }
		if (AHeistStoryStage* Stage = AHeistStoryStage::Get(this)) { Stage->HideVault(); }
	}
}

void AHeistPlayerController::UpdateVaultCutscene(float DeltaTime)
{
	UHeistStorySubsystem* Story = GetStory();
	if (!Story) { return; }
	if (VaultCutTime < 0.f)
	{
		if (!Story->IsCutsceneStep(TEXT("Vault")) || DialogueView.bActive || IsMenuOpen()) { return; }
		AHeistStoryStage* Stage = AHeistStoryStage::Get(this);
		AHeistVaultBackdropActor* Vault = Stage ? Stage->ShowVault() : nullptr;
		if (!Vault) { return; }
		if (GetDrivenVehicle()) { return; }
		VaultCutTime = 0.f;
		if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetMovementLocked(true); }
		SetViewTargetWithBlend(Vault, 0.f);
		return;
	}
	if (DialogueView.bActive || IsPaused()) { return; }
	const float Before = VaultCutTime;
	VaultCutTime += DeltaTime;
	// A beat in the dark, then the dial, the wheel, the bolts and the door; then the choice.
	if (Before < 1.2f && VaultCutTime >= 1.2f)
	{
		if (AHeistStoryStage* Stage = AHeistStoryStage::Get(this); Stage && Stage->GetVault()) { Stage->GetVault()->BeginUnlock(); }
	}
	if (VaultCutTime >= 1.2f + AHeistVaultBackdropActor::UnlockDuration + 0.6f)
	{
		StartConversationWith(TEXT("Vault"));
	}
}

void AHeistPlayerController::BeginSafeCrack(FName ObjectId)
{
	if (bCracking || DialogueView.bActive) { return; }
	bCracking = true;
	CrackObject = ObjectId;
	TumblersSet = 0;
	DialSpeed = 150.f;
	DialZone = 14.f;
	DialNeedle = 0.f;
	DialFeedbackAge = 100.f;
	NewTumbler();
	if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetMovementLocked(true); }
}

void AHeistPlayerController::CancelSafeCrack()
{
	if (!bCracking) { return; }
	bCracking = false;
	if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetMovementLocked(false); }
}

void AHeistPlayerController::NewTumbler()
{
	// The notch lands well away from the needle, so every tumbler takes a moment's attention.
	DialTarget = FMath::Fmod(DialNeedle + FMath::FRandRange(110.f, 250.f), 360.f);
}

void AHeistPlayerController::PressDial()
{
	if (!bCracking) { return; }
	bDialHit = FMath::Abs(FMath::FindDeltaAngleDegrees(DialNeedle, DialTarget)) <= DialZone;
	DialFeedbackAge = 0.f;
	if (!bDialHit) { return; }       // slipped: try again on the next pass
	if (++TumblersSet < TumblerCount)
	{
		DialSpeed *= 1.3f;
		DialZone *= 0.85f;
		NewTumbler();
		return;
	}
	bCracking = false;
	if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetMovementLocked(false); }
	if (UHeistStorySubsystem* Story = GetStory())
	{
		const bool bDom = Story->GetCrewStatus(TEXT("Dominic")) == EHeistCrewStatus::Recruited;
		RadioLines = {
			{ bDom ? LOCTEXT("RadioDom", "Dominic") : LOCTEXT("RadioJune", "June"), bDom ? LOCTEXT("Crack1", "Bolts are open. Told you. Get in there.") : LOCTEXT("Crack1b", "Dominic was right about that door. Get in there.") },
			{ LOCTEXT("RadioJune2", "June"), LOCTEXT("Crack2", "The crown's on the plinth, the ledger's in the archive. One of them, Eli. You can't run with both.") },
		};
		RadioTime = 0.f;
		Story->NotifyInteracted(CrackObject);
	}
}

void AHeistPlayerController::OnStoryObjectTaken(FName Value)
{
	const bool bCrown = Value == TEXT("Crown");
	RadioLines = {
		{ LOCTEXT("RadioJune3", "June"), bCrown ? LOCTEXT("Took1", "Then we're rich. Harlan's on the stairs. Don't go back that way.") : LOCTEXT("Took1b", "...Then we're honest. God help us. Harlan's on the stairs, don't go back that way.") },
		{ LOCTEXT("RadioDom2", "Dominic"), LOCTEXT("Took2", "Behind the archive there's the old service tunnel. It comes up in the storm drain on the promenade. Go.") },
	};
	RadioTime = 0.f;
}

void AHeistPlayerController::TeleportWithFade(const FVector& Location, float Yaw)
{
	AHeistPlayerCharacter* C = GetHeistCharacter();
	if (!C || GetDrivenVehicle()) { return; }
	C->SetMovementLocked(true);
	if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.25f, FLinearColor::Black, false, true); }
	TWeakObjectPtr<AHeistPlayerCharacter> WeakC = C;
	GetWorldTimerManager().SetTimer(TeleportTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakC, Location, Yaw]()
	{
		if (AHeistPlayerCharacter* Eli = WeakC.Get())
		{
			Eli->TeleportTo(Location, FRotator(0.f, Yaw, 0.f), false, true);
			Eli->SetMovementLocked(false);
			SetControlRotation(FRotator(-8.f, Yaw, 0.f));
		}
		if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.5f, FLinearColor::Black, false, false); }
	}), 0.3f, false);
}

void AHeistPlayerController::HandleStoryEnded(const FHeistEnding& Ending)
{
	bEndingShowing = true;
	EndingTime = 0.f;
	if (Hud.IsValid()) { Hud->ShowEnding(Ending); }
	if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetMovementLocked(true); }
}

// ------------------------------------------------------------------ Menus

void AHeistPlayerController::ShowMenuWidget(const TSharedRef<SWidget>& Widget, int32 ZOrder)
{
	if (GEngine && GEngine->GameViewport) { GEngine->GameViewport->AddViewportWidgetContent(Widget, ZOrder); }
}

void AHeistPlayerController::RemoveMenuWidget(TSharedPtr<SWidget>& Widget)
{
	if (Widget.IsValid() && GEngine && GEngine->GameViewport) { GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef()); }
	Widget.Reset();
}

void AHeistPlayerController::OpenPauseMenu()
{
	if (PauseMenu.IsValid()) { return; }
	PauseMenu = SNew(SHeistPauseMenu).Owner(this);
	ShowMenuWidget(PauseMenu.ToSharedRef(), 50);
	SetPause(true);
	RefreshInputMode();
}

void AHeistPlayerController::DevOpenSettings(bool bConfirmHigh)
{
	OpenPauseMenu();
	if (PauseMenu.IsValid()) { StaticCastSharedPtr<SHeistPauseMenu>(PauseMenu)->DevShowSettings(bConfirmHigh); }
}

void AHeistPlayerController::ClosePauseMenu()
{
	RemoveMenuWidget(PauseMenu);
	SetPause(false);
	RefreshInputMode();
}

void AHeistPlayerController::OpenMap()
{
	if (MapScreen.IsValid()) { return; }
	MapScreen = SNew(SHeistMapScreen).Owner(this);
	ShowMenuWidget(MapScreen.ToSharedRef(), 45);
	SetPause(true);
	RefreshInputMode();
}

void AHeistPlayerController::CloseMap()
{
	RemoveMenuWidget(MapScreen);
	SetPause(false);
	RefreshInputMode();
}

void AHeistPlayerController::SetWaypoint(const FVector2D& World)
{
	bHasWaypoint = true;
	Waypoint = World;
}

void AHeistPlayerController::ClearWaypoint()
{
	bHasWaypoint = false;
}

void AHeistPlayerController::OpenCarPicker()
{
	if (CarPicker.IsValid() || !AdminModeAvailable()) { return; }
	CarPicker = SNew(SHeistCarPicker).Owner(this);
	ShowMenuWidget(CarPicker.ToSharedRef(), 50);
	SetPause(true);
	RefreshInputMode();
}

void AHeistPlayerController::CloseCarPicker()
{
	RemoveMenuWidget(CarPicker);
	SetPause(false);
	RefreshInputMode();
}

bool AHeistPlayerController::SpawnCarInFront(FName ModelId)
{
	AHeistPlayerCharacter* C = GetHeistCharacter();
	const FHeistVehicleSpec* Spec = HeistVehicles::Find(ModelId);
	if (!AdminModeAvailable() || !C || !Spec || GetDrivenVehicle()) { return false; }
	// Ahead of where the camera looks, on whatever is below that spot (street, deck, car park).
	FVector Fwd = GetControlRotation().Vector().GetSafeNormal2D();
	if (Fwd.IsNearlyZero()) { Fwd = C->GetActorForwardVector().GetSafeNormal2D(); }
	const FVector Ahead = C->GetActorLocation() + Fwd * (Spec->Length * 0.5f + 350.f);
	FCollisionQueryParams Q(TEXT("HeistGarage"), false, C);
	if (GarageCar.IsValid()) { Q.AddIgnoredActor(GarageCar.Get()); }
	FHitResult Hit;
	const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, Ahead + FVector(0.f, 0.f, 300.f), Ahead - FVector(0.f, 0.f, 30000.f), ECC_Visibility, Q);
	float Surface = 0.f;
	if (!bGround || AHeistWaterBody::FindWaterAt(GetWorld(), Hit.ImpactPoint + FVector(0.f, 0.f, 30.f), Surface))
	{
		HandleToast(LOCTEXT("GarageNoRoad", "No road here"), LOCTEXT("GarageNoRoadBody", "Face a street, a car park or the highway and try again."));
		return false;
	}
	if (GarageCar.IsValid()) { GarageCar->Destroy(); }
	const float Lift = Spec->Ride + 4.f + (Spec->Height - Spec->Ride - 4.f) * 0.5f + 8.f;
	const FTransform Xf(Fwd.Rotation(), Hit.ImpactPoint + FVector(0.f, 0.f, Lift));
	AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!V) { return false; }
	V->ModelId = ModelId;
	V->PaintIndex = FMath::RandRange(0, FMath::Max(0, Spec->Paints.Num() - 1));
	V->FinishSpawning(Xf);
	GarageCar = V;
	// Flying: come down by the driver's door, facing the car.
	if (C->IsAdminFlying())
	{
		const FTransform Stand = V->GetDoorStandTransform();
		C->TeleportTo(Stand.GetLocation() + FVector(0.f, 0.f, 100.f), FRotator(0.f, V->GetDoorOutward().Rotation().Yaw + 180.f, 0.f));
		SetAdminMode(false);
	}
	HandleToast(LOCTEXT("GarageReady", "From the garage"), FText::FromString(Spec->DisplayName()));
	UE_LOG(LogTemp, Display, TEXT("Heist: garage spawned %s at %s"), *ModelId.ToString(), *Xf.GetLocation().ToString());
	return true;
}

void AHeistPlayerController::OpenJournal()
{
	if (Journal.IsValid()) { return; }
	Journal = SNew(SHeistJournal).Owner(this);
	ShowMenuWidget(Journal.ToSharedRef(), 50);
	SetPause(true);
	RefreshInputMode();
}

void AHeistPlayerController::CloseJournal()
{
	RemoveMenuWidget(Journal);
	SetPause(false);
	RefreshInputMode();
}

void AHeistPlayerController::RefreshInputMode()
{
	TSharedPtr<SWidget> Menu = PauseMenu.IsValid() ? PauseMenu : (Journal.IsValid() ? Journal : (CarPicker.IsValid() ? CarPicker : MapScreen));
	if (Menu.IsValid())
	{
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(Menu);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
}

FString AHeistPlayerController::CurrentAreaName() const
{
	const UHeistStorySubsystem* Story = GetStory();
	return Story ? Story->GetState().AreaName : FString();
}

bool AHeistPlayerController::SaveGame()
{
	UGameInstance* GI = GetGameInstance();
	UHeistCampaignSubsystem* Campaign = GI ? GI->GetSubsystem<UHeistCampaignSubsystem>() : nullptr;
	UHeistStorySubsystem* Story = GetStory();
	if (!Campaign || !Story) { return false; }
	if (const APawn* P = GetPawn())
	{
		// While flying in admin mode the save records where Eli would land, never a point in mid-air.
		const AHeistPlayerCharacter* C = GetHeistCharacter();
		FVector Where = C && C->IsAdminFlying() ? C->GetAdminLandingPoint() : P->GetActorLocation();
		// At the wheel the save puts Eli back on the pavement beside the car (cars are not saved yet).
		if (const AHeistVehicle* V = GetDrivenVehicle()) { Where = V->GetDoorStandTransform().GetLocation() + FVector(0.f, 0.f, 92.f); }
		Story->CapturePlayerTransform(Where, FRotator(0.f, P->GetActorRotation().Yaw, 0.f), CurrentAreaName());
	}
	const bool bOk = Campaign->SaveActiveSlot();
	HandleToast(bOk ? LOCTEXT("Saved", "Game saved") : LOCTEXT("SaveFailed", "Save failed"),
		bOk ? FText::Format(LOCTEXT("SavedBody", "Slot {0}"), FText::FromString(UHeistCampaignSubsystem::SlotLetter(Campaign->GetActiveSlot())))
			: LOCTEXT("SaveFailedBody", "Couldn't save just now. Give it a second and try again."));
	UE_LOG(LogTemp, Display, TEXT("Heist: save to Slot %s %s"), *UHeistCampaignSubsystem::SlotLetter(Campaign->GetActiveSlot()), bOk ? TEXT("succeeded") : TEXT("FAILED"));
	return bOk;
}

void AHeistPlayerController::ReturnToMainMenu(bool bSaveFirst)
{
	if (bSaveFirst) { SaveGame(); }
	SetPause(false);
	UGameplayStatics::OpenLevel(this, FName(HeistMaps::MainMenu), true, HeistMaps::MenuGameOption);
}

void AHeistPlayerController::ApplySettings(const FHeistSettings& NewSettings)
{
	Settings = NewSettings;
	Settings.Save();
	Settings.ApplyGraphics();
	Settings.ApplyToWorld(GetWorld());
	if (AHeistPlayerCharacter* C = GetHeistCharacter()) { C->SetFieldOfView(Settings.FieldOfView); }
}

// ------------------------------------------------------------------ Story events

void AHeistPlayerController::HandleMissionCompleted(const FHeistMissionDef& Mission)
{
	if (Hud.IsValid()) { Hud->ShowMissionPassed(Mission); }
	// Autosave at every mission end, into the slot the player chose.
	if (UHeistStorySubsystem* Story = GetStory())
	{
		if (const APawn* P = GetPawn()) { Story->CapturePlayerTransform(P->GetActorLocation(), P->GetActorRotation(), CurrentAreaName()); }
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UHeistCampaignSubsystem* Campaign = GI->GetSubsystem<UHeistCampaignSubsystem>()) { Campaign->SaveActiveSlot(); }
	}
}

void AHeistPlayerController::HandleToast(const FText& Title, const FText& Body)
{
	if (Hud.IsValid()) { Hud->ShowToast(Title, Body); }
}

#undef LOCTEXT_NAMESPACE
