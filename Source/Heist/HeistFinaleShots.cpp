// Automated playthrough of Chapters 4 and 5 (-HeistOnly=finale), both roads to both endings:
//  A: in through the gala with Mara, take the crown, forgive Rosa, sell to your own buyer, leave by boat.
//  B: in through the caterers' gate, take the ledger, cut Rosa off, watch Varga arrested at her tower.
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
#include "HeistStoryStage.h"
#include "HeistStorySubsystem.h"
#include "HeistVehicles.h"
#include "HeistWorldActors.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

void AHeistWorldGameMode::AddFinaleShots(TSharedRef<HeistDevShots::FSequence> Seq)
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
	auto GoTo = [Seq, Place, Streamed, FindActor](FName Id, const FVector& Near)
	{
		Seq->Do([Place, Near]() { Place(Near, 0.f); })
		.Wait(0.3f).WaitUntil(Streamed, 30.f).Wait(0.8f)     // the stage places late-story people twice a second
		.Do([Place, FindActor, Id]()
		{
			AActor* A = FindActor(Id);
			if (!A) { UE_LOG(LogTemp, Warning, TEXT("HeistShots: %s not found"), *Id.ToString()); return; }
			const FVector Front = A->GetActorLocation() + A->GetActorForwardVector() * 150.f;
			Place(FVector(Front.X, Front.Y, A->GetActorLocation().Z + 5.f), (A->GetActorLocation() - Front).Rotation().Yaw);
		})
		.Wait(0.8f);
	};
	// Talk, clicking through; pick the reply containing PickText (else the last one).
	auto Talk = [Seq, PC](const FString& PickText)
	{
		Seq->Do([PC, PickText]()
		{
			if (!PC()) { return; }
			const IHeistInteractable* F = PC()->GetFocusedInteractable();
			UE_LOG(LogTemp, Display, TEXT("HeistShots:   talking to %s"), F ? *F->GetInteractId().ToString() : TEXT("(nothing in focus)"));
			PC()->DevInteract();
			for (int32 i = 0; i < 30 && PC()->DevIsDialogueActive(); ++i)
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
	auto Use = [Seq, PC, Place, Streamed, FindActor](FName Id, const FVector& Near, const TCHAR* ShotName)
	{
		const FString Shot(ShotName);
		Seq->Do([Place, Near]() { Place(Near, 0.f); })
		.Wait(0.3f).WaitUntil(Streamed, 30.f).Wait(0.8f);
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
			if (Car->IsValid()) { Car->Get()->Destroy(); }
			const FHeistVehicleSpec* Sp = HeistVehicles::Find(M);
			const float Lift = Sp ? Sp->Ride + 4.f + (Sp->Height - Sp->Ride - 4.f) * 0.5f + 5.f : 80.f;
			const FTransform Xf(FRotator(0.f, -Yaw, 0.f), City(X, Y, 0.0) + FVector(0, 0, Lift));
			AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!V) { return; }
			V->ModelId = M;
			V->PaintIndex = 2;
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
	auto Drive = [Seq, Place, Streamed, City, Pawn, Story](double X, double Y, double Z, float Yaw)
	{
		Seq->Do([Place, City, X, Y, Z, Yaw]() { Place(City(X, Y, Z) + FVector(0, 0, 90.f), -Yaw); })
		.Wait(0.3f).WaitUntil(Streamed, 30.f)
		.Do([Place, City, X, Y, Z, Yaw]() { Place(City(X, Y, Z) + FVector(0, 0, 90.f), -Yaw); })
		.Wait(0.8f)
		.Do([Pawn, Story]()
		{
			const APawn* P = Pawn();
			const FVector L = P ? P->GetActorLocation() : FVector::ZeroVector;
			UE_LOG(LogTemp, Display, TEXT("HeistShots:   drove to (%.1f, %.1f, %.1f) m; step %d, %.0f s left"), L.X / 100.f, -L.Y / 100.f, L.Z / 100.f,
				Story()->GetState().MissionStep, Story()->GetStepTimeLeft());
		});
	};
	// Brake, get out; if the door is blocked (a wall, a parked car), roll a few metres on and try again.
	auto GetOut = [Seq, PC, Place, Pawn]()
	{
		for (int32 Try = 0; Try < 3; ++Try)
		{
			Seq->Do([PC]() { if (PC() && PC()->GetDrivenVehicle()) { PC()->DevSetDriveInput(0.f, 0.f, true); } })
			.WaitUntil([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; return !V || V->GetSpeedKmh() < 1.f; }, 6.f)
			.Do([PC, Place, Pawn, Try]()
			{
				if (!PC() || !PC()->GetDrivenVehicle()) { return; }
				PC()->DevClearDriveInput();
				const bool bOut = PC()->ExitVehicle();
				UE_LOG(LogTemp, Display, TEXT("HeistShots:   out of the car=%d (try %d)"), bOut, Try + 1);
				if (!bOut && Pawn())
				{
					const APawn* P = Pawn();
					Place(P->GetActorLocation() + P->GetActorForwardVector() * 600.f + FVector(0, 0, 40.f), P->GetActorRotation().Yaw);
				}
			})
			.Wait(1.2f);
		}
		Seq->WaitUntil([PC]() { const AHeistPlayerCharacter* C = PC() ? Cast<AHeistPlayerCharacter>(PC()->GetPawn()) : nullptr; return C && !C->IsInVehicle(); }, 6.f)
		.Wait(0.5f);
	};
	// The vault level (40 m down, Tools/City/vault_kit.py): stand on a spot (local metres), face south, use what's in focus.
	auto VL = [City](double X, double Y, double Z) { return City(-592.0 + X, 180.0 + Y, -40.0 + Z); };
	auto StandUse = [Seq, PC, Place, VL](FName Id, double X, double Y, double Z, const TCHAR* ShotName)
	{
		const FString Shot(ShotName);
		Seq->Do([Place, VL, X, Y, Z, PC]() { Place(VL(X, Y, Z + 1.0), 90.f); if (PC()) { PC()->SetControlRotation(FRotator(-12.f, 90.f, 0.f)); } })
		.Wait(1.0f)
		.Do([PC, Id]()
		{
			const IHeistInteractable* F = PC() ? PC()->GetFocusedInteractable() : nullptr;
			UE_LOG(LogTemp, Display, TEXT("HeistShots:   %s in focus=%d prompt '%s'"), *Id.ToString(), F && F->GetInteractId() == Id, F ? *F->GetInteractPrompt(PC()).ToString() : TEXT(""));
		})
		.Shot(*Shot)
		.Do([PC, Id]() { const IHeistInteractable* F = PC() ? PC()->GetFocusedInteractable() : nullptr; if (F && F->GetInteractId() == Id) { PC()->DevInteract(); } })
		.Wait(0.6f);
	};
	auto Where = [Seq, Pawn](const TCHAR* What)
	{
		const FString W(What);
		Seq->Do([Pawn, W]()
		{
			const APawn* P = Pawn();
			const FVector L = P ? P->GetActorLocation() : FVector::ZeroVector;
			UE_LOG(LogTemp, Display, TEXT("HeistShots:   %s: at (%.1f, %.1f, %.1f) m"), *W, L.X / 100.f, -L.Y / 100.f, L.Z / 100.f);
		});
	};
	auto Ending = [Seq, PC, Story](const TCHAR* Expected, const TCHAR* ShotName)
	{
		const FString Want(Expected), Shot(ShotName);
		Seq->Wait(0.5f)
		.Do([PC, Story, Want]()
		{
			UE_LOG(LogTemp, Display, TEXT("HeistShots: check story ended with %s: %s (finished=%d, ending %s, card=%d)"), *Want,
				Story()->IsStoryFinished() && Story()->GetDecision(TEXT("Ending")) == FName(*Want) && PC() && PC()->DevIsEndingShowing() ? TEXT("ok") : TEXT("FAILED"),
				Story()->IsStoryFinished(), *Story()->GetDecision(TEXT("Ending")).ToString(), PC() && PC()->DevIsEndingShowing());
		})
		.Wait(7.5f).Shot(*Shot)
		.Do([PC]() { if (PC()) { PC()->DevInteract(); } })
		.Wait(0.5f)
		.Do([PC]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: check ending card closes: %s"), PC() && !PC()->DevIsEndingShowing() ? TEXT("ok") : TEXT("FAILED")); });
	};
	auto SetUp = [Seq, Story, Campaign](bool bGala)
	{
		Seq->Do([Story, Campaign, bGala]()
		{
			UHeistStorySubsystem* S = Story();
			S->ResetForNewGame();
			S->SetPlayMode(EHeistPlayMode::Storyline);
			S->DevJumpToChapter(4);
			S->DevSetCrew(TEXT("Mara"), bGala ? EHeistCrewStatus::Recruited : EHeistCrewStatus::Lost);
			S->DevSetCrew(TEXT("Alex"), EHeistCrewStatus::Recruited);
			S->DevSetDecision(TEXT("Kenji_Ledger"), TEXT("Copy"));
			S->DevSetDecision(TEXT("Buyer"), bGala ? TEXT("Self") : TEXT("Benny"));
			S->DevSetDecision(TEXT("Alex_Harlan"), TEXT("Revenge"));
			if (Campaign()) { Campaign()->Money = 800; }
		});
	};

	const FVector AtJune = City(126.0, -5.0, 1.0), AtKenji = City(271.0, 7.0, 1.0), AtDominic = City(57.0, -5.0, 1.0);
	const FVector AtAlex = City(-603.0, -70.0, 1.0), AtRosa = City(188.0, 16.0, 1.0), AtBellPark = City(281.5, 161.0, 1.0);

	// On foot first.
	Seq->Do([PC]() { if (PC() && PC()->GetDrivenVehicle()) { PC()->ExitVehicle(); } if (PC()) { PC()->SetAdminMode(false); } }).Wait(1.5f);
	TSharedRef<FHeistWorldState> Before = MakeShared<FHeistWorldState>();
	TSharedRef<int32> CashBefore = MakeShared<int32>(0);
	Seq->Do([Story, Campaign, Before, CashBefore]() { *Before = Story()->GetState(); *CashBefore = Campaign() ? Campaign()->Money : 0; });

	// =============================================================== Road A: the gala, the crown
	SetUp(true);
	Log(TEXT("finale A: chapter 4"));
	Expect(TEXT("chapter 4 starts with June"), [](const UHeistStorySubsystem* S) { return S->GetState().Chapter == 4 && S->GetAvailableGiver() == TEXT("June"); });
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT("Through the front"));
	Expect(TEXT("Landfall: Kenji, gala approach"), [](const UHeistStorySubsystem* S) { const FHeistMissionDef* M = S->GetActiveMission(); return M && M->Id == TEXT("C4_Landfall") && S->GetState().MissionStep == 1 && S->GetDecision(TEXT("Approach")) == TEXT("Gala"); });
	GoTo(TEXT("Kenji"), AtKenji);
	Talk(TEXT(""));
	GoTo(TEXT("Dominic"), AtDominic);
	Talk(TEXT(""));
	Expect(TEXT("Landfall: the marina"), AtStep(TEXT("C4_Landfall"), 3));
	Seq->Do([Place, City]() { Place(City(-600.0, -76.0, 1.0), 90.f); }).Wait(0.4f).WaitUntil(Streamed, 30.f).Wait(1.5f)
	.Do([Place, City]() { Place(City(-600.0, -76.0, 1.0), 90.f); }).Wait(1.0f);
	Expect(TEXT("Landfall: Alex"), AtStep(TEXT("C4_Landfall"), 4));
	GoTo(TEXT("Alex"), AtAlex);
	Talk(TEXT(""));
	Expect(TEXT("Landfall done; June has the job"), [](const UHeistStorySubsystem* S) { return S->GetState().CompletedMissions.Contains(TEXT("C4_Landfall")) && S->GetAvailableGiver() == TEXT("June"); });

	GoTo(TEXT("June"), AtJune);
	Seq->Shot(TEXT("HeistCh4_June"));
	Talk(TEXT("Let's go"));
	Expect(TEXT("Job: get a car"), AtStep(TEXT("C4_MeridianJob"), 1));
	GetInCar(TEXT("CorvanAvera"), -575.0, 160.0, -90.f);
	Expect(TEXT("Job: gala road skips the gate"), AtStep(TEXT("C4_MeridianJob"), 3));
	GetOut();
	Seq->Do([Place, City]() { Place(City(-591.0, 165.0, 1.0), 90.f); }).Wait(0.4f).WaitUntil(Streamed, 30.f).Wait(1.0f);
	Expect(TEXT("Job: find Mara at the gala"), AtStep(TEXT("C4_MeridianJob"), 5));
	GoTo(TEXT("Mara"), City(-591.0, 172.0, 1.0));
	Seq->Do([FindActor]()
	{
		const AActor* M = FindActor(TEXT("Mara"));
		UE_LOG(LogTemp, Display, TEXT("HeistShots: check Mara is at the gala: %s (%.1f, %.1f)"), M && FMath::Abs(M->GetActorLocation().X / 100.f + 591.f) < 3.f ? TEXT("ok") : TEXT("FAILED"),
			M ? M->GetActorLocation().X / 100.f : 0.f, M ? -M->GetActorLocation().Y / 100.f : 0.f);
	})
	.Shot(TEXT("HeistCh4_MaraGala"));
	Talk(TEXT(""));
	Expect(TEXT("Job: cameras"), AtStep(TEXT("C4_MeridianJob"), 6));
	Use(TEXT("CameraBox"), City(-605.0, 210.0, 1.0), TEXT("HeistCh4_Cameras"));
	Expect(TEXT("Job: breaker"), AtStep(TEXT("C4_MeridianJob"), 7));
	Use(TEXT("Breaker"), City(-605.0, 205.0, 1.0), TEXT("HeistCh4_Breaker"));
	Expect(TEXT("Job: ninety seconds to the stairs"), AtStep(TEXT("C4_MeridianJob"), 8));
	Seq->Wait(2.0f).Shot(TEXT("HeistCh4_StormNight"));
	// Down the service stairs (the head-house door on the forecourt), walking the steps for real.
	Use(TEXT("VaultHatch"), City(-595.0, 195.5, 1.0), TEXT("HeistCh4_Kiosk"));
	Seq->Wait(1.0f).WaitUntil(Streamed, 30.f).Wait(1.0f);
	Where(TEXT("after the head-house door"));
	Seq->Shot(TEXT("HeistCh4_StairsTop"))
	.Do([Pawn]() { if (AHeistPlayerCharacter* C = Cast<AHeistPlayerCharacter>(Pawn())) { C->SetDevMoveInput(FVector(0.f, 1.f, 0.f)); } })
	.Wait(2.2f).Shot(TEXT("HeistCh4_StairsDown"))
	.Wait(1.6f)
	.Do([Pawn]() { if (AHeistPlayerCharacter* C = Cast<AHeistPlayerCharacter>(Pawn())) { C->SetDevMoveInput(FVector::ZeroVector); } });
	Where(TEXT("walked down the stairs"));
	Seq->Do([Pawn]()
	{
		const APawn* P = Pawn();
		UE_LOG(LogTemp, Display, TEXT("HeistShots: check walked down to the vault level: %s"), P && P->GetActorLocation().Z < -3900.f && P->GetActorLocation().Z > -3950.f + -100.f ? TEXT("ok") : TEXT("FAILED"));
	});
	Seq->Do([Place, VL]() { Place(VL(0.0, -6.0, 1.0), 90.f); }).Wait(0.8f).Shot(TEXT("HeistCh4_Antechamber"));
	// The dial.
	StandUse(TEXT("VaultDoor"), 0.0, -12.3, 0.0, TEXT("HeistCh4_VaultDoor"));
	Seq->Do([PC]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: check the dial is up: %s"), PC() && PC()->IsCracking() ? TEXT("ok") : TEXT("FAILED")); })
	.Wait(0.5f).Shot(TEXT("HeistCh4_Dial"))
	.Do([PC]() { if (PC()) { PC()->DevCrackAll(); } })
	.Wait(0.5f);
	Expect(TEXT("Job: cracked, take the loot"), AtStep(TEXT("C4_MeridianJob"), 9));
	Seq->Wait(3.5f).Do([Place, VL]() { Place(VL(0.0, -8.5, 1.0), 90.f); }).Wait(0.6f).Shot(TEXT("HeistCh4_VaultOpen"))
	.Do([Place, VL]() { Place(VL(0.0, -15.6, 1.0), 90.f); }).Wait(0.8f).Shot(TEXT("HeistCh4_VaultRoom"));
	StandUse(TEXT("Loot"), 0.0, -17.3, 0.0, TEXT("HeistCh4_Crown"));
	Expect(TEXT("Job: took the crown, out through the tunnel"), [](const UHeistStorySubsystem* S)
	{
		const FHeistMissionDef* M = S->GetActiveMission();
		return M && M->Id == TEXT("C4_MeridianJob") && S->GetState().MissionStep == 10 && S->GetDecision(TEXT("Vault_Take")) == TEXT("Crown") && S->GetDecision(TEXT("Sale")) == TEXT("Self");
	});
	Seq->Wait(1.0f)
	.Do([Place, VL]() { Place(VL(2.6, -18.5, 1.0), 0.f); }).Wait(0.8f).Shot(TEXT("HeistCh4_TunnelDoor"))
	.Do([Place, VL]() { Place(VL(7.0, -30.0, 1.0), 90.f); }).Wait(0.8f).Shot(TEXT("HeistCh4_Tunnel"));
	StandUse(TEXT("TunnelExit"), 7.0, -82.4, 4.5, TEXT("HeistCh4_DrainStairs"));
	Seq->Wait(1.2f).WaitUntil(Streamed, 30.f).Wait(0.8f);
	Where(TEXT("out of the storm drain"));
	Seq->Shot(TEXT("HeistCh4_DrainExit"));
	Expect(TEXT("Job: out, get a car"), AtStep(TEXT("C4_MeridianJob"), 11));
	GetInCar(TEXT("SorrentoFiamma"), -575.0, 228.0, -90.f);
	Expect(TEXT("Job: on the clock to the I-9"), AtStep(TEXT("C4_MeridianJob"), 12));
	Drive(-228.0, -276.0, 9.0, 0.f);
	Drive(437.0, -290.0, 0.0, 0.f);
	Expect(TEXT("Job: the marina"), AtStep(TEXT("C4_MeridianJob"), 14));
	Drive(-576.0, -62.0, 0.0, 90.f);
	Expect(TEXT("Job: Alex's boat"), AtStep(TEXT("C4_MeridianJob"), 15));
	GetOut();
	GoTo(TEXT("Alex"), AtAlex);
	Talk(TEXT(""));
	Expect(TEXT("chapter 4 complete, Rosa waiting"), [](const UHeistStorySubsystem* S)
	{
		return S->GetState().CompletedChapters.Contains(4) && S->GetState().Chapter == 5 && S->GetAvailableGiver() == TEXT("Rosa");
	});
	Log(TEXT("finale A: chapter 4 done"));

	// ---- Chapter 5: Rosa's confession, Bell, June; then the buyer and the boat.
	GoTo(TEXT("Rosa"), AtRosa);
	Seq->Shot(TEXT("HeistCh5_Rosa"));
	Talk(TEXT("kept the lights on"));
	Expect(TEXT("Undertow: forgave Rosa, Bell next"), [](const UHeistStorySubsystem* S) { return S->GetDecision(TEXT("Rosa_Truth")) == TEXT("Forgive") && S->GetActiveStep() && S->GetActiveStep()->TargetId == TEXT("Bell"); });
	GoTo(TEXT("Bell"), AtBellPark);
	Seq->Shot(TEXT("HeistCh5_BellPark"));
	Talk(TEXT(""));
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT(""));
	Expect(TEXT("Undertow done; June has the last job"), [](const UHeistStorySubsystem* S) { return S->GetState().CompletedMissions.Contains(TEXT("C5_Undertow")) && S->GetAvailableGiver() == TEXT("June"); });
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT(""));
	Expect(TEXT("Open Water: your own buyer"), AtStep(TEXT("C5_OpenWater"), 2));
	GoTo(TEXT("Buyer"), City(-557.0, 262.0, 1.0));
	Seq->Shot(TEXT("HeistCh5_Buyer"));
	Talk(TEXT(""));
	Expect(TEXT("Open Water: a car"), AtStep(TEXT("C5_OpenWater"), 3));
	GetInCar(TEXT("ArdentMirage"), -575.0, 120.0, 90.f);
	Drive(-576.0, -62.0, 0.0, 90.f);
	Expect(TEXT("Open Water: the boat"), AtStep(TEXT("C5_OpenWater"), 5));
	GetOut();
	GoTo(TEXT("Alex"), AtAlex);
	Talk(TEXT(""));
	Ending(TEXT("OpenWater"), TEXT("HeistCh5_EndingOpenWater"));
	Log(TEXT("finale A: the end"));

	// =============================================================== Road B: the gate, the ledger
	SetUp(false);
	GoTo(TEXT("June"), AtJune);
	Seq->Do([PC]()
	{
		// Mara walked away in Chapter 2: the gala isn't on offer.
		if (!PC()) { return; }
		PC()->DevInteract();
		for (int32 i = 0; i < 12 && PC()->DevIsDialogueActive() && PC()->GetDialogueView().Choices.Num() == 0; ++i) { PC()->DevInteract(); }
		bool bGala = false;
		for (const FText& T : PC()->GetDialogueView().Choices) { bGala |= T.ToString().Contains(TEXT("front")); }
		UE_LOG(LogTemp, Display, TEXT("HeistShots: check no gala without Mara: %s (%d choices)"), bGala ? TEXT("FAILED") : TEXT("ok"), PC()->GetDialogueView().Choices.Num());
		if (PC()->GetDialogueView().Choices.Num() > 0) { PC()->PickDialogueChoice(PC()->GetDialogueView().Choices.Num() - 1); }
		for (int32 i = 0; i < 12 && PC()->DevIsDialogueActive(); ++i) { PC()->DevInteract(); }
	}).Wait(0.6f);
	Seq->Do([Story]()
	{
		// Landfall was checked on road A.
		UHeistStorySubsystem* S = Story();
		S->NotifyConversationFinished(TEXT("Kenji"));
		S->NotifyConversationFinished(TEXT("Dominic"));
		S->NotifyReachedArea(TEXT("Marina"));
		S->NotifyConversationFinished(TEXT("Alex"));
	});
	Expect(TEXT("B: Landfall done, gate approach"), [](const UHeistStorySubsystem* S) { return S->GetState().CompletedMissions.Contains(TEXT("C4_Landfall")) && S->GetDecision(TEXT("Approach")) == TEXT("Gate"); });
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT("Let's go"));
	GetInCar(TEXT("CorvanAvera"), 135.0, -3.0, 0.f);
	Drive(-576.0, 228.0, 0.0, -90.f);
	Expect(TEXT("B: at the gate, the keypad"), AtStep(TEXT("C4_MeridianJob"), 4));
	GetOut();
	Use(TEXT("ServiceKeypad"), City(-601.5, 219.0, 1.0), TEXT("HeistCh4_Keypad"));
	Expect(TEXT("B: gate road skips Mara"), AtStep(TEXT("C4_MeridianJob"), 6));
	Seq->Do([Story]() { Story()->NotifyInteracted(TEXT("CameraBox")); Story()->NotifyInteracted(TEXT("Breaker")); });
	// Too slow on the stairs: the door locks again and it's back to the breaker.
	Seq->Do([this]() { UGameplayStatics::SetGlobalTimeDilation(this, 10.f); })
	.WaitUntil([Story]() { return Story()->GetState().MissionStep != 8; }, 30.f)
	.Do([this]() { UGameplayStatics::SetGlobalTimeDilation(this, 1.f); });
	Expect(TEXT("B: missed the ninety seconds, back to the breaker"), AtStep(TEXT("C4_MeridianJob"), 7));
	Seq->Do([Story]() { Story()->NotifyInteracted(TEXT("Breaker")); Story()->NotifyInteracted(TEXT("VaultDoor")); });
	Seq->Wait(0.6f);
	StandUse(TEXT("Loot"), 2.6, -19.6, 0.0, TEXT("HeistCh4_Ledger"));
	Seq->Do([Story]()
	{
		UHeistStorySubsystem* S = Story();
		S->NotifyInteracted(TEXT("TunnelExit"));
		S->NotifyEnteredVehicle(200.f);
		S->NotifyReachedArea(TEXT("I9Deck"));
		S->NotifyReachedArea(TEXT("Exit2"));
		S->NotifyReachedArea(TEXT("Marina"));
		S->NotifyConversationFinished(TEXT("Alex"));
	});
	Expect(TEXT("B: chapter 4 done with the ledger"), [](const UHeistStorySubsystem* S) { return S->GetState().CompletedChapters.Contains(4) && S->GetDecision(TEXT("Vault_Take")) == TEXT("Ledger") && S->GetDecision(TEXT("Sale")) == TEXT("None"); });
	Seq->Wait(1.0f);
	GoTo(TEXT("Rosa"), AtRosa);
	Talk(TEXT("sold him out"));
	GoTo(TEXT("Bell"), AtBellPark);
	Talk(TEXT(""));
	Seq->Do([Story]() { Story()->NotifyConversationFinished(TEXT("June")); });   // tell June
	Expect(TEXT("B: Undertow done"), Done(TEXT("C5_Undertow")));
	GoTo(TEXT("June"), AtJune);
	Talk(TEXT(""));
	Expect(TEXT("B: Open Water goes to the tower"), AtStep(TEXT("C5_OpenWater"), 6));
	Seq->Do([Place, City]() { Place(City(-449.0, 170.0, 1.0), 0.f); }).Wait(0.4f).WaitUntil(Streamed, 30.f).Wait(1.2f);
	Expect(TEXT("B: Varga"), AtStep(TEXT("C5_OpenWater"), 7));
	GoTo(TEXT("Varga"), City(-449.0, 168.0, 1.0));
	Seq->Shot(TEXT("HeistCh5_Varga"));
	Talk(TEXT(""));
	GoTo(TEXT("Bell"), City(-449.0, 163.0, 1.0));
	Seq->Shot(TEXT("HeistCh5_BellTower"));
	Talk(TEXT(""));
	Ending(TEXT("Daylight"), TEXT("HeistCh5_EndingDaylight"));
	Log(TEXT("finale B: the end"));

	Seq->Do([Story, Campaign, Before, CashBefore]()
	{
		Story()->SetState(*Before);
		if (Campaign()) { Campaign()->Money = *CashBefore; }
	});
}

#endif
