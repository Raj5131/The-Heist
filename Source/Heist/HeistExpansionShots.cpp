// Automated checks for the admin mode, vehicles, driving, interstate, traffic and city features, part of -HeistShots.
#include "HeistWorldGameMode.h"

#if !UE_BUILD_SHIPPING

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeistDevShots.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "HeistVehicles.h"
#include "HeistCivilian.h"
#include "HeistTraffic.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "ShaderCompiler.h"
#include "RenderCore.h"
#include "RHI.h"

void AHeistWorldGameMode::AddExpansionShots(TSharedRef<HeistDevShots::FSequence> Seq, const TArray<FString>& Only)
{
	auto Wants = [&Only](const TCHAR* Section) { return Only.Num() == 0 || Only.Contains(Section); };
	auto PC = [this]() { return Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0)); };
	auto Char = [PC]() { AHeistPlayerController* P = PC(); return P ? Cast<AHeistPlayerCharacter>(P->GetPawn()) : nullptr; };
	auto CityToWorld = [](double X, double Y, double Z) { return FVector(X * 100.0, -Y * 100.0, Z * 100.0); };
	auto Streamed = [this]()
	{
		UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
		// Also wait for shaders: a first-seen material draws as the default grey checker until compiled.
		return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading() && !(GShaderCompilingManager && GShaderCompilingManager->IsCompiling());
	};
	auto Log = [Char](const TCHAR* What)
	{
		const FString W = What;
		return [Char, W]()
		{
			if (const AHeistPlayerCharacter* C = Char())
			{
				UE_LOG(LogTemp, Display, TEXT("HeistShots: admin %s flying=%d collision=%d mode=%d at (%.0f, %.0f, %.0f) m speed %.0f m/s"), *W, C->IsAdminFlying(),
					C->GetActorEnableCollision(), (int32)C->GetCharacterMovement()->MovementMode.GetValue(),
					C->GetActorLocation().X / 100.f, -C->GetActorLocation().Y / 100.f, C->GetActorLocation().Z / 100.f, C->GetVelocity().Size() / 100.f);
			}
		};
	};

	if (Wants(TEXT("admin")))
	{
		// Take off (from wherever the run is: often inside the pawn shop, so the roof must not stop him),
		// climb, speed up, cross the city, land on a street, then land in the bay (he must swim).
		Seq->Do([PC]() { if (PC()) { PC()->SetAdminMode(true); } })
		.Do(Log(TEXT("on")))
		.Repeat(2.5f, [Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetAdminVertical(1.f); } })
		.Do(Log(TEXT("climbed")))
		.Shot(TEXT("HeistAdminClimb"))
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->AdjustAdminSpeed(6.f); } })   // ~95 m/s
		.Do([PC]() { if (PC()) { PC()->SetControlRotation(FRotator(-12.f, 180.f, 0.f)); } })
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector(-1.f, 0.f, 0.f)); } })
		.Wait(3.0f)
		.Do(Log(TEXT("cruising")))
		.Shot(TEXT("HeistAdminCruise"))
		.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector::ZeroVector); C->AdjustAdminSpeed(-6.f); } })
		// Over Avenida Flores, 60 m up: land on the street.
		.Do([Char, CityToWorld]() { if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(CityToWorld(186.0, 4.0, 60.0), FRotator::ZeroRotator); } })
		.Wait(0.5f).WaitUntil(Streamed, 25.f).Wait(1.0f)
		.Do([PC]() { if (PC()) { PC()->SetControlRotation(FRotator(-35.f, 90.f, 0.f)); } })
		.Shot(TEXT("HeistAdminHover"))
		.Do([PC]() { if (PC()) { UE_LOG(LogTemp, Display, TEXT("HeistShots: admin land on street ok=%d"), !PC()->SetAdminMode(false)); } })
		.Wait(1.5f)
		.Do(Log(TEXT("landed")))
		.Do([Char]()
		{
			if (const AHeistPlayerCharacter* C = Char())
			{
				UE_LOG(LogTemp, Display, TEXT("HeistShots: admin after landing walking=%d visible=%d"), C->GetCharacterMovement()->IsMovingOnGround(), C->GetMesh()->IsVisible());
			}
		})
		.Shot(TEXT("HeistAdminLanded"))
		// Over the bay off the promenade: landing puts him in the water, swimming.
		.Do([PC]() { if (PC()) { PC()->SetAdminMode(true); } })
		.Do([Char, CityToWorld]() { if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(CityToWorld(-660.0, 62.0, 40.0), FRotator(0.f, 180.f, 0.f)); } })
		.Wait(0.5f).WaitUntil(Streamed, 25.f).Wait(0.5f)
		.Do([PC]() { if (PC()) { UE_LOG(LogTemp, Display, TEXT("HeistShots: admin land in bay ok=%d"), !PC()->SetAdminMode(false)); } })
		.Wait(2.0f)
		.Do([Char]()
		{
			if (const AHeistPlayerCharacter* C = Char())
			{
				UE_LOG(LogTemp, Display, TEXT("HeistShots: admin bay landing in water=%d swimming=%d z %.1f m"), C->IsInWaterNow(), C->GetCharacterMovement()->IsSwimming(), C->GetActorLocation().Z / 100.f);
			}
		})
		.Shot(TEXT("HeistAdminBay"))
		// Back to the street on foot for whatever runs next.
		.Do([PC]() { if (PC()) { PC()->SetAdminMode(true); } })
		.Do([Char, CityToWorld]() { if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(CityToWorld(186.0, 4.0, 20.0), FRotator::ZeroRotator); } })
		.Wait(0.5f).WaitUntil(Streamed, 25.f)
		.Do([PC]() { if (PC()) { PC()->SetAdminMode(false); } })
		.Wait(1.0f)
		.Do(Log(TEXT("final")));
	}

	if (Wants(TEXT("driving")))
	{
		// Steal a car from its driver, drive it (accelerate, steer, brake, reverse), get out; then a
		// hypercar's 0-100 km/h. Everything is logged so the numbers can be checked, not just looked at.
		TSharedRef<TWeakObjectPtr<AHeistVehicle>> Car = MakeShared<TWeakObjectPtr<AHeistVehicle>>();
		TSharedRef<TArray<float>> Track = MakeShared<TArray<float>>();
		const double LaneX = -564.0, LaneY = -60.0;
		auto SpawnCar = [this, CityToWorld](FName Model, double X, double Y, bool bDriver) -> AHeistVehicle*
		{
			const FVector P = CityToWorld(X, Y, 0.0);
			FHitResult Hit;
			float Z = 0.f;
			if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 3000), P - FVector(0, 0, 3000), ECC_Visibility)) { Z = Hit.ImpactPoint.Z; }
			const FTransform Xf(FRotator(0.f, -90.f, 0.f), FVector(P.X, P.Y, Z + 300.f));
			AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!V) { return nullptr; }
			V->ModelId = Model;
			V->PaintIndex = 1;
			V->FinishSpawning(Xf);
			if (const FHeistVehicleSpec* S = V->GetSpec()) { V->SetActorLocation(FVector(P.X, P.Y, Z + S->Ride + 4.f + (S->Height - S->Ride - 4.f) * 0.5f)); }
			if (bDriver) { V->SetNpcDriver(true, FLinearColor(0.35f, 0.12f, 0.05f)); }
			return V;
		};
		auto StandBy = [PC, Char](AHeistVehicle* V)
		{
			AHeistPlayerCharacter* C = Char();
			if (!V || !C) { return; }
			const FTransform Stand = V->GetDoorStandTransform();
			const FVector Back = V->GetDoorOutward() * 60.f;      // a step further out from the door
			const float Yaw = V->GetDoorOutward().Rotation().Yaw + 180.f;            // facing the car
			C->TeleportTo(Stand.GetLocation() + Back + FVector(0, 0, 95.f), FRotator(0.f, Yaw, 0.f));
			if (PC()) { PC()->SetControlRotation(FRotator(-12.f, Yaw - 35.f, 0.f)); }
		};
		auto Prompt = [PC]()
		{
			AHeistPlayerController* P = PC();
			const IHeistInteractable* I = P ? P->GetFocusedInteractable() : nullptr;
			return I ? I->GetInteractPrompt(P).ToString() : FString(TEXT("(none)"));
		};
		Seq->Do([Char, PC, CityToWorld, LaneX, LaneY]()
		{
			if (PC()) { PC()->SetAdminMode(true); }
			if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(CityToWorld(LaneX + 10.0, LaneY, 20.0), FRotator::ZeroRotator); }
		})
		.Wait(0.5f).WaitUntil(Streamed, 30.f)
		.Do([PC]() { if (PC()) { PC()->SetAdminMode(false); } })
		.Wait(0.8f)
		.Do([Car, SpawnCar, StandBy, LaneX, LaneY]() { *Car = SpawnCar(TEXT("CorvanAvera"), LaneX, LaneY, true); StandBy(Car->Get()); })
		.Wait(0.5f).WaitUntil(Streamed, 60.f).Wait(0.8f)
		.Do([Prompt]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: drive prompt at the closed door: %s"), *Prompt()); })
		.Shot(TEXT("HeistDrive_1_Approach"))
		.Do([PC]() { if (PC()) { PC()->DevInteract(); } })
		.Wait(1.0f)
		.Do([Car, Prompt]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: drive door open=%d prompt now: %s"), Car->IsValid() && Car->Get()->IsDoorOpen(Car->Get()->DriverDoor()), *Prompt()); })
		.Shot(TEXT("HeistDrive_2_DoorOpen"))
		.Do([PC]() { if (PC()) { PC()->DevInteract(); } })
		.Wait(0.7f).Shot(TEXT("HeistDrive_3_DriverOut_a"))
		.Wait(0.6f).Shot(TEXT("HeistDrive_3_DriverOut_b"))
		.Wait(0.7f).Shot(TEXT("HeistDrive_3_DriverOut_c"))
		.Wait(1.6f)
		.Do([this, Car, Prompt]()
		{
			int32 Fleeing = 0;
			for (TActorIterator<AHeistCivilian> It(GetWorld()); It; ++It) { Fleeing += It->IsFleeing() ? 1 : 0; }
			UE_LOG(LogTemp, Display, TEXT("HeistShots: drive seat after pull-out=%d civilians fleeing=%d prompt now: %s"), Car->IsValid() ? (int32)Car->Get()->GetSeat() : -1, Fleeing, *Prompt());
		})
		.Shot(TEXT("HeistDrive_4_Fleeing"))
		.Do([PC]() { if (PC()) { PC()->DevInteract(); } })
		.Wait(0.5f).Shot(TEXT("HeistDrive_5_GetIn_a"))
		.Wait(0.9f).Shot(TEXT("HeistDrive_5_GetIn_b"))
		.WaitUntil([PC]() { return PC() && PC()->GetDrivenVehicle() != nullptr; }, 6.f)
		.Wait(1.2f)
		.Do([PC, Car]()
		{
			const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			UE_LOG(LogTemp, Display, TEXT("HeistShots: drive in the car=%d seat=%d wheels on ground=%d"), V != nullptr, Car->IsValid() ? (int32)Car->Get()->GetSeat() : -1, V ? V->DevWheelsOnGround() : -1);
		})
		.Shot(TEXT("HeistDrive_6_Seated"))
		.Do([PC, Track, Car]() { if (PC()) { PC()->DevSetDriveInput(1.f, 0.f, false); } Track->Reset(); if (Car->IsValid()) { Track->Add(Car->Get()->GetActorLocation().Y); } });
		for (int32 i = 1; i <= 5; ++i)
		{
			Seq->Wait(1.0f).Do([PC, i]() { if (const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr) { UE_LOG(LogTemp, Display, TEXT("HeistShots: drive t=%ds %.0f km/h wheels %d"), i, V->GetSpeedKmh(), V->DevWheelsOnGround()); } });
		}
		Seq->Shot(TEXT("HeistDrive_7_Speed"))
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.0f, -0.35f, false); } })
		.Wait(0.6f)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.0f, 0.35f, false); } })
		.Wait(0.6f).Shot(TEXT("HeistDrive_8_Turn"))
		.Do([PC, Track, Car]()
		{
			if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, false); }
			const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			Track->Reset();
			if (V) { Track->Add(V->GetSpeedKmh()); Track->Add(V->GetActorLocation().X); Track->Add(V->GetActorLocation().Y); }
			UE_LOG(LogTemp, Display, TEXT("HeistShots: drive turning done, braking from %.0f km/h, yaw %.0f"), V ? V->GetSpeedKmh() : -1.f, V ? V->GetActorRotation().Yaw : 0.f);
		})
		.WaitUntil([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; return V && V->GetSpeedKmh() < 1.f; }, 8.f)
		.Do([PC, Track]()
		{
			const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			if (V && Track->Num() == 3)
			{
				const float D = FVector2D::Distance(FVector2D((*Track)[1], (*Track)[2]), FVector2D(V->GetActorLocation())) / 100.f;
				UE_LOG(LogTemp, Display, TEXT("HeistShots: drive stopped from %.0f km/h in %.1f m"), (*Track)[0], D);
			}
		})
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, false); } })
		.Wait(2.0f)
		.Do([PC]() { if (const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr) { UE_LOG(LogTemp, Display, TEXT("HeistShots: drive reversing %.0f cm/s"), V->GetForwardSpeed()); } })
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(1.f, 0.f, false); } })
		.WaitUntil([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; return V && V->GetForwardSpeed() > -20.f; }, 4.f)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.f, 0.f, true); } })
		.WaitUntil([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; return V && V->GetSpeedKmh() < 1.f; }, 6.f)
		.Wait(0.5f)
		.Do([PC, Char]()
		{
			// The S-turn can leave the driver's door against the median (a palm tree): slide clear first.
			AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			if (V && Char() && !Char()->CanExitVehicle())
			{
				V->SetActorLocation(V->GetActorLocation() + V->GetActorRightVector() * 300.f, false, nullptr, ETeleportType::ResetPhysics);
				UE_LOG(LogTemp, Display, TEXT("HeistShots: drive door blocked; moved the car 3 m right"));
			}
		})
		.Wait(0.5f)
		.Do([PC]() { if (PC()) { PC()->DevClearDriveInput(); UE_LOG(LogTemp, Display, TEXT("HeistShots: drive exit started=%d"), PC()->ExitVehicle()); } })
		.Wait(0.6f).Shot(TEXT("HeistDrive_9_Exit_a"))
		.Wait(0.8f).Shot(TEXT("HeistDrive_9_Exit_b"))
		.Wait(1.2f)
		.Do([PC, Char]()
		{
			const AHeistPlayerCharacter* C = Char();
			UE_LOG(LogTemp, Display, TEXT("HeistShots: drive on foot=%d walking=%d collision=%d"), C && !C->IsInVehicle() && PC() && PC()->GetPawn() == C,
				C && C->GetCharacterMovement()->IsMovingOnGround(), C && C->GetActorEnableCollision());
		})
		.Shot(TEXT("HeistDrive_10_OnFoot"))
		// A hypercar from a standstill: 0-100 km/h, then the top end over 8 seconds.
		.Do([Car, SpawnCar, StandBy, LaneX]() { *Car = SpawnCar(TEXT("BugarNoctis"), LaneX, 140.0, false); StandBy(Car->Get()); })
		.Wait(0.5f).WaitUntil(Streamed, 60.f).Wait(0.5f)
		.Do([PC, Car]() { if (PC() && Car->IsValid()) { PC()->BeginEnterVehicle(Car->Get()); } })
		.WaitUntil([PC]() { return PC() && PC()->GetDrivenVehicle() != nullptr; }, 8.f)
		.Wait(1.0f)
		.Do([PC, Track, this]() { if (PC()) { PC()->DevSetDriveInput(1.f, 0.f, false); } Track->Reset(); Track->Add(GetWorld()->GetTimeSeconds()); Track->Add(0.f); })
		.Repeat(5.f, [PC, Track, this]()
		{
			const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			if (V && Track->Num() == 2 && (*Track)[1] == 0.f && V->GetSpeedKmh() >= 100.f)
			{
				(*Track)[1] = 1.f;
				UE_LOG(LogTemp, Display, TEXT("HeistShots: drive hypercar 0-100 km/h in %.1f s"), GetWorld()->GetTimeSeconds() - (*Track)[0]);
			}
		})
		.Do([PC]() { if (const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr) { UE_LOG(LogTemp, Display, TEXT("HeistShots: drive hypercar after 5 s: %.0f km/h"), V->GetSpeedKmh()); } })
		.Shot(TEXT("HeistDrive_11_Hypercar"));
		Seq->Wait(0.f)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, false); } })
		.WaitUntil([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; return V && V->GetSpeedKmh() < 1.f; }, 12.f)
		.Do([PC]() { if (PC()) { PC()->DevClearDriveInput(); PC()->ExitVehicle(); } })
		.Wait(2.5f);
	}

	if (Wants(TEXT("traffic")) || Only.Contains(TEXT("steal")))
	{
		// Traffic around a signalled intersection (Calusa Blvd x Coral Way): cars spawn and follow lanes,
		// stop on red and go on green, keep their distance; then a car is stolen out of traffic and another
		// is bumped. Numbers are logged (red-light runs and overlaps must be zero).
		auto Traffic = [this]() { return UHeistTrafficSubsystem::Get(this); };
		TSharedRef<TWeakObjectPtr<ACameraActor>> Cam = MakeShared<TWeakObjectPtr<ACameraActor>>();
		TSharedRef<TWeakObjectPtr<AHeistVehicle>> Car = MakeShared<TWeakObjectPtr<AHeistVehicle>>();
		const double IX = -462.0, IY = 112.0;
		Seq->Do([PC, Char, CityToWorld, IX, IY]()
		{
			if (PC()) { PC()->SetAdminMode(true); }
			if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(CityToWorld(IX + 16.0, IY + 16.0, 15.0), FRotator::ZeroRotator); }
		})
		.Wait(0.5f).WaitUntil(Streamed, 30.f)
		.Do([PC]() { if (PC()) { PC()->SetAdminMode(false); } })
		.WaitUntil([Traffic]() { return Traffic() && Traffic()->NumCars() >= Traffic()->MaxCars() - 2; }, 40.f)
		.Do([Traffic]()
		{
			UHeistTrafficSubsystem* T = Traffic();
			UE_LOG(LogTemp, Display, TEXT("HeistShots: traffic network %d lanes/paths, %d intersections; cars %d of %d; working set %d models"),
				T ? T->NumLanes() : 0, T ? T->NumNodes() : 0, T ? T->NumCars() : 0, T ? T->MaxCars() : 0, T ? T->GetWorkingSet().Num() : 0);
		})
		.Do([this, Cam, CityToWorld, IX, IY]()
		{
			ACameraActor* C = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (C) { C->GetCameraComponent()->SetFieldOfView(70.f); C->GetCameraComponent()->bConstrainAspectRatio = false; }
			*Cam = C;
			if (C) { const FVector From = CityToWorld(IX + 30.0, IY - 30.0, 22.0); C->SetActorLocationAndRotation(From, (CityToWorld(IX, IY, 0.0) - From).Rotation()); }
			if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(C, 0.f); }
		});
		const int32 Samples = Only.Contains(TEXT("steal")) ? 1 : 6;
		for (int32 k = 0; k < Samples; ++k)
		{
			Seq->Wait(5.f).Do([Traffic, k]()
			{
				UHeistTrafficSubsystem* T = Traffic();
				if (!T) { return; }
				int32 Moving = 0, Stopped = 0;
				for (const FHeistTrafficCar& C : T->GetCars()) { (C.Speed > 50.f ? Moving : Stopped)++; }
				const int32 Node = T->FindNode(FVector(-46200.f, -11200.f, 0.f), 3000.f);
				const TCHAR* Names[] = { TEXT("green"), TEXT("yellow"), TEXT("red"), TEXT("none") };
				UE_LOG(LogTemp, Display, TEXT("HeistShots: traffic t=%ds cars %d (moving %d, stopped %d) Calusa/Coral: along X %s, along Y %s; red runs %d, overlaps %d, stops at red %d; tick %.3f ms"),
					(k + 1) * 5, T->NumCars(), Moving, Stopped, Names[(int32)T->GetSignal(Node, true)], Names[(int32)T->GetSignal(Node, false)],
					T->DevRedRuns, T->DevOverlaps, T->DevStopsAtRed, T->DevTickMsAvg);
			})
			.Shot(*FString::Printf(TEXT("HeistTraffic_%d"), k));
		}
		// Steal a car that is stopped in traffic.
		Seq->Do([this, Cam, Traffic, Car, Char, PC]()
		{
			if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(P->GetPawn(), 0.f); }
			UHeistTrafficSubsystem* T = Traffic();
			AHeistPlayerCharacter* C = Char();
			if (!T || !C) { return; }
			// The nearest stopped traffic car to the player.
			float Best = 1e9f;
			for (const FHeistTrafficCar& TC : T->GetCars())
			{
				AHeistVehicle* V = TC.Actor.Get();
				if (!V || TC.Speed > 20.f) { continue; }
				const float D = FVector::Dist(V->GetActorLocation(), C->GetActorLocation());
				if (D < Best) { Best = D; *Car = V; }
			}
			if (AHeistVehicle* V = Car->Get())
			{
				const FTransform Stand = V->GetDoorStandTransform();
				C->TeleportTo(Stand.GetLocation() + V->GetDoorOutward() * 60.f + FVector(0, 0, 95.f), FRotator(0.f, V->GetDoorOutward().Rotation().Yaw + 180.f, 0.f));
				if (PC()) { PC()->SetControlRotation(FRotator(-12.f, V->GetDoorOutward().Rotation().Yaw + 145.f, 0.f)); }
				UE_LOG(LogTemp, Display, TEXT("HeistShots: traffic stealing a stopped %s %.0f m away"), V->GetSpec() ? *V->GetSpec()->DisplayName() : TEXT("car"), Best / 100.f);
			}
		})
		.Wait(0.6f)
		.Do([PC]() { if (PC()) { PC()->DevInteract(); } })      // open the door: the car is held
		.Wait(1.0f).Shot(TEXT("HeistTraffic_DoorOpen"))
		.Do([PC]() { if (PC()) { PC()->DevInteract(); } })      // pull the driver out: released from traffic
		.Wait(3.2f)
		.Do([Traffic, Car]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: traffic car still in traffic after the pull-out=%d"), Traffic() && Car->IsValid() && Traffic()->IsTrafficCar(Car->Get())); })
		.Do([PC]() { if (PC()) { PC()->DevInteract(); } })      // get in
		.WaitUntil([PC]() { return PC() && PC()->GetDrivenVehicle() != nullptr; }, 8.f)
		.Wait(1.0f).Shot(TEXT("HeistTraffic_Stolen"))
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.7f, 0.f, false); } })
		.Wait(4.0f)
		.Do([PC, Traffic]()
		{
			const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			UE_LOG(LogTemp, Display, TEXT("HeistShots: traffic driving the stolen car at %.0f km/h; traffic cars %d; red runs %d, overlaps %d"), V ? V->GetSpeedKmh() : -1.f,
				Traffic() ? Traffic()->NumCars() : 0, Traffic() ? Traffic()->DevRedRuns : -1, Traffic() ? Traffic()->DevOverlaps : -1);
		})
		.Shot(TEXT("HeistTraffic_Driving"))
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, false); } })
		.Wait(3.0f)
		.Do([PC]() { if (PC()) { PC()->DevClearDriveInput(); PC()->ExitVehicle(); } })
		.Wait(2.5f)
		.Do([Cam]() { if (Cam->IsValid()) { Cam->Get()->Destroy(); } });
	}

	if (Wants(TEXT("interstate")))
	{
		// I-9: traffic on the viaduct and ramps, then a drive along the eastbound deck at speed.
		auto Traffic = [this]() { return UHeistTrafficSubsystem::Get(this); };
		TSharedRef<TWeakObjectPtr<ACameraActor>> Cam = MakeShared<TWeakObjectPtr<ACameraActor>>();
		TSharedRef<TWeakObjectPtr<AHeistVehicle>> Car = MakeShared<TWeakObjectPtr<AHeistVehicle>>();
		auto Look = [Cam](const FVector& From, const FVector& At) { if (ACameraActor* C = Cam->Get()) { C->SetActorLocationAndRotation(From, (At - From).Rotation()); } };
		auto Count = [Traffic]()
		{
			UHeistTrafficSubsystem* T = Traffic();
			int32 OnI9 = 0;
			if (T) { for (const FHeistTrafficCar& C : T->GetCars()) { if (T->GetLanes().IsValidIndex(C.Lane) && T->GetLanes()[C.Lane].Road <= -10) { ++OnI9; } } }
			return OnI9;
		};
		Seq->Do([PC, Char, CityToWorld]()
		{
			if (PC()) { PC()->SetAdminMode(true); }
			if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(CityToWorld(-300.0, -262.0, 25.0), FRotator::ZeroRotator); }
		})
		.Wait(0.5f).WaitUntil(Streamed, 40.f).Wait(20.f)
		.Do([this, Cam, Look, CityToWorld]()
		{
			ACameraActor* C = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (C) { C->GetCameraComponent()->SetFieldOfView(72.f); C->GetCameraComponent()->bConstrainAspectRatio = false; }
			*Cam = C;
			if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(C, 0.f); }
			Look(CityToWorld(-380.0, -225.0, 32.0), CityToWorld(-462.0, -268.0, 0.0));
		})
		.Wait(1.5f).WaitUntil(Streamed, 20.f).Wait(1.0f)
		.Do([Count, Traffic]()
		{
			UHeistTrafficSubsystem* T = Traffic();
			UE_LOG(LogTemp, Display, TEXT("HeistShots: interstate cars on I-9 %d of %d; red runs %d, overlaps %d; tick %.2f ms"), Count(), T ? T->NumCars() : 0,
				T ? T->DevRedRuns : -1, T ? T->DevOverlaps : -1, T ? T->DevTickMsAvg : 0.f);
		})
		.Shot(TEXT("HeistI9_Exit1"))
		.Do([Look, CityToWorld]() { Look(CityToWorld(0.0, -232.0, 6.0), CityToWorld(60.0, -268.0, 9.0)); })
		.Wait(1.0f).WaitUntil(Streamed, 20.f).Wait(1.0f).Shot(TEXT("HeistI9_FromPelican"))
		.Do([Look, CityToWorld]() { Look(CityToWorld(-200.0, -275.0, 12.5), CityToWorld(-120.0, -275.0, 10.0)); })
		.Wait(1.0f).Shot(TEXT("HeistI9_Deck"))
		.Do([Look, CityToWorld]() { Look(CityToWorld(-700.0, -262.0, 13.0), CityToWorld(-735.0, -268.0, 9.5)); })
		.Wait(1.0f).WaitUntil(Streamed, 20.f).Wait(1.0f).Shot(TEXT("HeistI9_ClosedEnd"))
		// Drive the deck eastbound from the open stretch.
		.Do([this, Car, PC, Char, CityToWorld]()
		{
			if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(P->GetPawn(), 0.f); }
			const FVector At = CityToWorld(-200.0, -274.0, 9.0);
			const FHeistVehicleSpec* Sp = HeistVehicles::Find(TEXT("SorrentoFiamma"));
			const float Lift = Sp ? Sp->Ride + 4.f + (Sp->Height - Sp->Ride - 4.f) * 0.5f + 5.f : 80.f;
			const FTransform Xf(FRotator(0.f, 0.f, 0.f), At + FVector(0, 0, Lift));
			AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!V) { return; }
			V->ModelId = TEXT("SorrentoFiamma");
			V->PaintIndex = 0;
			V->FinishSpawning(Xf);
			*Car = V;
			if (AHeistPlayerCharacter* C = Char())
			{
				const FTransform Stand = V->GetDoorStandTransform();
				C->TeleportTo(Stand.GetLocation() + FVector(0, 0, 140.f), FRotator(0.f, V->GetDoorOutward().Rotation().Yaw + 180.f, 0.f));
			}
		})
		.Wait(0.5f).WaitUntil(Streamed, 30.f).Wait(0.5f)
		.Do([this, PC, Char]()
		{
			if (AHeistPlayerCharacter* C = Char())
			{
				FHitResult Hit;
				const FVector L = C->GetActorLocation();
				const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, L, L - FVector(0, 0, 3000), ECC_Visibility, FCollisionQueryParams(TEXT("dbg"), false, C));
				UE_LOG(LogTemp, Display, TEXT("HeistShots: interstate before landing at %s; below: %s at z %.0f"), *L.ToString(), bHit && Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("nothing"), Hit.ImpactPoint.Z);

			}
			if (PC()) { UE_LOG(LogTemp, Display, TEXT("HeistShots: interstate landed on the deck=%d"), !PC()->SetAdminMode(false)); }
		})
		.Wait(1.0f)
		.Do([PC, Car]() { if (PC() && Car->IsValid()) { PC()->BeginEnterVehicle(Car->Get()); } })
		.WaitUntil([PC]() { return PC() && PC()->GetDrivenVehicle() != nullptr; }, 8.f)
		.Wait(0.8f)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(1.f, 0.f, false); } })
		.Wait(5.0f)
		.Do([PC]()
		{
			const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			UE_LOG(LogTemp, Display, TEXT("HeistShots: interstate driving on the deck %.0f km/h at height %.1f m, wheels on ground %d"), V ? V->GetSpeedKmh() : -1.f,
				V ? V->GetActorLocation().Z / 100.f : 0.f, V ? V->DevWheelsOnGround() : -1);
		})
		.Shot(TEXT("HeistI9_Driving"));
		// Handling at speed on the long, straight deck: a short steering tap and a lane change (the car must not snap sideways), then
		// a handbrake turn (the tail must come round and the car keep moving). Body slip = how sideways
		// the car moves, in degrees.
		auto Slip = [](const AHeistVehicle* V)
		{
			const FVector Vel = V->GetVelocity();
			const float Fw = FVector::DotProduct(Vel, V->GetActorForwardVector());
			const float Sd = FVector::DotProduct(Vel, V->GetActorRightVector());
			return Vel.Size() > 300.f ? FMath::RadiansToDegrees(FMath::Atan2(Sd, FMath::Abs(Fw))) : 0.f;
		};
		TSharedRef<TArray<float>> H = MakeShared<TArray<float>>();      // max |slip|, start yaw, start speed
		auto Measure = [PC, H, Slip](const TCHAR* What)
		{
			return [PC, H, Slip, What]()
			{
				const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
				if (!V || H->Num() < 3) { return; }
				UE_LOG(LogTemp, Display, TEXT("HeistShots: handling %s from %.0f km/h: max body slip %.1f deg, heading change %.0f deg, now %.0f km/h"),
					What, (*H)[2], (*H)[0], FMath::FindDeltaAngleDegrees((*H)[1], V->GetActorRotation().Yaw), V->GetSpeedKmh());
			};
		};
		auto StartH = [PC, H]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; H->Reset(); if (V) { H->Add(0.f); H->Add(V->GetActorRotation().Yaw); H->Add(V->GetSpeedKmh()); } };
		auto TrackSlip = [PC, H, Slip]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; if (V && H->Num() == 3) { (*H)[0] = FMath::Max((*H)[0], FMath::Abs(Slip(V))); } };
		Seq->Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.4f, 0.f, false); } })
		.Do(StartH)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.4f, 1.f, false); } })
		.Repeat(0.2f, TrackSlip)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.4f, -1.f, false); } })
		.Repeat(0.2f, TrackSlip)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.4f, 0.f, false); } })
		.Repeat(1.0f, TrackSlip)
		.Do(Measure(TEXT("full-lock flick right-left 0.2 + 0.2 s")))
		.Shot(TEXT("HeistI9_Flick"))
		.Do(StartH)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.4f, -0.5f, false); } })
		.Repeat(0.4f, TrackSlip)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.4f, 0.5f, false); } })
		.Repeat(0.4f, TrackSlip)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.4f, 0.f, false); } })
		.Repeat(1.0f, TrackSlip)
		.Do(Measure(TEXT("lane change")))
		// Down to ~70 km/h, then the handbrake with the wheel turned.
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, false); } })
		.WaitUntil([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; return !V || V->GetSpeedKmh() < 75.f; }, 10.f)
		.Do(StartH)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.3f, 1.f, true); } })
		.Repeat(0.6f, TrackSlip)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(0.6f, -0.4f, false); } })
		.Repeat(0.4f, TrackSlip)
		.Shot(TEXT("HeistI9_Drift"))
		.Repeat(1.0f, TrackSlip)
		.Do(Measure(TEXT("handbrake turn")));
		Seq->Wait(0.f)
		.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, false); } })
		.WaitUntil([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; return V && V->GetSpeedKmh() < 1.f; }, 10.f)
		.Do([PC]() { if (PC()) { PC()->DevClearDriveInput(); } })
		.Do([Cam]() { if (Cam->IsValid()) { Cam->Get()->Destroy(); } });
	}

	if (Wants(TEXT("city")))
	{
		// City polish review: yards in Las Palmas, a street corner, downtown pavers, from above and at eye level.
		struct FView { const TCHAR* Name; double X, Y, Z, TX, TY, TZ; };
		static const FView Views[] = {
			{ TEXT("HeistCity_LasPalmasAir"), 230.0, 120.0, 55.0, 250.0, 170.0, 0.0 },
			{ TEXT("HeistCity_Yards"), 300.0, 150.0, 14.0, 320.0, 178.0, 0.0 },
			{ TEXT("HeistCity_HouseStreet"), 268.0, 222.0, 1.7, 230.0, 222.0, 1.5 },
			{ TEXT("HeistCity_Corner"), -66.0 + 10.0, -116.0 + 4.0, 1.8, -66.0 - 30.0, -116.0, 1.5 },
			{ TEXT("HeistCity_Downtown"), -300.0, 6.0, 2.0, -250.0, 0.0, 2.0 },
			{ TEXT("HeistCity_BayfrontAir"), -380.0, -60.0, 70.0, -330.0, 20.0, 0.0 },
		};
		TSharedRef<TWeakObjectPtr<ACameraActor>> Cam = MakeShared<TWeakObjectPtr<ACameraActor>>();
		Seq->Do([this, Cam, PC]()
		{
			if (PC()) { PC()->SetAdminMode(true); }
			ACameraActor* C = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (C) { C->GetCameraComponent()->SetFieldOfView(75.f); C->GetCameraComponent()->bConstrainAspectRatio = false; }
			*Cam = C;
			if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(C, 0.f); }
		});
		for (const FView& V : Views)
		{
			const FString Name = V.Name;
			const FVector From = CityToWorld(V.X, V.Y, V.Z), To = CityToWorld(V.TX, V.TY, V.TZ);
			Seq->Do([Cam, Char, From, To]()
			{
				if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(From + FVector(0, 0, 200.f), FRotator::ZeroRotator); }
				if (ACameraActor* C = Cam->Get()) { C->SetActorLocationAndRotation(From, (To - From).Rotation()); }
			})
			.Wait(0.5f).WaitUntil(Streamed, 40.f).Wait(2.5f)
			.Do([PC, Name]()
			{
				UE_LOG(LogTemp, Display, TEXT("HeistShots: city view %s fps %.1f (game %.1f ms, render %.1f ms, gpu %.1f ms)"), *Name, PC() ? PC()->GetFps() : 0.f,
					FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
			})
			.Shot(*Name);
		}
		Seq->Do([this, Cam, PC]()
		{
			if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(P->GetPawn(), 0.f); }
			if (Cam->IsValid()) { Cam->Get()->Destroy(); }
		});
	}

	if (Wants(TEXT("vehicles")))
	{
		// Showroom: every model in a row on Bayshore Drive, photographed four at a time, then a few
		// with their doors open (conventional, scissor, dihedral, a pickup) and one from above.
		TSharedRef<TArray<TWeakObjectPtr<AHeistVehicle>>> Cars = MakeShared<TArray<TWeakObjectPtr<AHeistVehicle>>>();
		TSharedRef<TWeakObjectPtr<ACameraActor>> Cam = MakeShared<TWeakObjectPtr<ACameraActor>>();
		const double RowX = -564.0, Y0 = -112.0, Step = 7.5;
		auto Ground = [this](const FVector& At)
		{
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 3000), At - FVector(0, 0, 3000), ECC_Visibility)) { return Hit.ImpactPoint.Z; }
			return At.Z;
		};
		Seq->Do([Char, PC, CityToWorld]() { if (PC()) { PC()->SetAdminMode(true); } if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(CityToWorld(-545.0, 0.0, 30.0), FRotator::ZeroRotator); } })
		.Wait(0.5f).WaitUntil(Streamed, 30.f).Wait(1.0f)
		.Do([this, Cars, CityToWorld, Ground, RowX, Y0, Step]()
		{
			const TArray<FHeistVehicleSpec>& All = HeistVehicles::All();
			for (int32 i = 0; i < All.Num(); ++i)
			{
				const FVector P = CityToWorld(RowX, Y0 + i * Step, 0.0);
				const float Z = Ground(P);
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), FTransform(FRotator(0.f, -90.f, 0.f), FVector(P.X, P.Y, Z + 200.f)),
					nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
				if (!V) { continue; }
				V->ModelId = All[i].Id;
				V->PaintIndex = 0;
				V->FinishSpawning(FTransform(FRotator(0.f, -90.f, 0.f), FVector(P.X, P.Y, Z + 200.f)));
				const FHeistVehicleSpec* S = V->GetSpec();
				const float Half = S ? (S->Height - S->Ride - 4.f) * 0.5f : 60.f;
				V->SetActorLocation(FVector(P.X, P.Y, Z + (S ? S->Ride + 4.f : 20.f) + Half));
				Cars->Add(V);
			}
			UE_LOG(LogTemp, Display, TEXT("HeistShots: vehicles spawned %d of %d models"), Cars->Num(), All.Num());
		})
		.WaitUntil(Streamed, 120.f)
		.Do([this, Cam]()
		{
			ACameraActor* C = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (C) { C->GetCameraComponent()->SetFieldOfView(55.f); C->GetCameraComponent()->bConstrainAspectRatio = false; }
			*Cam = C;
			if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(C, 0.f); }
		});
		auto Look = [Cam](const FVector& From, const FVector& At)
		{
			if (ACameraActor* C = Cam->Get()) { C->SetActorLocationAndRotation(From, (At - From).Rotation()); }
		};
		for (int32 g = 0; g < 8; ++g)
		{
			const double Mid = Y0 + (g * 4 + 1.5) * Step;
			Seq->Do([Look, CityToWorld, RowX, Mid]() { Look(CityToWorld(RowX + 9.0, Mid - 9.0, 2.6), CityToWorld(RowX, Mid, 0.7)); })
			.Wait(0.4f).WaitUntil(Streamed, 10.f).Wait(1.2f)
			.Shot(*FString::Printf(TEXT("HeistCars_%d"), g));
		}
		// Close-ups with doors open: index in the catalog order.
		for (const TCHAR* Id : { TEXT("CorvanAvera"), TEXT("BugarVesper"), TEXT("ArdentMirage"), TEXT("RidgewayR150"), TEXT("ValerianSpyder"), TEXT("BugarNoctis") })
		{
			const FName ModelId(Id);
			Seq->Do([Cars, ModelId, Look]()
			{
				for (const TWeakObjectPtr<AHeistVehicle>& W : *Cars)
				{
					AHeistVehicle* V = W.Get();
					if (!V || V->GetModelId() != ModelId) { continue; }
					for (int32 d = 0; d < V->NumDoors(); ++d) { V->SetDoorTarget(d, 1.f); }
					const FVector C = V->GetActorLocation();
					// From the driver's side (the car faces world -Y, so its left is world -X).
					Look(C + FVector(-520.f, 250.f, 170.f), C + FVector(0.f, 0.f, -10.f));
				}
			})
			.Wait(1.2f)
			.Shot(*FString::Printf(TEXT("HeistCarDoors_%s"), Id));
		}
		Seq->Do([Look, CityToWorld, RowX, Y0, Step]() { Look(CityToWorld(RowX + 0.5, Y0 + 2 * Step, 9.0), CityToWorld(RowX, Y0 + 2 * Step + 0.01, 0.0)); })
		.Wait(1.0f).Shot(TEXT("HeistCarTop"))
		.Do([Look, CityToWorld, RowX, Y0, Step]() { Look(CityToWorld(RowX + 1.2, Y0 - 6.0, 1.0), CityToWorld(RowX, Y0 + 6 * Step, 0.6)); })
		.Wait(1.0f).Shot(TEXT("HeistCarRow"))
		.Do([this, Cam, PC]()
		{
			if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(P->GetPawn(), 0.f); }
			if (Cam->IsValid()) { Cam->Get()->Destroy(); }
		});
	}
	if (Wants(TEXT("chapters"))) { AddChapterShots(Seq); }
	if (Wants(TEXT("people"))) { AddPeopleShots(Seq); }
	if (Wants(TEXT("finale"))) { AddFinaleShots(Seq); }
	if (Wants(TEXT("ramps"))) { AddRampShots(Seq); }
	if (Wants(TEXT("garage"))) { AddGarageShots(Seq); }
}

#endif