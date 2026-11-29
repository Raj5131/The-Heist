// Automated check of the I-9 ramps (-HeistOnly=ramps): a real car driven up each ramp by its own
// wheels (throttle, steering toward the ramp's centre line), logging height against the ramp surface,
// wheels on the ground and speed, so a ramp a car falls through or bounces off shows up in numbers.
#include "HeistWorldGameMode.h"

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "HeistDevShots.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "HeistVehicles.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

namespace HeistRampCheck
{
	struct FRamp { const TCHAR* Name; TArray<FVector> Pts; };
	// Centre lines from Tools/City/Interstate.py (city metres x east, y north, z up), in travel order.
	TArray<FRamp> Ramps()
	{
		return {
			{ TEXT("1_wb_off"), { {-242.0, -257.4, 9.00}, {-254.0, -256.5, 9.00}, {-266.0, -254.3, 9.00}, {-278.0, -251.8, 9.00}, {-290.0, -249.6, 9.00}, {-302.0, -248.5, 9.00}, {-314.0, -248.5, 9.00}, {-326.0, -248.5, 8.79}, {-338.0, -248.5, 8.04}, {-350.0, -248.5, 6.95}, {-362.0, -248.5, 5.85}, {-374.0, -248.5, 4.74}, {-386.0, -248.5, 3.64}, {-398.0, -248.5, 2.54}, {-410.0, -248.5, 1.43}, {-422.0, -248.5, 0.47}, {-434.0, -248.5, 0.03}, {-446.0, -248.5, 0.00} } },
			{ TEXT("1_eb_on"), { {-446.0, -290.0, 0.00}, {-434.0, -290.0, 0.03}, {-422.0, -290.0, 0.47}, {-410.0, -290.0, 1.43}, {-398.0, -290.0, 2.54}, {-386.0, -290.0, 3.64}, {-374.0, -290.0, 4.74}, {-362.0, -290.0, 5.85}, {-350.0, -290.0, 6.95}, {-338.0, -290.0, 8.04}, {-326.0, -290.0, 8.79}, {-314.0, -290.0, 9.00}, {-302.0, -290.0, 9.00}, {-290.0, -288.6, 9.00}, {-278.0, -285.8, 9.00}, {-266.0, -282.5, 9.00}, {-254.0, -279.8, 9.00}, {-242.0, -278.6, 9.00} } },
			{ TEXT("2_eb_off"), { {222.0, -278.6, 9.00}, {234.0, -279.7, 9.00}, {246.0, -282.3, 9.00}, {258.0, -285.5, 9.00}, {270.0, -288.4, 9.00}, {282.0, -289.9, 9.00}, {294.0, -290.0, 9.00}, {306.0, -290.0, 8.88}, {318.0, -290.0, 8.26}, {330.0, -290.0, 7.23}, {342.0, -290.0, 6.16}, {354.0, -290.0, 5.09}, {366.0, -290.0, 4.02}, {378.0, -290.0, 2.95}, {390.0, -290.0, 1.87}, {402.0, -290.0, 0.83}, {414.0, -290.0, 0.16}, {426.0, -290.0, 0.00}, {432.0, -290.0, 0.00} } },
			{ TEXT("2_wb_on"), { {432.0, -248.5, 0.00}, {420.0, -248.5, 0.02}, {408.0, -248.5, 0.43}, {396.0, -248.5, 1.34}, {384.0, -248.5, 2.41}, {372.0, -248.5, 3.48}, {360.0, -248.5, 4.55}, {348.0, -248.5, 5.63}, {336.0, -248.5, 6.70}, {324.0, -248.5, 7.77}, {312.0, -248.5, 8.63}, {300.0, -248.5, 8.99}, {288.0, -248.5, 9.00}, {276.0, -249.0, 9.00}, {264.0, -250.8, 9.00}, {252.0, -253.2, 9.00}, {240.0, -255.6, 9.00}, {228.0, -257.1, 9.00}, {222.0, -257.4, 9.00} } },
		};
	}
}

