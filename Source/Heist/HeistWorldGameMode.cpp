#include "HeistWorldGameMode.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HeistDevShots.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "HeistSettings.h"
#include "HeistStorySubsystem.h"
#include "HeistWorldActors.h"
#include "HeistCampaignSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

AHeistWorldGameMode::AHeistWorldGameMode()
{
	DefaultPawnClass = AHeistPlayerCharacter::StaticClass();
	PlayerControllerClass = AHeistPlayerController::StaticClass();
}

AActor* AHeistWorldGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// New games begin at the start tagged "NewGame" (inside the pawn shop).
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (It->PlayerStartTag == TEXT("NewGame")) { return *It; }
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

APawn* AHeistWorldGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	FTransform Where = SpawnTransform;
	const UHeistStorySubsystem* Story = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHeistStorySubsystem>() : nullptr;
	if (Story && Story->GetState().bHasPlayerTransform)
	{
		// A continued game: put Eli back where he was saved. Movement stays frozen until
		// the cells around this point have streamed in (see AHeistPlayerController).
		Where = FTransform(Story->GetState().PlayerRotation, Story->GetState().PlayerLocation + FVector(0.f, 0.f, 5.f));
		UE_LOG(LogTemp, Display, TEXT("Heist: restoring player at %s"), *Where.GetLocation().ToString());
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Params.Instigator = GetInstigator();
	APawn* Pawn = GetWorld()->SpawnActor<APawn>(GetDefaultPawnClassForController(NewPlayer), Where, Params);
	if (NewPlayer && Pawn) { NewPlayer->SetControlRotation(Where.Rotator()); }
	return Pawn;
}

void AHeistWorldGameMode::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	if (HeistDevShots::IsEnabled()) { RunWorldShots(); }
#endif
}

