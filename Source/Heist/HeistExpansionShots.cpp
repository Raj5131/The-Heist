// Automated checks for the expansion-2 features (Docs/EXPANSION_BRIEF.md), part of -HeistShots.
#include "HeistWorldGameMode.h"

#if !UE_BUILD_SHIPPING

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeistDevShots.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "HeistVehicles.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "ShaderCompiler.h"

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
}

#endif