void AHeistWorldGameMode::AddGarageShots(TSharedRef<HeistDevShots::FSequence> Seq)
{
	// The admin garage (B): open it, then spawn two cars in front of Eli, one while flying.
	auto PC = [this]() { return Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0)); };
	auto Char = [PC]() { AHeistPlayerController* P = PC(); return P ? Cast<AHeistPlayerCharacter>(P->GetPawn()) : nullptr; };
	auto Streamed = [this]()
	{
		UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
		return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading();
	};
	auto CarCount = [this]() { int32 N = 0; for (TActorIterator<AHeistVehicle> It(GetWorld()); It; ++It) { ++N; } return N; };
	TSharedRef<int32> Before = MakeShared<int32>(0);
	Seq->Do([PC, Char]()
	{
		if (PC()) { PC()->SetAdminMode(false); }
		if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(FVector(18600.f, -400.f, 120.f), FRotator(0.f, 90.f, 0.f)); }   // Avenida Flores
		if (PC()) { PC()->SetControlRotation(FRotator(-12.f, 0.f, 0.f)); }
	})
	.Wait(0.5f).WaitUntil(Streamed, 30.f).Wait(1.0f)
	.Do([PC]() { if (PC()) { PC()->OpenCarPicker(); } })
	.Wait(0.8f).Shot(TEXT("HeistGarage"))
	.Do([PC, Before, CarCount]()
	{
		*Before = CarCount();
		const bool bOk = PC() && PC()->SpawnCarInFront(TEXT("BugarNoctis"));
		if (PC()) { PC()->CloseCarPicker(); }
		UE_LOG(LogTemp, Display, TEXT("HeistShots: check garage spawns a car on foot: %s"), bOk ? TEXT("ok") : TEXT("FAILED"));
	})
	.Wait(1.5f).Shot(TEXT("HeistGarageSpawned"))
	.Do([PC]() { if (PC()) { PC()->SetAdminMode(true); } })
	.Repeat(1.2f, [Char]() { if (AHeistPlayerCharacter* C = Char()) { C->AddActorWorldOffset(FVector(0.f, 0.f, 600.f * 0.016f)); } })
	.Do([PC, Char, Before, CarCount]()
	{
		const bool bOk = PC() && PC()->SpawnCarInFront(TEXT("SorrentoFiamma"));
		const AHeistPlayerCharacter* C = Char();
		UE_LOG(LogTemp, Display, TEXT("HeistShots: check garage from the air lands Eli by the door: %s (spawned %d, flying %d, cars %d -> %d, the first replaced)"),
			bOk && C && !C->IsAdminFlying() && CarCount() == *Before + 1 ? TEXT("ok") : TEXT("FAILED"), bOk, C && C->IsAdminFlying(), *Before, CarCount());
	})
	.Wait(1.5f).Shot(TEXT("HeistGarageFromAir"));
	// Hair at speed: get in, floor it down the street, and look at Eli's head from beside the car.
	TSharedRef<TWeakObjectPtr<ACameraActor>> Cam = MakeShared<TWeakObjectPtr<ACameraActor>>();
	Seq->Do([this, PC]()
	{
		AHeistVehicle* Near = nullptr;
		for (TActorIterator<AHeistVehicle> It(GetWorld()); It; ++It) { Near = *It; }
		if (PC() && Near) { PC()->BeginEnterVehicle(Near); }
	})
	.WaitUntil([PC]() { return PC() && PC()->GetDrivenVehicle() != nullptr; }, 8.f)
	.Wait(0.5f)
	.Do([PC]() { if (PC()) { PC()->DevSetDriveInput(1.f, 0.f, false); } })
	.Wait(3.5f)
	.Do([this, Cam]()
	{
		ACameraActor* C = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (C) { C->GetCameraComponent()->SetFieldOfView(40.f); C->GetCameraComponent()->bConstrainAspectRatio = false; }
		*Cam = C;
		if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(C, 0.f); }
	});
	auto Follow = [this, Cam, PC]()
	{
		const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
		AHeistPlayerCharacter* Eli = nullptr;
		for (TActorIterator<AHeistPlayerCharacter> It(GetWorld()); It; ++It) { Eli = *It; }
		if (!V || !Eli || !Cam->IsValid()) { return; }
		const FVector Head = Eli->GetMesh()->GetSocketLocation(TEXT("head"));
		const FVector From = Head - V->GetActorRightVector() * 260.f + V->GetActorForwardVector() * 120.f + FVector(0.f, 0.f, 30.f);
		Cam->Get()->SetActorLocationAndRotation(From, (Head - From).Rotation());
	};
	Seq->Repeat(0.6f, Follow)
	.Do([PC]() { const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr; UE_LOG(LogTemp, Display, TEXT("HeistShots: hair check at %.0f km/h"), V ? V->GetSpeedKmh() : -1.f); })
	.Shot(TEXT("HeistHairAtSpeed_a"))
	.Repeat(0.5f, Follow).Shot(TEXT("HeistHairAtSpeed_b"))
	.Do([this, PC, Cam]()
	{
		if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, true); }
		if (APlayerController* P = UGameplayStatics::GetPlayerController(this, 0)) { P->SetViewTargetWithBlend(P->GetPawn(), 0.f); }
		if (Cam->IsValid()) { Cam->Get()->Destroy(); }
	})
	.Wait(2.5f)
	.Do([PC]() { if (PC()) { PC()->DevClearDriveInput(); } });
}