#if !UE_BUILD_SHIPPING
void AHeistWorldGameMode::RunWorldShots()
{
	auto PC = [this]() { return Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0)); };
	auto Story = [this]() { return GetGameInstance()->GetSubsystem<UHeistStorySubsystem>(); };
	auto Teleport = [this](const FVector& Loc, float Yaw, float Pitch = -10.f)
	{
		if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0))
		{
			if (APawn* Pawn = P->GetPawn())
			{
				Pawn->TeleportTo(Loc, FRotator(0.f, Yaw, 0.f));
				P->SetControlRotation(FRotator(Pitch, Yaw, 0.f));
			}
		}
	};
	auto FindActor = [this](FName Id) -> AActor*
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (const IHeistInteractable* I = Cast<IHeistInteractable>(*It); I && I->GetInteractId() == Id) { return *It; }
		}
		return nullptr;
	};

	TSharedRef<HeistDevShots::FSequence> Seq = HeistDevShots::FSequence::Create(this);
	Seq->Wait(0.4f).Shot(TEXT("HeistWorldLoading"))
	.WaitUntil([PC]() { return PC() && PC()->IsWorldReady(); }, 60.f)
	.Wait(1.5f)
	.Do([Story]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: world ready; mission index %d step %d"), Story()->GetState().MissionIndex, Story()->GetState().MissionStep); })
	.Shot(TEXT("HeistSpawn"))
	// Walk up to Rosa and talk (only meaningful on a new game).
	.Do([FindActor, Teleport]()
	{
		if (AActor* Rosa = FindActor(TEXT("Rosa")))
		{
			const FVector Front = Rosa->GetActorLocation() + Rosa->GetActorForwardVector() * 205.f; // customer side of the counter
			Teleport(FVector(Front.X, Front.Y, Rosa->GetActorLocation().Z + 5.f), (Rosa->GetActorLocation() - Front).Rotation().Yaw);
		}
	})
	.Wait(1.0f).Shot(TEXT("HeistRosaPrompt"))
	.Do([PC]() { if (PC()) { PC()->DevInteract(); } })
	.Wait(1.0f)
	.Do([PC]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: conversation active=%d"), PC() && PC()->DevIsDialogueActive()); })
	.Shot(TEXT("HeistDialogue"))
	.Do([PC]() { for (int32 i = 0; i < 8 && PC() && PC()->DevIsDialogueActive() && PC()->GetDialogueView().Choices.Num() == 0; ++i) { PC()->DevInteract(); } })
	.Wait(0.5f).Shot(TEXT("HeistDialogueChoices"))
	.Do([PC]()
	{
		// Pick the last topic ("Let me get my things") and read to the end.
		if (!PC()) { return; }
		PC()->PickDialogueChoice(PC()->GetDialogueView().Choices.Num() - 1);
		for (int32 i = 0; i < 8 && PC()->DevIsDialogueActive(); ++i) { PC()->DevInteract(); }
	})
	.Wait(0.8f)
	.Do([Story]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: after Rosa, mission step %d"), Story()->GetState().MissionStep); })
	.Shot(TEXT("HeistObjective2"))
	.Do([PC]() { if (PC()) { PC()->OpenPauseMenu(); } })
	.Wait(0.6f).Shot(TEXT("HeistPause"))
	.Do([PC]() { if (PC()) { const bool bOk = PC()->SaveGame(); UE_LOG(LogTemp, Display, TEXT("HeistShots: pause-menu save ok=%d"), bOk); PC()->ClosePauseMenu(); } })
	.Do([PC]() { if (PC()) { PC()->DevOpenSettings(false); } })
	.Wait(0.6f).Shot(TEXT("HeistSettings"))
	.Do([PC]() { if (PC()) { PC()->ClosePauseMenu(); PC()->DevOpenSettings(true); } })
	.Wait(0.6f).Shot(TEXT("HeistSettingsHighWarning"))
	.Do([PC]() { if (PC()) { PC()->ClosePauseMenu(); } })
	.Do([PC]() { if (PC()) { PC()->OpenJournal(); } })
	.Wait(0.6f).Shot(TEXT("HeistJournal"))
	.Do([PC]() { if (PC()) { PC()->CloseJournal(); } });

	// Fly the camera through the authored viewpoints (tagged "HeistShot_<Name>") for visual review.
	TArray<AActor*> Views;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		for (const FName& Tag : It->Tags) { if (Tag.ToString().StartsWith(TEXT("HeistShot_"))) { Views.Add(*It); } }
	}
	Views.Sort([](const AActor& A, const AActor& B) { return A.GetName() < B.GetName(); });
	for (AActor* View : Views)
	{
		FString Name;
		for (const FName& Tag : View->Tags) { if (Tag.ToString().StartsWith(TEXT("HeistShot_"))) { Name = Tag.ToString(); } }
		TWeakObjectPtr<AActor> WeakView = View;
		Seq->Do([this, WeakView]()
		{
			APlayerController* P = UGameplayStatics::GetPlayerController(this, 0);
			if (P && WeakView.IsValid()) { P->SetViewTargetWithBlend(WeakView.Get(), 0.f); }
		});
		// Outdoor views wait for the eye to adapt from the interior (as the player's would).
		const bool bOutdoor = !Name.Contains(TEXT("Entrance")) && !Name.Contains(TEXT("Guitar")) && !Name.Contains(TEXT("Counter"))
			&& !Name.Contains(TEXT("Electronics")) && !Name.Contains(TEXT("Office")) && !Name.Contains(TEXT("Storage"));
		// The city streams around the camera: wait for its cells before judging the view.
		Seq->Wait(0.5f).WaitUntil([this]()
		{
			UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
			return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading();
		}, 25.f)
		.Wait(bOutdoor ? 3.0f : 2.0f)
		.Do([this, Name]()
		{
			const AHeistPlayerController* P = Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
			UE_LOG(LogTemp, Display, TEXT("HeistShots: view %s fps %.1f"), *Name, P ? P->GetFps() : 0.f);
		})
		.Shot(*Name.Replace(TEXT("HeistShot_"), TEXT("HeistView_")));
	}
	// Graphics presets: the same views in HIGH and LOW with the frame cap off, so the cost shows in
	// the log ("HeistShots: preset ..."). The player's own settings are restored afterwards.
	{
		const FHeistSettings Original = FHeistSettings::Load();
		TArray<TWeakObjectPtr<AActor>> PresetViews;
		for (AActor* View : Views)
		{
			for (const FName& Tag : View->Tags)
			{
				const FString T = Tag.ToString();
				if (T.Contains(TEXT("20_Skyline")) || T.Contains(TEXT("22_Calusa")) || T.Contains(TEXT("23_CityHall")) || T.Contains(TEXT("04_Counter"))) { PresetViews.Add(View); }
			}
		}
		for (const EHeistGraphics G : { EHeistGraphics::High, EHeistGraphics::Low })
		{
			Seq->Do([this, G]()
			{
				if (AHeistPlayerController* P = Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					FHeistSettings S = P->GetSettings();
					S.Graphics = G;
					S.FrameLimit = 3;
					S.bVSync = false;
					P->ApplySettings(S);
				}
			});
			for (const TWeakObjectPtr<AActor>& WeakView : PresetViews)
			{
				FString Name;
				if (WeakView.IsValid()) { for (const FName& Tag : WeakView->Tags) { if (Tag.ToString().StartsWith(TEXT("HeistShot_"))) { Name = Tag.ToString(); } } }
				const FString Shot = Name.Replace(TEXT("HeistShot_"), G == EHeistGraphics::High ? TEXT("HeistHigh_") : TEXT("HeistLow_"));
				Seq->Do([this, WeakView]()
				{
					APlayerController* P = UGameplayStatics::GetPlayerController(this, 0);
					if (P && WeakView.IsValid()) { P->SetViewTargetWithBlend(WeakView.Get(), 0.f); }
				})
				.Wait(0.5f).WaitUntil([this]()
				{
					UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
					return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading();
				}, 25.f)
				.Wait(4.0f)
				.Do([this, Shot]()
				{
					const AHeistPlayerController* P = Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
					UE_LOG(LogTemp, Display, TEXT("HeistShots: preset %s fps %.1f"), *Shot, P ? P->GetFps() : 0.f);
				})
				.Shot(*Shot);
			}
		}
		Seq->Do([this, Original]()
		{
			if (AHeistPlayerController* P = Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0))) { P->ApplySettings(Original); }
		});
	}

	Seq->Do([this]()
	{
		APlayerController* P = UGameplayStatics::GetPlayerController(this, 0);
		if (P && P->GetPawn()) { P->SetViewTargetWithBlend(P->GetPawn(), 0.f); }
	})
	.Wait(0.5f);

	// Play Mission 1 to the end from whatever step the slot is on, checking each step.
	auto TalkThrough = [PC]()
	{
		if (!PC()) { return; }
		PC()->DevInteract();
		for (int32 i = 0; i < 12 && PC()->DevIsDialogueActive(); ++i)
		{
			if (PC()->GetDialogueView().Choices.Num() > 0) { PC()->PickDialogueChoice(PC()->GetDialogueView().Choices.Num() - 1); }
			else { PC()->DevInteract(); }
		}
	};
	auto GoToRosa = [FindActor, Teleport]()
	{
		if (AActor* Rosa = FindActor(TEXT("Rosa")))
		{
			const FVector Front = Rosa->GetActorLocation() + Rosa->GetActorForwardVector() * 205.f;
			Teleport(FVector(Front.X, Front.Y, Rosa->GetActorLocation().Z + 5.f), (Rosa->GetActorLocation() - Front).Rotation().Yaw);
		}
	};
	auto Step = [Story]() { return Story()->GetState().MissionIndex == 0 ? Story()->GetState().MissionStep : -1; };
	Seq->Do([GoToRosa, Step]() { if (Step() == 0) { GoToRosa(); } }).Wait(0.8f)
	.Do([TalkThrough, Step]() { if (Step() == 0) { TalkThrough(); } }).Wait(0.5f)
	.Do([Step]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: M1 after first talk, step %d"), Step()); })
	.Do([FindActor, Teleport, Step]()
	{
		if (Step() != 1) { return; }
		if (AActor* Box = FindActor(TEXT("Lockbox")))
		{
			// Stand on the office-door side of the desk, facing the lockbox.
			const FVector L = Box->GetActorLocation();
			const FVector Stand(L.X, L.Y + 80.f, L.Z - 76.f + 92.f);
			Teleport(Stand, (L - Stand).Rotation().Yaw, -30.f);
		}
	}).Wait(0.8f)
	.Do([PC, Step, this]()
	{
		const int32 Before = Step();
		const IHeistInteractable* Focus = PC() ? PC()->GetFocusedInteractable() : nullptr;
		UE_LOG(LogTemp, Display, TEXT("HeistShots: lockbox focused=%d"), Focus && Focus->GetInteractId() == TEXT("Lockbox"));
		if (Before == 1 && PC()) { PC()->DevInteract(); }
	}).Wait(1.0f).Shot(TEXT("HeistLockboxOpen"))
	.Do([Story, this]()
	{
		const UHeistCampaignSubsystem* C = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>();
		UE_LOG(LogTemp, Display, TEXT("HeistShots: M1 after lockbox, step %d, keys=%d, cash=%d"), Story()->GetState().MissionStep,
			Story()->HasFlag(TEXT("Item_TruckKeys")), C ? C->Money : -1);
	})
	.Do([GoToRosa, Step]() { if (Step() == 2) { GoToRosa(); } }).Wait(0.8f)
	.Do([TalkThrough, Step]() { if (Step() == 2) { TalkThrough(); } }).Wait(0.5f)
	.Do([Step]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: M1 after briefing, step %d"), Step()); })
	.Do([FindActor, Teleport, Step]()
	{
		if (Step() != 3) { return; }
		if (AActor* Rosa = FindActor(TEXT("Rosa")))
		{
			// Out the front doors onto the sidewalk (shop frame: x 8, y -2).
			const FVector R = Rosa->GetActorLocation();
			Teleport(FVector(R.X + 80.f, R.Y + 1285.f, R.Z + 5.f), 90.f);
		}
	}).Wait(2.0f)
	.Do([Story]()
	{
		const FHeistWorldState& W = Story()->GetState();
		FText Why;
		const bool bCan = Story()->CanStartNextMission(&Why);
		UE_LOG(LogTemp, Display, TEXT("HeistShots: M1 complete=%d, mission index %d, next startable=%d (%s)"),
			W.CompletedMissions.Contains(TEXT("M01_FreshAir")), W.MissionIndex, bCan, *Why.ToString());
	})
	.Shot(TEXT("HeistMissionPassed"))
	.Do([Story]() { Story()->SetPlayMode(EHeistPlayMode::FreeRoam); UE_LOG(LogTemp, Display, TEXT("HeistShots: free roam=%d"), Story()->GetPlayMode() == EHeistPlayMode::FreeRoam); })
	.Wait(1.0f).Shot(TEXT("HeistFreeRoam"))
	.Do([Story]() { Story()->SetPlayMode(EHeistPlayMode::Storyline); })
	.Do([PC]() { if (PC()) { PC()->OpenJournal(); } }).Wait(0.8f).Shot(TEXT("HeistJournalAfterM1"))
	.Do([PC]() { if (PC()) { PC()->CloseJournal(); UE_LOG(LogTemp, Display, TEXT("HeistShots: final save ok=%d"), PC()->SaveGame()); } })
	.Wait(0.5f)
	.Do([PC]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: average fps %.1f"), PC() ? PC()->GetFps() : 0.f); })
	.Do([]() { FPlatformMisc::RequestExit(false); });
	Seq->Start();
}
#endif
