#include "HeistWorldGameMode.h"
#include "HeistStoryStage.h"

#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerStart.h"
#include "HeistDevShots.h"
#include "HeistMaps.h"
#include "SHeistMapView.h"
#include "HeistMap.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "HeistSettings.h"
#include "HeistStorySubsystem.h"
#include "HeistWorldActors.h"
#include "HeistCampaignSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "Engine/OverlapResult.h"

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
	// The city is only entered through the title screen, with a save slot chosen. Pressing Play in
	// the editor on this map (or opening it any other way) goes to the start screen first.
	// -HeistSkipFront starts here directly (new game in no slot; saving is disabled) for quick tests.
	const UHeistCampaignSubsystem* Campaign = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>() : nullptr;
	if (Campaign && Campaign->GetActiveSlot() == INDEX_NONE && !FParse::Param(FCommandLine::Get(), TEXT("HeistSkipFront")))
	{
		UE_LOG(LogTemp, Display, TEXT("Heist: no save slot chosen; going to the start screen"));
		UGameplayStatics::OpenLevel(this, FName(HeistMaps::MainMenu), true, HeistMaps::MenuGameOption);
		return;
	}
	// Chapters 4 and 5: late-story people, the heist's objects and the vault (see HeistStoryStage.h).
	GetWorld()->SpawnActor<AHeistStoryStage>();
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
	// -HeistOnly=a,b: only the named expansion sections (quick checks while building a feature).
	FString OnlyList;
	if (FParse::Value(FCommandLine::Get(), TEXT("HeistOnly="), OnlyList, false))
	{
		TArray<FString> Only;
		OnlyList.ParseIntoArray(Only, TEXT(","));
		Seq->WaitUntil([PC]() { return PC() && PC()->IsWorldReady(); }, 90.f).Wait(1.0f).Shot(TEXT("HeistSpawn"));
		AddExpansionShots(Seq, Only);
		Seq->Do([PC]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: average fps %.1f"), PC() ? PC()->GetFps() : 0.f); })
		.Do([]() { FPlatformMisc::RequestExit(false); });
		Seq->Start();
		return;
	}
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

	// Movement: crouch (idle, walk, no standing up under a low ceiling), pushing props (light ones
	// must not fly), swimming (enter, crawl, tread, climb back out onto the promenade).
	{
		auto Char = [this]() { APlayerController* P = UGameplayStatics::GetPlayerController(this, 0); return P ? Cast<AHeistPlayerCharacter>(P->GetPawn()) : nullptr; };
		auto CityToWorld = [](double X, double Y, double Z) { return FVector(X * 100.0, -Y * 100.0, Z * 100.0); };
		TSharedRef<TWeakObjectPtr<AActor>> Ceiling = MakeShared<TWeakObjectPtr<AActor>>();
		TSharedRef<TArray<TWeakObjectPtr<AActor>>> Boxes = MakeShared<TArray<TWeakObjectPtr<AActor>>>();
		TSharedRef<TArray<float>> MaxSpeed = MakeShared<TArray<float>>();
		auto SpawnCube = [this](const FVector& Where, const FVector& Scale, float Mass, bool bPhysics) -> AActor*
		{
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Where, FRotator::ZeroRotator);
			if (!A || !Cube) { return A; }
			UStaticMeshComponent* C = A->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Cube);
			A->SetActorScale3D(Scale);
			if (bPhysics)
			{
				C->SetCollisionProfileName(TEXT("PhysicsActor"));
				C->SetMassOverrideInKg(NAME_None, Mass, true);
				C->SetSimulatePhysics(true);
			}
			return A;
		};
		// Teleport, hold still until the cells there have streamed in and there is a floor, release.
		auto Settle = [this, Seq, Char, Teleport](const FVector& Loc, float Yaw, float Pitch)
		{
			Seq->Do([Char, Teleport, Loc, Yaw, Pitch]() { if (AHeistPlayerCharacter* C = Char()) { C->SetMovementLocked(true); } Teleport(Loc, Yaw, Pitch); })
			.Wait(0.3f)
			.WaitUntil([this, Loc]()
			{
				UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
				FHitResult Hit;
				const bool bFloor = GetWorld()->LineTraceSingleByChannel(Hit, Loc, Loc - FVector(0, 0, 400.f), ECC_Visibility);
				return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading() && bFloor;
			}, 25.f)
			.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetMovementLocked(false); } })
			.Wait(0.8f);
		};
		Settle(CityToWorld(190.0, 102.3, 0.97), 0.f, -12.f);
		Seq->Do([this, Char]()
		{
			if (AHeistPlayerCharacter* C = Char())
			{
				FHitResult Hit;
				const FVector L = C->GetActorLocation();
				const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, L, L - FVector(0, 0, 400.f), ECC_Pawn, FCollisionQueryParams(TEXT("HeistDbg"), false, C));
				UE_LOG(LogTemp, Display, TEXT("HeistShots: crouch spot %s mode=%d floor=%d %s z=%.0f"), *L.ToString(), (int32)C->GetCharacterMovement()->MovementMode.GetValue(),
					bHit, bHit ? *GetNameSafe(Hit.GetActor()) : TEXT("-"), bHit ? Hit.ImpactPoint.Z : 0.f);
			}
		})
		.Wait(0.2f)
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->ToggleCrouch(); } })
		.Wait(1.0f)
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { UE_LOG(LogTemp, Display, TEXT("HeistShots: crouch crouched=%d halfheight=%.0f"), C->bIsCrouched, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); } })
		.Shot(TEXT("HeistCrouchIdle"))
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector(1, 0, 0)); } })
		.Wait(1.3f)
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { UE_LOG(LogTemp, Display, TEXT("HeistShots: crouch walk speed %.0f"), C->GetVelocity().Size2D()); } })
		.Shot(TEXT("HeistCrouchWalk"))
		.Do([Char, Ceiling, SpawnCube]()
		{
			AHeistPlayerCharacter* C = Char();
			if (!C) { return; }
			C->SetDevMoveInput(FVector::ZeroVector);
			// A 1.45 m ceiling right above him: standing (1.8 m) must be refused.
			const FVector Feet = C->GetActorLocation() - FVector(0, 0, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			*Ceiling = SpawnCube(Feet + FVector(0, 0, 145.f + 50.f), FVector(3.f, 3.f, 1.f), 0.f, false);
			C->ToggleCrouch();
		})
		.Wait(0.6f)
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { UE_LOG(LogTemp, Display, TEXT("HeistShots: under low ceiling, still crouched=%d"), C->bIsCrouched); } })
		.Shot(TEXT("HeistCrouchUnderCeiling"))
		.Do([Ceiling]() { if (Ceiling->IsValid()) { (*Ceiling)->Destroy(); } })
		.Wait(0.8f)
		.Wait(1.0f)
		.Do([Char, Ceiling]()
		{
			if (AHeistPlayerCharacter* C = Char())
			{
				UE_LOG(LogTemp, Display, TEXT("HeistShots: ceiling removed (gone=%d), stood up=%d wants=%d mode=%d"), !Ceiling->IsValid(), !C->bIsCrouched,
					C->GetCharacterMovement()->bWantsToCrouch, (int32)C->GetCharacterMovement()->MovementMode.GetValue());
				// What would a standing capsule touch here?
				TArray<FOverlapResult> Hits;
				FCollisionQueryParams Q(TEXT("HeistStandCheck"), false, C);
				const float R = C->GetCapsuleComponent()->GetScaledCapsuleRadius();
				const FVector At = C->GetActorLocation() + FVector(0, 0, 90.f - C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
				C->GetWorld()->OverlapMultiByChannel(Hits, At, FQuat::Identity, C->GetCapsuleComponent()->GetCollisionObjectType(), FCollisionShape::MakeCapsule(R, 90.f), Q);
				for (const FOverlapResult& O : Hits)
				{
					UE_LOG(LogTemp, Display, TEXT("HeistShots:   standing capsule touches %s (%s) blocking=%d"), *GetNameSafe(O.GetActor()), *GetNameSafe(O.GetComponent()), O.bBlockingHit);
				}
			}
		})
		.Shot(TEXT("HeistStoodUp"))
		// Props: a 2 kg box and a 60 kg crate in his path.
		;
		Settle(CityToWorld(224.0, 102.3, 0.97), 0.f, -15.f);
		Seq->Do([CityToWorld, Boxes, SpawnCube, MaxSpeed]()
		{
			const FVector Start = CityToWorld(224.0, 102.3, 0.97);
			Boxes->Reset();
			MaxSpeed->Init(0.f, 2);
			Boxes->Add(SpawnCube(Start + FVector(160.f, -12.f, -45.f), FVector(0.5f), 3.f, true));   // a 50 cm cardboard box (taller than a step)
			Boxes->Add(SpawnCube(Start + FVector(420.f, 10.f, -40.f), FVector(0.7f), 60.f, true));
			for (const TWeakObjectPtr<AActor>& B : *Boxes) { UE_LOG(LogTemp, Display, TEXT("HeistShots: push box spawned=%d at %s"), B.IsValid(), B.IsValid() ? *B->GetActorLocation().ToString() : TEXT("-")); }
		})
		.Wait(1.0f)
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector(1, 0, 0)); } })
		.WaitUntil([Boxes, MaxSpeed, Start = FPlatformTime::Seconds()]() mutable
		{
			for (int32 i = 0; i < Boxes->Num(); ++i)
			{
				if (const AActor* B = (*Boxes)[i].Get()) { (*MaxSpeed)[i] = FMath::Max((*MaxSpeed)[i], (float)B->GetVelocity().Size()); }
			}
			return false;
		}, 2.5f)
		.Do([Char, Boxes, MaxSpeed]()
		{
			if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector::ZeroVector); }
			UE_LOG(LogTemp, Display, TEXT("HeistShots: push max speed light box %.0f cm/s, heavy crate %.0f cm/s (jog %.0f)"), (*MaxSpeed)[0], (*MaxSpeed)[1], AHeistPlayerCharacter::JogSpeed);
			for (const TWeakObjectPtr<AActor>& B : *Boxes) { UE_LOG(LogTemp, Display, TEXT("HeistShots: push box now at %s"), B.IsValid() ? *B->GetActorLocation().ToString() : TEXT("-")); }
		})
		.Shot(TEXT("HeistPushProps"))
		.Do([Boxes]() { for (const TWeakObjectPtr<AActor>& B : *Boxes) { if (B.IsValid()) { B->Destroy(); } } })
		// Swimming: off the promenade into the bay, crawl, tread water, climb back out.
		;
		Settle(CityToWorld(-603.0, 62.0, 0.97), 180.f, -10.f);
		Seq->Wait(0.2f)
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector(-1, 0, 0)); } })
		.Wait(2.2f)
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->Jump(); UE_LOG(LogTemp, Display, TEXT("HeistShots: vault over the railing started=%d at x %.1f m"), C->IsClimbingOut(), C->GetActorLocation().X / 100.f); } })
		.Wait(3.5f)
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { UE_LOG(LogTemp, Display, TEXT("HeistShots: swim in water=%d swimming=%d speed %.0f z %.0f"), C->IsInWaterNow(), C->GetCharacterMovement()->IsSwimming(), C->GetVelocity().Size2D(), C->GetActorLocation().Z); } })
		.Shot(TEXT("HeistSwimForward"))
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector::ZeroVector); } })
		.Wait(2.0f)
		.Shot(TEXT("HeistSwimTread"))
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector(1, 0, 0)); } })
		.WaitUntil([Char]() { const AHeistPlayerCharacter* C = Char(); return C && !C->IsInWaterNow() && !C->IsClimbingOut(); }, 12.f)
		.Wait(0.6f)
		.Do([Char]()
		{
			if (AHeistPlayerCharacter* C = Char())
			{
				C->SetDevMoveInput(FVector::ZeroVector);
				UE_LOG(LogTemp, Display, TEXT("HeistShots: climbed out=%d at x %.1f m (seawall at -610)"), !C->IsInWaterNow(), C->GetActorLocation().X / 100.f);
			}
		})
		.Shot(TEXT("HeistClimbOut"));
	}

	// Doors: each must swing to the side its data says (rooms inward, entrances outward).
	Seq->Do([this, Teleport]() { Teleport(FVector(18800.f, -1600.f, 97.f), 90.f, -10.f); })   // inside the pawn shop
	.Wait(0.5f)
	.WaitUntil([this]()
	{
		UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
		return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading() && TActorIterator<AHeistDoor>(GetWorld());
	}, 25.f)
	.Do([this]()
	{
		for (TActorIterator<AHeistDoor> It(GetWorld()); It; ++It) { if (!It->bLocked) { It->Interact(nullptr); } }
	})
	.Wait(1.5f)
	.Do([this]()
	{
		int32 Good = 0, Total = 0;
		for (TActorIterator<AHeistDoor> It(GetWorld()); It; ++It)
		{
			if (It->bLocked || It->OpenTowardX == 0.f) { continue; }
			++Total;
			const float TipX = It->GetLeafTipLocalX();
			const bool bOk = FMath::Sign(TipX) == FMath::Sign(It->OpenTowardX) && FMath::Abs(TipX) > 30.f;
			Good += bOk ? 1 : 0;
			UE_LOG(LogTemp, Display, TEXT("HeistShots: door %s opens toward %+.0f, leaf tip local x %.0f -> %s"), *It->DoorName.ToString(), It->OpenTowardX, TipX, bOk ? TEXT("ok") : TEXT("WRONG"));
		}
		UE_LOG(LogTemp, Display, TEXT("HeistShots: doors swinging the right way %d/%d"), Good, Total);
	})
	.Shot(TEXT("HeistDoorsOpen"))
	.Do([this]() { for (TActorIterator<AHeistDoor> It(GetWorld()); It; ++It) { if (!It->bLocked) { It->Interact(nullptr); } } })
	.Wait(1.5f);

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
	.Shot(TEXT("HeistMissionPassed"));

	// Chapter 1 end to end: givers in order (talking to a later one first must not start anything),
	// decisions that recruit and lose crew, chapter completion.
	{
		auto Ch1Char = [this]() { APlayerController* P = UGameplayStatics::GetPlayerController(this, 0); return P ? Cast<AHeistPlayerCharacter>(P->GetPawn()) : nullptr; };
		auto Ch1World = [](double X, double Y, double Z) { return FVector(X * 100.0, -Y * 100.0, Z * 100.0); };
		auto Streamed = [this]()
		{
			UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
			return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading();
		};
		// Go to a spot, wait for it to stream, and (for an NPC) stand in front of them facing them.
		auto GoTo = [Seq, Teleport, Ch1Char, Streamed, FindActor](const FVector& Near, FName Npc)
		{
			Seq->Do([Ch1Char, Teleport, Near]() { if (AHeistPlayerCharacter* C = Ch1Char()) { C->SetMovementLocked(true); } Teleport(Near, 0.f, -8.f); })
			.Wait(0.3f).WaitUntil(Streamed, 25.f)
			.Do([Ch1Char, Teleport, FindActor, Npc]()
			{
				if (!Npc.IsNone())
				{
					if (AActor* A = FindActor(Npc))
					{
						const FVector Front = A->GetActorLocation() + A->GetActorForwardVector() * 150.f;
						Teleport(FVector(Front.X, Front.Y, A->GetActorLocation().Z + 5.f), (A->GetActorLocation() - Front).Rotation().Yaw);
					}
					else { UE_LOG(LogTemp, Warning, TEXT("HeistShots: NPC %s not found"), *Npc.ToString()); }
				}
				if (AHeistPlayerCharacter* C = Ch1Char()) { C->SetMovementLocked(false); }
			})
			.Wait(0.8f);
		};
		// Talk through a conversation; at a choice pick the one containing PickText (or the last one).
		auto Talk = [Seq, PC](const FString& PickText)
		{
			Seq->Do([PC, PickText]()
			{
				if (!PC()) { return; }
				const IHeistInteractable* F = PC()->GetFocusedInteractable();
				UE_LOG(LogTemp, Display, TEXT("HeistShots:   talking to %s"), F ? *F->GetInteractId().ToString() : TEXT("(nothing in focus)"));
				PC()->DevInteract();
				for (int32 i = 0; i < 16 && PC()->DevIsDialogueActive(); ++i)
				{
					const TArray<FText>& Choices = PC()->GetDialogueView().Choices;
					if (Choices.Num() > 0)
					{
						int32 Pick = Choices.Num() - 1;
						for (int32 k = 0; k < Choices.Num(); ++k) { if (!PickText.IsEmpty() && Choices[k].ToString().Contains(PickText)) { Pick = k; } }
						PC()->PickDialogueChoice(Pick);
					}
					else { PC()->DevInteract(); }
				}
			}).Wait(0.6f);
		};
		auto Log = [Seq, Story, this](const TCHAR* What)
		{
			const FString Label(What);
			Seq->Do([Story, this, Label]()
			{
				const FHeistWorldState& W = Story()->GetState();
				const UHeistCampaignSubsystem* C = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>();
				UE_LOG(LogTemp, Display, TEXT("HeistShots: ch1 %s -> chapter %d mission %d (%s) active=%d step %d giver=%s cash=%d"), *Label, W.Chapter, W.MissionIndex,
					Story()->GetMissions().IsValidIndex(W.MissionIndex) ? *Story()->GetMissions()[W.MissionIndex].Id.ToString() : TEXT("-"),
					W.bMissionActive, W.MissionStep, *Story()->GetAvailableGiver().ToString(), C ? C->Money : -1);
			});
		};
		Seq->Do([Story]() { Story()->SetPlayMode(EHeistPlayMode::Storyline); });
		Log(TEXT("start"));
		Seq->Do([PC]() { if (PC()) { PC()->OpenMap(); } })
		.Wait(0.8f)
		.Do([PC]()
		{
			TArray<FHeistMapMarker> M;
			HeistMap::CollectMarkers(PC(), M);
			int32 Avail = 0, Locked = 0, Side = 0;
			for (const FHeistMapMarker& K : M) { Avail += K.Priority == 30 ? 1 : 0; Locked += K.bHollow ? 1 : 0; Side += K.Priority == 15 ? 1 : 0; }
			UE_LOG(LogTemp, Display, TEXT("HeistShots: map markers: %d available main giver, %d locked givers, %d side jobs"), Avail, Locked, Side);
		})
		.Shot(TEXT("HeistMapGivers"))
		.Do([PC]() { if (PC()) { PC()->CloseMap(); } })
		.Wait(0.3f);
		GoTo(Ch1World(271.0, 7.0, 0.97), TEXT("Kenji"));       // out of order: Kenji is not the giver yet
		Talk(TEXT(""));
		Log(TEXT("after talking to Kenji first (must not start)"));
		GoTo(Ch1World(126.0, -5.0, 0.97), TEXT("June"));
		Talk(TEXT("I'll go"));
		Log(TEXT("June met"));
		GoTo(Ch1World(-452.0, 170.0, 0.97), NAME_None);           // walk into the Meridian Tower plaza
		Log(TEXT("at the tower"));
		GoTo(Ch1World(-452.0, 170.0, 0.97), TEXT("SalesRep"));
		Talk(TEXT(""));
		Seq->Shot(TEXT("HeistCh1SalesRep"));
		Log(TEXT("sales rep"));
		GoTo(Ch1World(126.0, -5.0, 0.97), TEXT("June"));
		Talk(TEXT("I'm in"));
		Log(TEXT("June's offer"));
		GoTo(Ch1World(271.0, 7.0, 0.97), TEXT("Kenji"));
		Talk(TEXT(""));
		Log(TEXT("Kenji started"));
		GoTo(Ch1World(281.0, 7.5, 0.97), NAME_None);              // Bodega La Esquina
		Log(TEXT("coffee"));
		GoTo(Ch1World(271.0, 7.0, 0.97), TEXT("Kenji"));
		Talk(TEXT("$150"));
		Log(TEXT("Kenji's deal"));
		GoTo(Ch1World(57.0, -6.5, 0.97), TEXT("Dominic"));
		Talk(TEXT(""));
		Seq->Shot(TEXT("HeistCh1Dominic"));
		Log(TEXT("Dominic started"));
		GoTo(Ch1World(289.0, 6.0, 0.97), TEXT("Benny"));
		Talk(TEXT("Taller Ruiz"));
		Log(TEXT("Benny"));
		GoTo(Ch1World(57.0, -6.5, 0.97), TEXT("Dominic"));
		Talk(TEXT(""));
		Seq->Wait(0.4f).Shot(TEXT("HeistCh1MissionPassed"))
		.Wait(6.5f).Shot(TEXT("HeistCh1ChapterComplete"));
		Log(TEXT("chapter done"));
		Seq->Do([Story]()
		{
			const FHeistWorldState& W = Story()->GetState();
			FString Crew, Dec;
			for (const TPair<FName, EHeistCrewStatus>& P : W.Crew) { Crew += FString::Printf(TEXT("%s=%d "), *P.Key.ToString(), (int32)P.Value); }
			for (const TPair<FName, FName>& P : W.Decisions) { Dec += FString::Printf(TEXT("%s=%s "), *P.Key.ToString(), *P.Value.ToString()); }
			UE_LOG(LogTemp, Display, TEXT("HeistShots: ch1 completed chapters=%d crew: %s decisions: %s"), W.CompletedChapters.Num(), *Crew, *Dec);
		});
		// Save and load: the slot must bring back exactly this story, and the other slot must not change.
		Seq->Do([this, PC, Story]()
		{
			UHeistCampaignSubsystem* C = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>();
			if (!C || !PC()) { return; }
			const int32 Slot = C->GetActiveSlot();
			const int32 Other = 1 - Slot;
			const FHeistSlotInfo OtherBefore = C->GetSlotInfo(Other);
			const FHeistWorldState Before = Story()->GetState();
			const int32 CashBefore = C->Money;
			const bool bSaved = PC()->SaveGame();
			Story()->ResetForNewGame();                       // wipe, then load it back
			const bool bLoaded = C->LoadCampaignFromSlot(Slot);
			const FHeistWorldState& After = Story()->GetState();
			const bool bSame = After.Chapter == Before.Chapter && After.MissionIndex == Before.MissionIndex && After.bMissionActive == Before.bMissionActive
				&& After.MissionStep == Before.MissionStep && After.CompletedMissions == Before.CompletedMissions && After.CompletedChapters == Before.CompletedChapters
				&& After.Decisions.OrderIndependentCompareEqual(Before.Decisions) && After.Crew.OrderIndependentCompareEqual(Before.Crew) && C->Money == CashBefore;
			const FHeistSlotInfo OtherAfter = C->GetSlotInfo(Other);
			UE_LOG(LogTemp, Display, TEXT("HeistShots: save round trip saved=%d loaded=%d identical=%d (chapter %d, %d missions done, %d decisions, %d crew, $%d); other slot untouched=%d"),
				bSaved, bLoaded, bSame, After.Chapter, After.CompletedMissions.Num(), After.Decisions.Num(), After.Crew.Num(), C->Money,
				OtherBefore.SavedAt == OtherAfter.SavedAt && OtherBefore.MissionTitle == OtherAfter.MissionTitle);
		});

		// Side job: Mrs. Ortega's letter (any time; runs alongside the story).
		GoTo(Ch1World(296.0, 169.0, 0.97), TEXT("Ortega"));
		Talk(TEXT(""));
		Seq->Do([Story]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: side job active=%s step %d"), *Story()->GetState().ActiveSideQuest.ToString(), Story()->GetState().SideQuestStep); })
		.Shot(TEXT("HeistSideJob"));
		GoTo(Ch1World(33.0, -8.0, 0.97), NAME_None);               // Iglesia de la Caridad
		Seq->Do([Story]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: side job at the church step %d"), Story()->GetState().SideQuestStep); });
		GoTo(Ch1World(296.0, 169.0, 0.97), TEXT("Ortega"));
		Talk(TEXT(""));
		Seq->Do([Story, this]()
		{
			const UHeistCampaignSubsystem* C = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>();
			UE_LOG(LogTemp, Display, TEXT("HeistShots: side job done=%d cash=%d"), Story()->GetState().CompletedSideQuests.Contains(TEXT("S_OrtegasLetter")), C ? C->Money : -1);
		});

		// The map: open, waypoint at City Hall with a street route, close, the minimap shows it.
		GoTo(Ch1World(186.0, 4.0, 0.97), NAME_None);                // outside the pawn shop
		Seq->Do([PC]() { if (PC()) { PC()->OpenMap(); } })
		.Wait(0.8f).Shot(TEXT("HeistMapOpen"))
		.Do([PC]()
		{
			if (!PC()) { return; }
			PC()->SetWaypoint(FVector2D(-405.0 * 100.0, -40.0 * 100.0));
			const AHeistMapData* D = AHeistMapData::Get(PC()->GetWorld());
			const TArray<FVector2D> R = D && PC()->GetPawn() ? D->Route(FVector2D(PC()->GetPawn()->GetActorLocation()), PC()->GetWaypoint()) : TArray<FVector2D>();
			float Len = 0.f;
			for (int32 i = 1; i < R.Num(); ++i) { Len += FVector2D::Distance(R[i - 1], R[i]); }
			TArray<FHeistMapMarker> M;
			HeistMap::CollectMarkers(PC(), M);
			UE_LOG(LogTemp, Display, TEXT("HeistShots: map data=%d points=%d route points=%d length %.0f m markers=%d"), D != nullptr, D ? D->Points.Num() : 0, R.Num(), Len / 100.f, M.Num());
		})
		.Wait(0.6f).Shot(TEXT("HeistMapWaypoint"))
		.Do([PC]() { if (PC()) { PC()->CloseMap(); } })
		.Wait(1.0f).Shot(TEXT("HeistMinimap"))
		.Do([PC]() { if (PC()) { PC()->ClearWaypoint(); } });
	}
	AddExpansionShots(Seq, TArray<FString>());
	Seq->Wait(0.2f)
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