void AHeistWorldGameMode::AddRampShots(TSharedRef<HeistDevShots::FSequence> Seq)
{
	auto PC = [this]() { return Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0)); };
	auto Char = [PC]() { AHeistPlayerController* P = PC(); return P ? Cast<AHeistPlayerCharacter>(P->GetPawn()) : nullptr; };
	auto W = [](const FVector& C) { return FVector(C.X * 100.0, -C.Y * 100.0, C.Z * 100.0); };
	auto Streamed = [this]()
	{
		UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
		return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading();
	};
	TSharedRef<TWeakObjectPtr<AHeistVehicle>> Car = MakeShared<TWeakObjectPtr<AHeistVehicle>>();
	struct FRun { float MaxBelow = 0.f; float MaxAbove = 0.f; int32 Airborne = 0; int32 Samples = 0; float MinSpeed = 1e9f; float Progress = 0.f; int32 Stuck = 0; };

	for (const HeistRampCheck::FRamp& RampDef : HeistRampCheck::Ramps())
	{
		// Up the ramp: on-ramps as built, off-ramps against their direction (the way a player would go up them).
		TArray<FVector> Pts = RampDef.Pts;
		if (Pts[0].Z > Pts.Last().Z) { Algo::Reverse(Pts); }
		const FString Name(RampDef.Name);
		TSharedRef<FRun> Run = MakeShared<FRun>();
		TSharedRef<int32> Target = MakeShared<int32>(1);
		Seq->Do([this, PC, Char, Car, Pts, W]()
		{
			if (PC() && PC()->GetDrivenVehicle())
			{
				// Out of the last car: on an open street if it's stuck against something.
				AHeistVehicle* Old = PC()->GetDrivenVehicle();
				PC()->DevClearDriveInput();
				if (!PC()->ExitVehicle())
				{
					Old->TeleportTo(W(FVector(-200.0, -230.0, 0.0)) + FVector(0, 0, 120.f), FRotator::ZeroRotator, false, true);
				}
			}
			if (PC()) { PC()->SetAdminMode(true); }
			const FVector Back = Pts[0] - (Pts[1] - Pts[0]).GetSafeNormal() * 12.0;     // a run-up on the street
			if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(W(Back) + FVector(0, 0, 400.f), FRotator::ZeroRotator); }
		})
		.Wait(1.5f)
		.Do([PC, Char, Pts, W]()
		{
			if (PC() && PC()->GetDrivenVehicle()) { PC()->ExitVehicle(); }
		})
		.Wait(2.5f)
		.Do([PC, Char, Pts, W]()
		{
			if (PC() && !PC()->GetDrivenVehicle()) { PC()->SetAdminMode(true); }
			const FVector Back = Pts[0] - (Pts[1] - Pts[0]).GetSafeNormal() * 12.0;
			if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(W(Back) + FVector(0, 0, 400.f), FRotator::ZeroRotator); }
		})
		.Wait(0.5f).WaitUntil(Streamed, 40.f).Wait(1.0f)
		.Do([this, PC, Char, Car, Pts, W]()
		{
			if (Car->IsValid() && (!PC() || PC()->GetDrivenVehicle() != Car->Get())) { Car->Get()->Destroy(); }
			const FVector Dir = (Pts[1] - Pts[0]).GetSafeNormal();
			const FVector Back = Pts[0] - Dir * 12.0;
			const FVector WDir = (W(Pts[1]) - W(Pts[0])).GetSafeNormal2D();
			const FHeistVehicleSpec* Sp = HeistVehicles::Find(TEXT("SorrentoFiamma"));
			const float Lift = Sp ? Sp->Ride + 4.f + (Sp->Height - Sp->Ride - 4.f) * 0.5f + 5.f : 80.f;
			const FTransform Xf(WDir.Rotation(), W(FVector(Back.X, Back.Y, 0.0)) + FVector(0, 0, Lift));
			AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!V) { return; }
			V->ModelId = TEXT("SorrentoFiamma");
			V->PaintIndex = 1;
			V->FinishSpawning(Xf);
			*Car = V;
			if (PC()) { PC()->SetAdminMode(false); }
			if (AHeistPlayerCharacter* C = Char())
			{
				const FTransform Stand = V->GetDoorStandTransform();
				C->TeleportTo(Stand.GetLocation() + FVector(0, 0, 100.f), FRotator(0.f, V->GetDoorOutward().Rotation().Yaw + 180.f, 0.f));
			}
		})
		.Wait(1.0f)
		.Do([PC, Car]() { if (PC() && Car->IsValid()) { PC()->BeginEnterVehicle(Car->Get()); } })
		.WaitUntil([PC]() { return PC() && PC()->GetDrivenVehicle() != nullptr; }, 8.f)
		.Wait(1.5f)
		.Shot(*FString::Printf(TEXT("HeistRamp_%s_start"), *Name))
		.Repeat(30.f, [PC, Pts, W, Run, Target, Name]()
		{
			AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			if (!V || *Target >= Pts.Num()) { if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, false); } return; }
			const FVector L = V->GetActorLocation();
			// Next target point: the first one more than 10 m ahead.
			while (*Target < Pts.Num() && FVector::Dist2D(W(Pts[*Target]), L) < 1000.f) { ++*Target; }
			const int32 T = FMath::Min(*Target, Pts.Num() - 1);
			const FVector Goal = W(Pts[T]);
			const float Want = (Goal - L).GetSafeNormal2D().Rotation().Yaw;
			const float Delta = FMath::FindDeltaAngleDegrees(V->GetActorRotation().Yaw, Want);
			const float Speed = V->GetSpeedKmh();
			PC()->DevSetDriveInput(Speed < 55.f ? 0.7f : 0.15f, FMath::Clamp(Delta / 15.f, -1.f, 1.f), false);
			// Height against the ramp surface under the car (nearest centre-line point, interpolated).
			int32 Best = 0;
			for (int32 i = 0; i < Pts.Num(); ++i) { if (FVector::DistSquared2D(W(Pts[i]), L) < FVector::DistSquared2D(W(Pts[Best]), L)) { Best = i; } }
			const float Surf = Pts[Best].Z * 100.f;
			const float Rel = L.Z - Surf;                // car centre above the ramp top (cm)
			Run->Samples++;
			Run->MaxBelow = FMath::Min(Run->MaxBelow, Rel);
			Run->MaxAbove = FMath::Max(Run->MaxAbove, Rel);
			Run->Airborne += V->DevWheelsOnGround() == 0 ? 1 : 0;
			Run->Progress = FMath::Max(Run->Progress, float(Best) / float(Pts.Num() - 1));
			if (Run->Samples > 60) { Run->MinSpeed = FMath::Min(Run->MinSpeed, Speed); }
			if (Run->Samples > 60 && Speed < 2.f && Run->Stuck++ == 10)
			{
				// What is in front of the car: traces at several heights, every channel that blocks it.
				const FVector F = V->GetActorForwardVector();
				for (const float Hz : { -40.f, -20.f, 0.f, 30.f })
				{
					TArray<FHitResult> Hits;
					FCollisionQueryParams Q(TEXT("RampProbe"), true, V);
					const FVector S = L + FVector(0, 0, Hz);
					V->GetWorld()->LineTraceMultiByObjectType(Hits, S, S + F * 500.f, FCollisionObjectQueryParams::AllObjects, Q);
					for (const FHitResult& H : Hits)
					{
						UE_LOG(LogTemp, Display, TEXT("HeistShots: ramp %s stuck: at dz %.0f hit %s / %s (%s) at %.0f cm, normal %s"), *Name, Hz,
							H.GetActor() ? *H.GetActor()->GetName() : TEXT("-"), H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("-"),
							H.GetComponent() ? *H.GetComponent()->GetCollisionProfileName().ToString() : TEXT("-"), H.Distance, *H.ImpactNormal.ToCompactString());
					}
				}
				TArray<FOverlapResult> Over;
				V->GetWorld()->OverlapMultiByObjectType(Over, L + F * 250.f, FQuat::Identity, FCollisionObjectQueryParams::AllObjects, FCollisionShape::MakeSphere(150.f), FCollisionQueryParams(TEXT("RampProbe2"), false, V));
				for (const FOverlapResult& O : Over)
				{
					const UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(O.GetComponent());
					UE_LOG(LogTemp, Display, TEXT("HeistShots: ramp %s stuck: overlapping %s mesh %s at %s"), *Name, O.GetActor() ? *O.GetActor()->GetName() : TEXT("-"),
						SM && SM->GetStaticMesh() ? *SM->GetStaticMesh()->GetName() : TEXT("-"), O.GetActor() ? *(O.GetActor()->GetActorLocation() / 100.f).ToCompactString() : TEXT("-"));
				}
			}
			if (Run->Samples % 15 == 0)
			{
				UE_LOG(LogTemp, Display, TEXT("HeistShots: ramp %s at (%.1f, %.1f) z %.2f m, ramp z %.2f, rel %.0f cm, wheels %d, %.0f km/h, steer %.2f"), *Name,
					L.X / 100.f, -L.Y / 100.f, L.Z / 100.f, Surf / 100.f, Rel, V->DevWheelsOnGround(), Speed, FMath::Clamp(Delta / 15.f, -1.f, 1.f));
			}
			if (Run->Samples == 120) { HeistDevShots::Shot(FString::Printf(TEXT("HeistRamp_%s_mid"), *Name)); }
		})
		.Do([PC, Run, Name, Pts, W]()
		{
			const AHeistVehicle* V = PC() ? PC()->GetDrivenVehicle() : nullptr;
			const FVector L = V ? V->GetActorLocation() : FVector::ZeroVector;
			const bool bTop = V && Run->Progress >= 0.9f && L.Z > Pts.Last().Z * 100.f - 100.f;
			const bool bOk = bTop && Run->MaxBelow > -60.f && Run->Airborne < 8;
			UE_LOG(LogTemp, Display, TEXT("HeistShots: check ramp %s driven up: %s (reached top %d, progress %.0f%%, lowest %.0f cm vs ramp, highest %.0f, airborne samples %d of %d, min speed %.0f, end z %.1f m)"),
				*Name, bOk ? TEXT("ok") : TEXT("FAILED"), bTop, Run->Progress * 100.f, Run->MaxBelow, Run->MaxAbove, Run->Airborne, Run->Samples, Run->MinSpeed, L.Z / 100.f);
		})
		.Shot(*FString::Printf(TEXT("HeistRamp_%s_end"), *Name));
	}
	Seq->Do([PC]() { if (PC()) { PC()->DevSetDriveInput(-1.f, 0.f, true); } }).Wait(2.f)
	.Do([PC, Car]() { if (PC()) { PC()->DevClearDriveInput(); PC()->ExitVehicle(); } })
	.Wait(2.f).Do([Car]() { if (Car->IsValid()) { Car->Get()->Destroy(); } });
}

#endif
