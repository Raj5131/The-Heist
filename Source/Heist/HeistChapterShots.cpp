// Automated playthrough of Chapters 2 and 3 (-HeistOnly=chapters): every step, both kinds of
// giver (the usual one and the stand-in when they've walked away), the tail, timed runs, cars.
#include "HeistWorldGameMode.h"

#if !UE_BUILD_SHIPPING

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HeistCampaignSubsystem.h"
#include "HeistDevShots.h"
#include "HeistInteractable.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "HeistStorySubsystem.h"
#include "HeistVehicles.h"
#include "HeistWorldActors.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

void AHeistWorldGameMode::AddChapterShots(TSharedRef<HeistDevShots::FSequence> Seq)
{
	auto PC = [this]() { return Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0)); };
	auto Story = [this]() { return GetGameInstance()->GetSubsystem<UHeistStorySubsystem>(); };
	auto Campaign = [this]() { return GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>(); };
	auto City = [](double X, double Y, double Z) { return FVector(X * 100.0, -Y * 100.0, Z * 100.0); };
	auto Streamed = [this]()
	{
		UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
		return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading();
	};
	auto FindActor = [this](FName Id) -> AActor*
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (const IHeistInteractable* I = Cast<IHeistInteractable>(*It); I && I->GetInteractId() == Id && !It->IsHidden()) { return *It; }
		}
		return nullptr;
	};
	auto FindNpc = [this](FName Id) -> AHeistNPC*
	{
		for (TActorIterator<AHeistNPC> It(GetWorld()); It; ++It) { if (It->NpcId == Id) { return *It; } }
		return nullptr;
	};
	// The pawn being played: Eli, or the car he's driving.
	auto Pawn = [PC]() -> APawn* { return PC() ? PC()->GetPawn() : nullptr; };
	auto Place = [PC, Pawn](const FVector& Loc, float Yaw)
	{
		if (APawn* P = Pawn())
		{
			P->TeleportTo(Loc, FRotator(0.f, Yaw, 0.f), false, true);
			if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(P->GetRootComponent()); Root && Root->IsSimulatingPhysics())
			{
				Root->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Root->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			}
			if (PC()) { PC()->SetControlRotation(FRotator(-10.f, Yaw, 0.f)); }
		}
	};
	auto Log = [Seq, Story, Campaign](const TCHAR* What)
	{
		const FString Label(What);
		Seq->Do([Story, Campaign, Label]()
		{
			const UHeistStorySubsystem* S = Story();
			const FHeistWorldState& W = S->GetState();
			const FHeistObjectiveStep* Step = S->GetActiveStep();
			UE_LOG(LogTemp, Display, TEXT("HeistShots: story %s -> chapter %d mission %s active=%d step %d (%s) giver=%s next='%s' cash=%d"), *Label, W.Chapter,
				S->GetMissions().IsValidIndex(W.MissionIndex) ? *S->GetMissions()[W.MissionIndex].Id.ToString() : TEXT("-"), W.bMissionActive, W.MissionStep,
				Step ? *Step->Objective.ToString() : TEXT("-"), *S->GetAvailableGiver().ToString(), *S->GetNextStepText().ToString(), Campaign() ? Campaign()->Money : -1);
		});
	};
	auto Expect = [Seq, Story](const TCHAR* What, TFunction<bool(const UHeistStorySubsystem*)> Check)
	{
		const FString Label(What);
		Seq->Do([Story, Label, Check]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: check %s: %s"), *Label, Check(Story()) ? TEXT("ok") : TEXT("FAILED")); });
	};
	auto AtStep = [](FName Mission, int32 Step)
	{
		return [Mission, Step](const UHeistStorySubsystem* S)
		{
			const FHeistMissionDef* M = S->GetActiveMission();
			return M && M->Id == Mission && S->GetState().MissionStep == Step;
		};
	};
	auto Done = [](FName Mission) { return [Mission](const UHeistStorySubsystem* S) { return S->GetState().CompletedMissions.Contains(Mission); }; };
	// Walk up to someone (or something) and face them.
	auto GoTo = [Seq, Place, Streamed, FindActor, City](FName Id, const FVector& Near)
	{
		Seq->Do([Place, Near]() { Place(Near, 0.f); })
		.Wait(0.3f).WaitUntil(Streamed, 30.f).Wait(0.3f)
		.Do([Place, FindActor, Id]()
		{
			AActor* A = FindActor(Id);
			if (!A) { UE_LOG(LogTemp, Warning, TEXT("HeistShots: %s not found"), *Id.ToString()); return; }
			const FVector Front = A->GetActorLocation() + A->GetActorForwardVector() * 150.f;
			Place(FVector(Front.X, Front.Y, A->GetActorLocation().Z + 5.f), (A->GetActorLocation() - Front).Rotation().Yaw);
		})
		.Wait(0.8f);
	};
	auto Talk = [Seq, PC](const FString& PickText)
	{
		Seq->Do([PC, PickText]()
		{
			if (!PC()) { return; }
			const IHeistInteractable* F = PC()->GetFocusedInteractable();
			UE_LOG(LogTemp, Display, TEXT("HeistShots:   talking to %s"), F ? *F->GetInteractId().ToString() : TEXT("(nothing in focus)"));
			PC()->DevInteract();
			for (int32 i = 0; i < 24 && PC()->DevIsDialogueActive(); ++i)
			{
				const TArray<FText>& Choices = PC()->GetDialogueView().Choices;
				if (Choices.Num() > 0)
				{
					int32 Pick = Choices.Num() - 1;
					for (int32 k = 0; k < Choices.Num(); ++k) { if (!PickText.IsEmpty() && Choices[k].ToString().Contains(PickText)) { Pick = k; } }
					UE_LOG(LogTemp, Display, TEXT("HeistShots:     picked \"%s\""), *Choices[Pick].ToString());
					PC()->PickDialogueChoice(Pick);
				}
				else { PC()->DevInteract(); }
			}
		}).Wait(0.6f);
	};
	// Stand at the side of an object that shows a prompt, and use it.
	auto Use = [Seq, PC, Place, Streamed, FindActor](FName Id, const FVector& Near, const TCHAR* ShotName)
	{
		const FString Shot(ShotName);
		Seq->Do([Place, Near]() { Place(Near, 0.f); })
		.Wait(0.3f).WaitUntil(Streamed, 30.f).Wait(0.3f);
		for (int32 Side = 0; Side < 4; ++Side)
		{
			Seq->Do([PC, Place, FindActor, Id, Side]()
			{
				const IHeistInteractable* F = PC() ? PC()->GetFocusedInteractable() : nullptr;
				if (F && F->GetInteractId() == Id) { return; }
				AActor* A = FindActor(Id);
				if (!A) { UE_LOG(LogTemp, Warning, TEXT("HeistShots: object %s not found"), *Id.ToString()); return; }
				const FVector Dirs[4] = { A->GetActorRightVector(), -A->GetActorRightVector(), A->GetActorForwardVector(), -A->GetActorForwardVector() };
				const FVector Stand = A->GetActorLocation() + Dirs[Side] * 120.f + FVector(0, 0, 95.f);
				Place(Stand, (A->GetActorLocation() - Stand).Rotation().Yaw);
				if (PC()) { PC()->SetControlRotation(FRotator(-28.f, (A->GetActorLocation() - Stand).Rotation().Yaw, 0.f)); }
			}).Wait(0.5f);
		}
		Seq->Do([PC, Id]()
		{
			const IHeistInteractable* F = PC() ? PC()->GetFocusedInteractable() : nullptr;
			UE_LOG(LogTemp, Display, TEXT("HeistShots:   %s in focus=%d prompt '%s'"), *Id.ToString(), F && F->GetInteractId() == Id,
				F ? *F->GetInteractPrompt(PC()).ToString() : TEXT(""));
		})
		.Shot(*Shot)
		.Do([PC, Id]() { const IHeistInteractable* F = PC() ? PC()->GetFocusedInteractable() : nullptr; if (F && F->GetInteractId() == Id) { PC()->DevInteract(); } })
		.Wait(0.6f);
	};
	TSharedRef<TWeakObjectPtr<AHeistVehicle>> Car = MakeShared<TWeakObjectPtr<AHeistVehicle>>();
	auto GetInCar = [Seq, this, PC, Pawn, Car, City, Streamed, Place](const TCHAR* Model, double X, double Y, float Yaw)
	{
		const FName M(Model);
		Seq->Do([Place, City, X, Y]() { Place(City(X + 4.0, Y, 1.0), 0.f); })
		.Wait(0.3f).WaitUntil(Streamed, 30.f)
		.Do([this, Car, City, M, X, Y, Yaw, Pawn]()
		{
			const FHeistVehicleSpec* Sp = HeistVehicles::Find(M);
			const float Lift = Sp ? Sp->Ride + 4.f + (Sp->Height - Sp->Ride - 4.f) * 0.5f + 5.f : 80.f;
			const FTransform Xf(FRotator(0.f, -Yaw, 0.f), City(X, Y, 0.0) + FVector(0, 0, Lift));
			AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!V) { return; }
			V->ModelId = M;
			V->PaintIndex = 1;
			V->FinishSpawning(Xf);
			*Car = V;
			if (APawn* P = Pawn())
			{
				const FTransform Stand = V->GetDoorStandTransform();
				P->TeleportTo(Stand.GetLocation() + FVector(0, 0, 100.f), FRotator(0.f, V->GetDoorOutward().Rotation().Yaw + 180.f, 0.f));
			}
		})
		.Wait(1.0f)
		.Do([PC, Car]() { if (PC() && Car->IsValid()) { PC()->BeginEnterVehicle(Car->Get()); } })
		.WaitUntil([PC]() { return PC() && PC()->GetDrivenVehicle() != nullptr; }, 8.f)
		.Wait(0.5f);
	};
	// Drive (teleport) the car somewhere; the areas see it arrive.
	auto Drive = [Seq, Place, Streamed, City, Pawn, Story](double X, double Y, double Z, float Yaw)
	{
		// Twice: a long jump can land before the ground there has streamed in.
		Seq->Do([Place, City, X, Y, Z, Yaw]() { Place(City(X, Y, Z) + FVector(0, 0, 90.f), -Yaw); })
		.Wait(0.3f).WaitUntil(Streamed, 30.f)
		.Do([Place, City, X, Y, Z, Yaw]() { Place(City(X, Y, Z) + FVector(0, 0, 90.f), -Yaw); })
		.Wait(0.8f)
		.Do([Pawn, Story]()
		{
			const APawn* P = Pawn();
			const FVector L = P ? P->GetActorLocation() : FVector::ZeroVector;
			UE_LOG(LogTemp, Display, TEXT("HeistShots:   drove to (%.1f, %.1f, %.1f) m in %s; step %d, %.0f s left"), L.X / 100.f, -L.Y / 100.f, L.Z / 100.f,
				P ? *P->GetClass()->GetName() : TEXT("-"), Story()->GetState().MissionStep, Story()->GetStepTimeLeft());
		});
	};
	auto GetOut = [Seq, PC]()
	{
		// Getting out takes the door plus the 2.2 s clip: wait until Eli is on his feet.
		Seq->Wait(1.0f).Do([PC]() { if (PC()) { UE_LOG(LogTemp, Display, TEXT("HeistShots:   out of the car=%d"), PC()->ExitVehicle()); } })
		.WaitUntil([PC]() { const AHeistPlayerCharacter* C = PC() ? Cast<AHeistPlayerCharacter>(PC()->GetPawn()) : nullptr; return C && !C->IsInVehicle(); }, 6.f)
		.Wait(0.5f);
	};

	const FVector AtJune = City(126.0, -5.0, 1.0), AtMara = City(-560.0, 276.0, 1.0), AtKenji = City(271.0, 7.0, 1.0), AtDominic = City(57.0, -5.0, 1.0);
	const FVector AtBenny = City(288.0, 5.0, 1.0), AtAlex = City(-603.0, -70.0, 1.0), AtGuard = City(-603.0, 216.0, 1.0);

	// ---- A new game, Chapter 1 done the way most people play it, money for the paid choices.
	// (Whatever story the run had is put back at the end.)
	// On foot first: earlier sections can leave Eli at the wheel or flying.
	// Brake to a stop, get out; if the door is blocked, put the car on an open street and try again.
	Seq->Do([PC]() { if (PC() && PC()->GetDrivenVehicle()) { PC()->DevSetDriveInput(0.f, 0.f, true); } })
	.WaitUntil([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; return !V || V->GetSpeedKmh() < 1.f; }, 10.f)
	.Do([PC]() { if (PC() && PC()->GetDrivenVehicle()) { PC()->DevClearDriveInput(); PC()->ExitVehicle(); } })
	.Wait(1.5f)
	.Do([PC, Place, City]() { if (PC() && PC()->GetDrivenVehicle()) { Place(City(186.0, 4.0, 0.0) + FVector(0, 0, 90.f), 0.f); } })
	.Wait(0.5f).WaitUntil(Streamed, 30.f).Wait(1.0f)
	.Do([PC]() { if (PC() && PC()->GetDrivenVehicle()) { PC()->ExitVehicle(); } })
	.Wait(1.5f)
	.Do([PC]() { if (PC() && !PC()->GetDrivenVehicle()) { PC()->SetAdminMode(false); } })
	.Wait(0.5f)
	.Do([PC]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: chapters start on foot=%d"), PC() && PC()->GetDrivenVehicle() == nullptr); });
	TSharedRef<FHeistWorldState> Before = MakeShared<FHeistWorldState>();
	TSharedRef<int32> CashBefore = MakeShared<int32>(0);
	Seq->Do([Story, Campaign, Before, CashBefore]()
	{
		*Before = Story()->GetState();
		*CashBefore = Campaign() ? Campaign()->Money : 0;
		Story()->ResetForNewGame();
		Story()->SetPlayMode(EHeistPlayMode::Storyline);
		Story()->DevJumpToChapter(2);
		if (Campaign()) { Campaign()->Money = 1200; }
	});
	Log(TEXT("jumped to chapter 2"));
	Expect(TEXT("chapter 2 starts with June"), [](const UHeistStorySubsystem* S) { return S->GetState().Chapter == 2 && S->GetAvailableGiver() == TEXT("June"); });

	// ---- Gala Season
	GoTo(TEXT("Mara"), AtMara);
	Talk(TEXT(""));
	Expect(TEXT("Mara can't start Gala Season before June"), [](const UHeistStorySubsystem* S) { return !S->GetState().bMissionActive; });
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT("I'll go talk"));
	Expect(TEXT("Gala Season: find Mara"), AtStep(TEXT("C2_GalaSeason"), 1));
	GoTo(TEXT("Mara"), AtMara);
	Seq->Shot(TEXT("HeistCh2_Mara"));
	Talk(TEXT("get the binder"));
	Expect(TEXT("Gala Season: binder"), AtStep(TEXT("C2_GalaSeason"), 2));
	Use(TEXT("GalaBinder"), City(-600.0, 109.0, 1.0), TEXT("HeistCh2_Binder"));
	Expect(TEXT("Gala Season: back to Mara"), AtStep(TEXT("C2_GalaSeason"), 3));
	GoTo(TEXT("Mara"), AtMara);
	Talk(TEXT("full share"));
	Expect(TEXT("Gala Season done, Mara in"), [](const UHeistStorySubsystem* S) { return S->GetState().CompletedMissions.Contains(TEXT("C2_GalaSeason")) && S->GetCrewStatus(TEXT("Mara")) == EHeistCrewStatus::Recruited; });
	Expect(TEXT("Open House from Mara"), [](const UHeistStorySubsystem* S) { return S->GetAvailableGiver() == TEXT("Mara"); });

	// ---- Open House
	GoTo(TEXT("Mara"), AtMara);
	Talk(TEXT(""));
	Expect(TEXT("Open House: walk in"), AtStep(TEXT("C2_OpenHouse"), 1));
	Seq->Do([Place, City]() { Place(City(-591.0, 165.0, 1.0), 180.f); }).Wait(0.4f).WaitUntil(Streamed, 30.f).Wait(0.8f);
	Expect(TEXT("Open House: floor plan"), AtStep(TEXT("C2_OpenHouse"), 2));
	Use(TEXT("PavilionPlan"), City(-591.0, 152.0, 1.0), TEXT("HeistCh2_FloorPlan"));
	Expect(TEXT("Open House: camera cabinet"), AtStep(TEXT("C2_OpenHouse"), 3));
	Use(TEXT("CameraBox"), City(-605.0, 210.0, 1.0), TEXT("HeistCh2_CameraCabinet"));
	Expect(TEXT("Open House: keypad"), AtStep(TEXT("C2_OpenHouse"), 4));
	Use(TEXT("ServiceKeypad"), City(-601.5, 219.0, 1.0), TEXT("HeistCh2_Keypad"));
	Expect(TEXT("Open House: Kenji"), AtStep(TEXT("C2_OpenHouse"), 5));
	GoTo(TEXT("Kenji"), AtKenji);
	Talk(TEXT(""));
	Expect(TEXT("Open House done"), Done(TEXT("C2_OpenHouse")));

	// ---- Sentinel: Dominic, the marina, the tail.
	GoTo(TEXT("Dominic"), AtDominic);
	Talk(TEXT("Four o'clock"));
	Expect(TEXT("Sentinel: marina"), AtStep(TEXT("C2_Sentinel"), 1));
	// On the dock, not its edge (a teleport onto the edge can drop Eli into the water, outside the area).
	Seq->Do([Place, City]() { Place(City(-600.0, -76.0, 1.0), 90.f); }).Wait(0.4f).WaitUntil(Streamed, 30.f).Wait(1.5f)
	.Do([Place, City]() { Place(City(-600.0, -76.0, 1.0), 90.f); }).Wait(1.0f);
	Expect(TEXT("Sentinel: tail Harlan"), AtStep(TEXT("C2_Sentinel"), 2));
	// Watch from 24 m: he sets off.
	Seq->Do([Place, FindNpc]() { if (AHeistNPC* H = FindNpc(TEXT("Harlan"))) { Place(H->GetActorLocation() + FVector(0.f, 2400.f, 0.f), 90.f); } }).Wait(2.5f)
	.Do([FindNpc, Story]()
	{
		const AHeistNPC* H = FindNpc(TEXT("Harlan"));
		UE_LOG(LogTemp, Display, TEXT("HeistShots: tail started: walking=%d distance %.1f m"), H && H->IsWalking(), Story()->GetTailDistance());
	})
	.Shot(TEXT("HeistCh2_TailStart"))
	// Walk right up to him: he sees you, the tail resets.
	.Repeat(2.5f, [Place, FindNpc]() { if (AHeistNPC* H = FindNpc(TEXT("Harlan"))) { if (H->IsWalking()) { Place(H->GetActorLocation() + FVector(150.f, 150.f, 0.f), -90.f); } } })
	.Wait(0.5f)
	.Do([FindNpc, Story]()
	{
		const AHeistNPC* H = FindNpc(TEXT("Harlan"));
		UE_LOG(LogTemp, Display, TEXT("HeistShots: check too close blows the tail: %s (walking=%d, step %d)"),
			H && !H->IsWalking() && Story()->GetState().MissionStep == 2 ? TEXT("ok") : TEXT("FAILED"), H && H->IsWalking(), Story()->GetState().MissionStep);
	});
	// Again, properly: keep 24 m behind him (south of him on the promenade) until he's through the gate.
	Seq->Do([Place, FindNpc]() { if (AHeistNPC* H = FindNpc(TEXT("Harlan"))) { Place(H->GetActorLocation() + FVector(0.f, 2400.f, 0.f), 90.f); } }).Wait(1.0f)
	.Do([this]() { UGameplayStatics::SetGlobalTimeDilation(this, 3.f); });
	TSharedRef<int32> Frames = MakeShared<int32>(0);
	Seq->Repeat(110.f, [Place, FindNpc, Story, Frames, City, this]()
	{
		AHeistNPC* H = FindNpc(TEXT("Harlan"));
		if (!H || H->IsHidden() || !Story()->GetActiveStep() || Story()->GetActiveStep()->Type != EHeistObjectiveType::Follow) { UGameplayStatics::SetGlobalTimeDilation(this, 1.f); return; }
		// Behind him along his walk: south of him on the promenade, west of him at the turn, then south again.
		const FVector L = H->GetActorLocation();
		const FVector Behind = (L.X > City(-595.0, 0, 0).X && -L.Y / 100.f < 125.f) ? FVector(-1900.f, 1400.f, 0.f) : FVector(0.f, 2300.f, 0.f);
		Place(L + Behind, 90.f);
		if (++*Frames % 120 == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("HeistShots:   tailing: Harlan at (%.0f, %.0f) m, distance %.1f m, looking back=%d"), L.X / 100.f, -L.Y / 100.f,
				Story()->GetTailDistance(), Story()->IsTailTargetLookingBack());
		}
		if (*Frames == 400) { HeistDevShots::Shot(TEXT("HeistCh2_Tailing")); }
	})
	.Do([this]() { UGameplayStatics::SetGlobalTimeDilation(this, 1.f); })
	.WaitUntil(Streamed, 20.f);
	Expect(TEXT("Sentinel: Harlan went through the gate"), AtStep(TEXT("C2_Sentinel"), 3));
	GoTo(TEXT("SentinelGuard"), AtGuard);
	Seq->Shot(TEXT("HeistCh2_Guard"));
	Talk(TEXT("Long day"));
	Expect(TEXT("Sentinel: tell June"), AtStep(TEXT("C2_Sentinel"), 4));
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT(""));
	Expect(TEXT("chapter 2 complete, chapter 3 opens with Alex"), [](const UHeistStorySubsystem* S)
	{
		return S->GetState().CompletedChapters.Contains(2) && S->GetState().Chapter == 3 && S->GetAvailableGiver() == TEXT("Alex");
	});
	Log(TEXT("chapter 2 done"));

	// ---- Saltgrass: a fast car, against the clock.
	GoTo(TEXT("Alex"), AtAlex);
	Seq->Shot(TEXT("HeistCh3_Alex"));
	Talk(TEXT(""));
	Expect(TEXT("Saltgrass: get something fast"), AtStep(TEXT("C3_Saltgrass"), 1));
	GetInCar(TEXT("CorvanDash"), -575.0, -150.0, 90.f);       // a hatchback won't do
	Expect(TEXT("a slow car doesn't count"), AtStep(TEXT("C3_Saltgrass"), 1));
	GetOut();
	GetInCar(TEXT("SorrentoFiamma"), -575.0, -60.0, 90.f);    // parked on Bayshore by the marina: counts as there already
	Seq->Wait(0.5f);
	Expect(TEXT("Saltgrass: fast car, at the marina, clock running"), AtStep(TEXT("C3_Saltgrass"), 3));
	Seq->Wait(2.0f).Do([Story]() { UE_LOG(LogTemp, Display, TEXT("HeistShots:   clock %.1f s left"), Story()->GetStepTimeLeft()); })
	.Shot(TEXT("HeistCh3_Timer"));
	// Too slow: let the clock run out (time sped up) and go back to the marina.
	Seq->Do([this]() { UGameplayStatics::SetGlobalTimeDilation(this, 8.f); })
	.WaitUntil([Story]() { return Story()->GetState().MissionStep != 3; }, 30.f)
	.Do([this]() { UGameplayStatics::SetGlobalTimeDilation(this, 1.f); });
	Expect(TEXT("out of time sends you back to the marina"), AtStep(TEXT("C3_Saltgrass"), 2));
	Drive(-576.0, -100.0, 0.0, 90.f);
	Drive(-576.0, -60.0, 0.0, 90.f);
	Expect(TEXT("Saltgrass: run again"), AtStep(TEXT("C3_Saltgrass"), 3));
	Drive(-243.0, -276.0, 9.0, 0.f);        // on the deck
	Drive(437.0, -290.0, 0.0, 0.f);         // off at Exit 2
	Expect(TEXT("Saltgrass: back to the marina"), AtStep(TEXT("C3_Saltgrass"), 4));
	Drive(-576.0, -62.0, 0.0, 90.f);
	Expect(TEXT("Saltgrass: talk to Alex"), AtStep(TEXT("C3_Saltgrass"), 5));
	GetOut();
	GoTo(TEXT("Alex"), AtAlex);
	Talk(TEXT("full share"));
	Expect(TEXT("Saltgrass done, Alex in"), [](const UHeistStorySubsystem* S) { return S->GetState().CompletedMissions.Contains(TEXT("C3_Saltgrass")) && S->GetCrewStatus(TEXT("Alex")) == EHeistCrewStatus::Recruited; });

	// ---- Fault Lines: the split, the ledger, the buyer, the door.
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT("Even split"));
	Expect(TEXT("Fault Lines: Kenji"), AtStep(TEXT("C3_FaultLines"), 1));
	GoTo(TEXT("Kenji"), AtKenji);
	Talk(TEXT("Copy it"));
	GoTo(TEXT("Benny"), AtBenny);
	Talk(TEXT("our own buyer"));
	Expect(TEXT("Fault Lines: Dominic"), AtStep(TEXT("C3_FaultLines"), 3));
	GoTo(TEXT("Dominic"), AtDominic);
	Talk(TEXT(""));
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT(""));
	Expect(TEXT("Fault Lines done, decisions kept"), [](const UHeistStorySubsystem* S)
	{
		return S->GetState().CompletedMissions.Contains(TEXT("C3_FaultLines")) && S->GetDecision(TEXT("Split")) == TEXT("Even")
			&& S->GetDecision(TEXT("Kenji_Ledger")) == TEXT("Copy") && S->GetDecision(TEXT("Buyer")) == TEXT("Self") && S->HasFlag(TEXT("Know_VaultReboot"));
	});

	// ---- Dry Run: gate, I-9, Exit 2, marina, against the clock.
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT(""));
	Expect(TEXT("Dry Run: get a car"), AtStep(TEXT("C3_DryRun"), 1));
	GetInCar(TEXT("CorvanAvera"), 135.0, -3.0, 0.f);
	Expect(TEXT("Dry Run: any car will do"), AtStep(TEXT("C3_DryRun"), 2));
	Drive(-576.0, 228.0, 0.0, -90.f);
	Expect(TEXT("Dry Run: on the clock to the I-9"), AtStep(TEXT("C3_DryRun"), 3));
	Drive(-228.0, -276.0, 9.0, 0.f);
	Expect(TEXT("Dry Run: Exit 2"), AtStep(TEXT("C3_DryRun"), 4));
	Drive(437.0, -290.0, 0.0, 0.f);
	Expect(TEXT("Dry Run: the marina"), AtStep(TEXT("C3_DryRun"), 5));
	Drive(-576.0, -62.0, 0.0, 90.f);
	Expect(TEXT("Dry Run: Alex"), AtStep(TEXT("C3_DryRun"), 6));
	GetOut();
	GoTo(TEXT("Alex"), AtAlex);
	Talk(TEXT(""));
	Expect(TEXT("chapter 3 complete, chapter 4 opens with June"), [](const UHeistStorySubsystem* S)
	{
		return S->GetState().CompletedChapters.Contains(3) && S->GetState().Chapter == 4 && S->GetAvailableGiver() == TEXT("June");
	});
	Log(TEXT("chapter 3 done"));

	// ---- The other road: threaten Mara (she walks), June stands in for her; Kenji gone, his step drops out.
	Seq->Do([Story, Campaign]()
	{
		Story()->ResetForNewGame();
		Story()->SetPlayMode(EHeistPlayMode::Storyline);
		Story()->DevJumpToChapter(2);
		Story()->DevSetCrew(TEXT("Kenji"), EHeistCrewStatus::Lost);
		if (Campaign()) { Campaign()->Money = 0; }
	});
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT("I'll go talk"));
	GoTo(TEXT("Mara"), AtMara);
	Talk(TEXT("get the binder"));
	Use(TEXT("GalaBinder"), City(-600.0, 109.0, 1.0), TEXT("HeistCh2_Binder2"));
	GoTo(TEXT("Mara"), AtMara);
	Seq->Do([PC]()
	{
		// With no money, the $250 offer isn't there.
		if (!PC()) { return; }
		PC()->DevInteract();
		for (int32 i = 0; i < 12 && PC()->DevIsDialogueActive() && PC()->GetDialogueView().Choices.Num() == 0; ++i) { PC()->DevInteract(); }
		bool bPaid = false;
		for (const FText& T : PC()->GetDialogueView().Choices) { bPaid |= T.ToString().Contains(TEXT("$250")); }
		UE_LOG(LogTemp, Display, TEXT("HeistShots: check can't offer money you don't have: %s (%d choices)"), bPaid ? TEXT("FAILED") : TEXT("ok"), PC()->GetDialogueView().Choices.Num());
		for (int32 k = 0; k < PC()->GetDialogueView().Choices.Num(); ++k) { if (PC()->GetDialogueView().Choices[k].ToString().Contains(TEXT("Varga never hears"))) { PC()->PickDialogueChoice(k); break; } }
		for (int32 i = 0; i < 12 && PC()->DevIsDialogueActive(); ++i) { PC()->DevInteract(); }
	}).Wait(0.6f);
	Expect(TEXT("threatened, Mara walks; June stands in"), [](const UHeistStorySubsystem* S)
	{
		return S->GetCrewStatus(TEXT("Mara")) == EHeistCrewStatus::Lost && S->GetAvailableGiver() == TEXT("June") && S->GetNextStepText().ToString().Contains(TEXT("June"));
	});
	GoTo(TEXT("Mara"), AtMara);
	Talk(TEXT(""));
	Expect(TEXT("Mara won't start Open House now"), [](const UHeistStorySubsystem* S) { return !S->GetState().bMissionActive; });
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT(""));
	Expect(TEXT("June starts Open House"), AtStep(TEXT("C2_OpenHouse"), 1));
	Seq->Do([Story]()
	{
		// Through to the keypad (the steps themselves were checked above).
		UHeistStorySubsystem* S = Story();
		S->NotifyReachedArea(TEXT("PavilionForecourt"));
		S->NotifyInteracted(TEXT("PavilionPlan"));
		S->NotifyInteracted(TEXT("CameraBox"));
		S->NotifyInteracted(TEXT("ServiceKeypad"));
	});
	Expect(TEXT("Kenji gone: Open House ends at the keypad"), Done(TEXT("C2_OpenHouse")));
	Log(TEXT("other road"));
	Seq->Do([Story, Campaign, Before, CashBefore]()
	{
		Story()->SetState(*Before);
		if (Campaign()) { Campaign()->Money = *CashBefore; }
	});
}

#endif
