// Automated checks for the expansion-2 features (Docs/EXPANSION_BRIEF.md), part of -HeistShots.
#include "HeistWorldGameMode.h"

#if !UE_BUILD_SHIPPING

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeistDevShots.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

void AHeistWorldGameMode::AddExpansionShots(TSharedRef<HeistDevShots::FSequence> Seq, const TArray<FString>& Only)
{
	auto Wants = [&Only](const TCHAR* Section) { return Only.Num() == 0 || Only.Contains(Section); };
	auto PC = [this]() { return Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0)); };
	auto Char = [PC]() { AHeistPlayerController* P = PC(); return P ? Cast<AHeistPlayerCharacter>(P->GetPawn()) : nullptr; };
	auto CityToWorld = [](double X, double Y, double Z) { return FVector(X * 100.0, -Y * 100.0, Z * 100.0); };
	auto Streamed = [this]()
	{
		UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
		return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading();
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
}

#endif
