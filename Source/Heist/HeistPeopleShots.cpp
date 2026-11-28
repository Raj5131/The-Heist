// Automated check for the people pass (-HeistShots -HeistOnly=people): the bodies up close, the crowd
// on a street, a driver pulled out, Eli getting in and out of a car, and swimming, from fixed cameras.
#include "HeistWorldGameMode.h"

#if !UE_BUILD_SHIPPING

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeistCivilian.h"
#include "HeistCrowd.h"
#include "HeistDevShots.h"
#include "HeistPeople.h"
#include "HeistPlayerCharacter.h"
#include "HeistPlayerController.h"
#include "HeistVehicles.h"
#include "HeistWorldActors.h"
#include "Kismet/GameplayStatics.h"
#include "RHI.h"
#include "RenderCore.h"
#include "ShaderCompiler.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

void AHeistWorldGameMode::AddPeopleShots(TSharedRef<HeistDevShots::FSequence> Seq)
{
	auto PC = [this]() { return Cast<AHeistPlayerController>(UGameplayStatics::GetPlayerController(this, 0)); };
	auto Char = [PC]() { AHeistPlayerController* P = PC(); return P ? Cast<AHeistPlayerCharacter>(P->GetPawn()) : nullptr; };
	auto CityToWorld = [](double X, double Y, double Z) { return FVector(X * 100.0, -Y * 100.0, Z * 100.0); };
	auto Streamed = [this]()
	{
		UWorldPartitionSubsystem* WP = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
		return (!WP || WP->IsAllStreamingCompleted()) && !IsAsyncLoading() && !(GShaderCompilingManager && GShaderCompilingManager->IsCompiling());
	};
	auto Ground = [this](const FVector& At)
	{
		FHitResult Hit;
		FCollisionQueryParams Q(TEXT("PeopleShots"), false);
		for (TActorIterator<APawn> It(GetWorld()); It; ++It) { Q.AddIgnoredActor(*It); }
		return GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 500.f), At - FVector(0, 0, 1500.f), ECC_Visibility, Q) ? Hit.ImpactPoint.Z : At.Z;
	};
	TSharedRef<TWeakObjectPtr<ACameraActor>> Cam = MakeShared<TWeakObjectPtr<ACameraActor>>();
	auto CamAt = [Cam](const FVector& From, const FVector& To, float Fov)
	{
		if (ACameraActor* C = Cam->Get())
		{
			C->SetActorLocationAndRotation(From, (To - From).Rotation());
			C->GetCameraComponent()->SetFieldOfView(Fov);
		}
	};
	auto UseCam = [this, Cam](bool bOn)
	{
		return [this, Cam, bOn]()
		{
			APlayerController* P = UGameplayStatics::GetPlayerController(this, 0);
			if (bOn && !Cam->IsValid())
			{
				ACameraActor* C = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
				if (C) { C->GetCameraComponent()->bConstrainAspectRatio = false; }
				*Cam = C;
			}
			if (P) { P->SetViewTargetWithBlend(bOn ? (AActor*)Cam->Get() : (AActor*)P->GetPawn(), 0.f); }
		};
	};
	auto Fps = [PC](const TCHAR* What)
	{
		const FString W = What;
		return [PC, W]()
		{
			UE_LOG(LogTemp, Display, TEXT("HeistShots: people %s fps %.1f (game %.1f ms, render %.1f ms, gpu %.1f ms)"), *W, PC() ? PC()->GetFps() : 0.f,
				FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
		};
	};

	// -HeistSwimOnly: just the swimming part (the water is made see-through for it).
	const bool bSwimOnly = FParse::Param(FCommandLine::Get(), TEXT("HeistSwimOnly"));
	if (!bSwimOnly)
	{
	// ---------------------------------------------------------------- the bodies, up close
	// A quiet stretch of pavement downtown.
	const FVector Spot = CityToWorld(-60.0, -120.5, 0.0);
	TSharedRef<TArray<TWeakObjectPtr<AHeistPedestrian>>> Line = MakeShared<TArray<TWeakObjectPtr<AHeistPedestrian>>>();
	TSharedRef<TArray<TWeakObjectPtr<AHeistNPC>>> CastLine = MakeShared<TArray<TWeakObjectPtr<AHeistNPC>>>();
	Seq->Do([PC, Char, Spot]()
	{
		if (PC()) { PC()->SetAdminMode(true); }
		if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(Spot + FVector(-600.f, -500.f, 400.f), FRotator::ZeroRotator); }
	})
	.Wait(0.5f).WaitUntil(Streamed, 40.f)
	.Do([PC]() { if (PC()) { PC()->SetAdminMode(false); } })
	.Wait(1.0f)
	.Do(UseCam(true))
	.Do([this, Line, Ground, Spot]()
	{
		static const TCHAR* Ids[] = { TEXT("Male_Adult_08"), TEXT("Female_Adult_08"), TEXT("Male_Adult_03") };
		for (int32 i = 0; i < 3; ++i)
		{
			FVector P = Spot + FVector((i - 1) * 110.f, 0.f, 0.f);
			P.Z = Ground(P);
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AHeistPedestrian* A = GetWorld()->SpawnActor<AHeistPedestrian>(AHeistPedestrian::StaticClass(), FTransform(FRotator(0.f, 90.f, 0.f), P), SP);
			if (A) { A->Dress(Ids[i], 0.33f * i); }
			Line->Add(A);
			UE_LOG(LogTemp, Display, TEXT("HeistShots: people lineup %s mesh=%s"), Ids[i], A && A->GetBody()->GetSkeletalMeshAsset() ? *A->GetBody()->GetSkeletalMeshAsset()->GetName() : TEXT("none"));
		}
	})
	.Wait(1.0f).WaitUntil(Streamed, 20.f).Wait(1.5f)
	.Do([CamAt, Spot, Ground]() { const float Z = Ground(Spot); CamAt(FVector(Spot.X, Spot.Y + 520.f, Z + 150.f), FVector(Spot.X, Spot.Y, Z + 100.f), 55.f); })
	.Wait(0.4f).Shot(TEXT("HeistPeople_1_Idle"))
	.Do([Line]() { for (auto& A : *Line) { if (A.IsValid() && A->GetAnim()) { A->GetAnim()->SetSpeed(140.f); } } })
	.Wait(1.3f).Shot(TEXT("HeistPeople_2_Walk_a"))
	.Wait(0.35f).Shot(TEXT("HeistPeople_2_Walk_b"))
	.Do([CamAt, Spot, Ground]() { const float Z = Ground(Spot); CamAt(FVector(Spot.X + 520.f, Spot.Y + 60.f, Z + 130.f), FVector(Spot.X, Spot.Y, Z + 95.f), 55.f); })
	.Wait(0.4f).Shot(TEXT("HeistPeople_3_Walk_Side"))
	.Do([Line]() { for (auto& A : *Line) { if (A.IsValid() && A->GetAnim()) { A->GetAnim()->SetSpeed(320.f); } } })
	.Wait(1.2f).Shot(TEXT("HeistPeople_4_Run_Side"))
	.Do([Line]() { for (auto& A : *Line) { if (A.IsValid() && A->GetAnim()) { A->GetAnim()->SetSpeed(0.f); A->GetAnim()->PlayIdleVariant(0); } } })
	.Do([CamAt, Spot, Ground]() { const float Z = Ground(Spot); CamAt(FVector(Spot.X, Spot.Y + 150.f, Z + 160.f), FVector(Spot.X, Spot.Y, Z + 150.f), 40.f); })
	.Wait(1.6f).Shot(TEXT("HeistPeople_5_Faces"))
	.Do([Line]() { for (auto& A : *Line) { if (A.IsValid()) { A->Destroy(); } } Line->Reset(); })
	// Eli himself, on his animation blueprint.
	.Do(UseCam(false))
	.Do([Char, PC, Spot, Ground]()
	{
		if (AHeistPlayerCharacter* C = Char())
		{
			C->TeleportTo(FVector(Spot.X, Spot.Y, Ground(Spot) + 95.f), FRotator(0.f, 90.f, 0.f));
			UE_LOG(LogTemp, Display, TEXT("HeistShots: people Eli mesh=%s"), C->GetMesh()->GetSkeletalMeshAsset() ? *C->GetMesh()->GetSkeletalMeshAsset()->GetName() : TEXT("none"));
		}
		if (PC()) { PC()->SetControlRotation(FRotator(-10.f, -90.f, 0.f)); }
	})
	.Wait(1.0f).Shot(TEXT("HeistPeople_6_Eli"))
	// Close-up: Eli's MetaHuman when built (Tools/Characters/CreateMetaHumans.py), else the Rocketbox face.
	.Do(UseCam(true))
	.Do([CamAt, Spot, Ground]() { const float Z = Ground(Spot); CamAt(FVector(Spot.X + 30.f, Spot.Y + 120.f, Z + 168.f), FVector(Spot.X, Spot.Y, Z + 160.f), 35.f); })
	.Wait(1.5f).WaitUntil(Streamed, 20.f).Shot(TEXT("HeistPeople_6b_EliClose"))
	// The story cast on their MetaHumans, in a row a few metres away.
	.Do([this, CastLine, Spot, Ground, CamAt]()
	{
		static const TCHAR* Who[] = { TEXT("June"), TEXT("Kenji"), TEXT("Dominic"), TEXT("Mara"), TEXT("Alex"), TEXT("Harlan") };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Who); ++i)
		{
			FVector P = Spot + FVector((i - 2.5f) * 95.f, 700.f, 0.f);
			P.Z = Ground(P) + 92.f;
			const FTransform T(FRotator(0.f, 90.f, 0.f), P);   // face the camera at +Y, lit like Eli's shot
			if (AHeistNPC* N = GetWorld()->SpawnActorDeferred<AHeistNPC>(AHeistNPC::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				N->NpcId = Who[i];
				N->FinishSpawning(T);
				CastLine->Add(N);
				UE_LOG(LogTemp, Display, TEXT("HeistShots: people cast %s metahuman=%s"), Who[i], HeistPeople::MetaHumanClass(Who[i]) ? TEXT("yes") : TEXT("no"));
			}
		}
		const float Z = Ground(Spot + FVector(0, 700.f, 0));
		CamAt(FVector(Spot.X, Spot.Y + 1070.f, Z + 150.f), FVector(Spot.X, Spot.Y + 700.f, Z + 110.f), 60.f);
	})
	.Wait(0.5f)
	.Do([CastLine]()
	{
		// The story hides extra copies of a placed NPC; these are only for the camera.
		for (auto& A : *CastLine)
		{
			if (!A.IsValid()) { continue; }
			A->SetActorHiddenInGame(false);
			UE_LOG(LogTemp, Display, TEXT("HeistShots: people cast %s at %s"), *A->NpcId.ToString(), *A->GetActorLocation().ToCompactString());
		}
	})
	.Wait(1.5f).WaitUntil(Streamed, 30.f).Wait(1.0f).Shot(TEXT("HeistPeople_6c_Cast"))
	.Do([CamAt, Spot, Ground]() { const float Z = Ground(Spot + FVector(0, 700.f, 0)); CamAt(FVector(Spot.X + 70.f, Spot.Y + 825.f, Z + 165.f), FVector(Spot.X + 47.f, Spot.Y + 700.f, Z + 158.f), 35.f); })   // Mara
	.Wait(0.8f).Shot(TEXT("HeistPeople_6d_CastClose"))
	.Do([CastLine]() { for (auto& A : *CastLine) { if (A.IsValid()) { A->Destroy(); } } CastLine->Reset(); })
	.Do(UseCam(false))
	.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector(1, 0, 0)); } })
	.Wait(1.2f).Shot(TEXT("HeistPeople_7_EliJog"))
	.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector::ZeroVector); } })
	.Wait(0.8f);

	// ---------------------------------------------------------------- the crowd on the street
	Seq->Do([this, Spot]() { if (UHeistCrowdSubsystem* Cr = UHeistCrowdSubsystem::Get(this)) { Cr->DevPopulateNear(Spot, 28); } })
	.Wait(1.0f).WaitUntil(Streamed, 20.f).Wait(5.0f)
	.Do(UseCam(true))
	.Do([CamAt, Spot, Ground]() { const float Z = Ground(Spot); CamAt(FVector(Spot.X + 900.f, Spot.Y + 250.f, Z + 170.f), FVector(Spot.X - 1500.f, Spot.Y - 100.f, Z + 120.f), 70.f); })
	.Wait(0.5f).Do(Fps(TEXT("crowd street"))).Shot(TEXT("HeistPeople_8_Crowd_Street"))
	.Wait(3.0f).Shot(TEXT("HeistPeople_8_Crowd_Street_b"))
	.Do([CamAt, Spot, Ground]() { const float Z = Ground(Spot); CamAt(FVector(Spot.X + 600.f, Spot.Y + 1500.f, Z + 1800.f), FVector(Spot.X - 300.f, Spot.Y - 200.f, Z), 70.f); })
	.Wait(0.5f).Shot(TEXT("HeistPeople_9_Crowd_Above"))
	.Wait(8.0f)
	.Do([this]()
	{
		if (const UHeistCrowdSubsystem* Cr = UHeistCrowdSubsystem::Get(this))
		{
			TMap<FName, int32> Bodies;
			for (const FHeistWalker& W : Cr->GetWalkers()) { if (W.Actor.IsValid()) { Bodies.FindOrAdd(W.Actor->GetPerson())++; } }
			UE_LOG(LogTemp, Display, TEXT("HeistShots: people crowd walkers %d / cap %d, %d different bodies, tick %.3f ms, crossings %d pauses %d turnbacks %d dodges %d flees %d"),
				Cr->NumWalkers(), Cr->MaxWalkers(), Bodies.Num(), Cr->DevTickMsAvg, Cr->DevCrossings, Cr->DevPauses, Cr->DevTurnBacks, Cr->DevDodges, Cr->DevFlees);
		}
	})
	.Do(Fps(TEXT("crowd after")));

	// ---------------------------------------------------------------- cars: pulled out, getting in and out
	TSharedRef<TWeakObjectPtr<AHeistVehicle>> Car = MakeShared<TWeakObjectPtr<AHeistVehicle>>();
	const double LaneX = -564.0, LaneY = -60.0;
	Seq->Do(UseCam(false))
	.Do([Char, PC, CityToWorld, LaneX, LaneY]()
	{
		if (PC()) { PC()->SetAdminMode(true); }
		if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(CityToWorld(LaneX + 10.0, LaneY, 20.0), FRotator::ZeroRotator); }
	})
	.Wait(0.5f).WaitUntil(Streamed, 30.f)
	.Do([PC]() { if (PC()) { PC()->SetAdminMode(false); } })
	.Wait(0.8f)
	.Do([this, Car, Char, PC, CityToWorld, LaneX, LaneY, Ground]()
	{
		const FVector P = CityToWorld(LaneX, LaneY, 0.0);
		const float Z = Ground(P);
		const FTransform Xf(FRotator(0.f, -90.f, 0.f), FVector(P.X, P.Y, Z + 300.f));
		AHeistVehicle* V = GetWorld()->SpawnActorDeferred<AHeistVehicle>(AHeistVehicle::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!V) { return; }
		V->ModelId = TEXT("CorvanAvera");
		V->PaintIndex = 5;
		V->FinishSpawning(Xf);
		if (const FHeistVehicleSpec* S = V->GetSpec()) { V->SetActorLocation(FVector(P.X, P.Y, Z + S->Ride + 4.f + (S->Height - S->Ride - 4.f) * 0.5f)); }
		V->SetNpcDriver(true);
		*Car = V;
		AHeistPlayerCharacter* C = Char();
		const FTransform Stand = V->GetDoorStandTransform();
		const float Yaw = V->GetDoorOutward().Rotation().Yaw + 180.f;
		if (C) { C->TeleportTo(Stand.GetLocation() + V->GetDoorOutward() * 60.f + FVector(0, 0, 95.f), FRotator(0.f, Yaw, 0.f)); }
		if (PC()) { PC()->SetControlRotation(FRotator(-12.f, Yaw - 35.f, 0.f)); }
	})
	.Wait(0.5f).WaitUntil(Streamed, 60.f).Wait(1.0f)
	.Do(UseCam(true))
	.Do([Car, CamAt]()
	{
		if (AHeistVehicle* V = Car->Get())
		{
			// Beside the driver's door, a little ahead of it, at eye level.
			const FTransform Stand = V->GetDoorStandTransform();
			const FVector Out = V->GetDoorOutward();
			const FVector Fwd = V->GetActorForwardVector();
			// Behind the opened door (it hinges at the front), looking forward at the seat.
			CamAt(Stand.GetLocation() + Out * 330.f - Fwd * 300.f + FVector(0, 0, 140.f), Stand.GetLocation() - Out * 70.f + Fwd * 20.f + FVector(0, 0, 85.f), 60.f);
			UE_LOG(LogTemp, Display, TEXT("HeistShots: people driver body %s"), *V->NpcBody.ToString());
		}
	})
	.Wait(0.4f).Shot(TEXT("HeistPeople_10_Driver"))
	.Do([PC]() { if (PC()) { PC()->DevInteract(); } })
	.Wait(1.0f)
	.Do([PC]() { if (PC()) { PC()->DevInteract(); } })
	.Wait(0.25f).Shot(TEXT("HeistPeople_11_PulledOut_a"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_11_PulledOut_b"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_11_PulledOut_c"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_11_PulledOut_d"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_11_PulledOut_e"))
	.Wait(1.5f)
	.Do([PC]() { if (PC()) { PC()->DevInteract(); } })
	.Wait(0.2f).Shot(TEXT("HeistPeople_12_GetIn_a"))
	.Wait(0.25f).Shot(TEXT("HeistPeople_12_GetIn_b"))
	.Wait(0.25f).Shot(TEXT("HeistPeople_12_GetIn_c"))
	.Wait(0.25f).Shot(TEXT("HeistPeople_12_GetIn_d"))
	.Wait(0.25f).Shot(TEXT("HeistPeople_12_GetIn_e"))
	.WaitUntil([PC]() { return PC() && PC()->GetDrivenVehicle() != nullptr; }, 6.f)
	.Wait(1.0f).Shot(TEXT("HeistPeople_13_Seated"))
	.Do([PC]() { if (PC()) { PC()->DevClearDriveInput(); UE_LOG(LogTemp, Display, TEXT("HeistShots: people exit started=%d"), PC()->ExitVehicle()); } })
	.Wait(0.05f)
	.Do(UseCam(true))
	.Do([Car, CamAt]()
	{
		if (AHeistVehicle* V = Car->Get())
		{
			const FTransform Stand = V->GetDoorStandTransform();
			const FVector Out = V->GetDoorOutward();
			const FVector Fwd = V->GetActorForwardVector();
			CamAt(Stand.GetLocation() + Out * 330.f - Fwd * 300.f + FVector(0, 0, 140.f), Stand.GetLocation() - Out * 70.f + Fwd * 20.f + FVector(0, 0, 85.f), 60.f);
		}
	})
	.Wait(0.4f).Shot(TEXT("HeistPeople_14_GetOut_a"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_14_GetOut_b"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_14_GetOut_c"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_14_GetOut_d"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_14_GetOut_e"))
	.Wait(0.2f).Shot(TEXT("HeistPeople_14_GetOut_f"))
	.Wait(1.0f)
	.Do([Char, PC]()
	{
		const AHeistPlayerCharacter* C = Char();
		UE_LOG(LogTemp, Display, TEXT("HeistShots: people on foot after exit=%d walking=%d"), C && !C->IsInVehicle() && PC() && PC()->GetPawn() == C, C && C->GetCharacterMovement()->IsMovingOnGround());
	})
	.Shot(TEXT("HeistPeople_15_OnFoot"))
	.Do([Car]() { if (Car->IsValid()) { Car->Get()->Destroy(); } });

	}

	// ---------------------------------------------------------------- swimming, from the side
	// The bay surface is opaque; hide it for these shots so the whole body shows.
	auto WaterVisible = [this](bool bVisible)
	{
		return [this, bVisible]()
		{
			for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
			{
				const UStaticMesh* M = It->GetStaticMeshComponent() ? It->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
				if (M && M->GetName().Contains(TEXT("Water"))) { It->SetActorHiddenInGame(!bVisible); }
			}
		};
	};
	const FVector Water = CityToWorld(-640.0, 62.0, -0.4);
	auto Follow = [Char, CamAt](float Side, float Height, float Back)
	{
		return [Char, CamAt, Side, Height, Back]()
		{
			if (const AHeistPlayerCharacter* C = Char())
			{
				const FVector L = C->GetActorLocation();
				const FVector F = C->GetActorForwardVector().GetSafeNormal2D();
				const FVector R = FVector::CrossProduct(FVector::UpVector, F);
				CamAt(L + R * Side - F * Back + FVector(0, 0, Height), L + F * 40.f, 55.f);
			}
		};
	};
	Seq->Do(UseCam(false))
	.Do([Char, PC, Water]()
	{
		if (AHeistPlayerCharacter* C = Char()) { C->TeleportTo(Water, FRotator(0.f, 180.f, 0.f)); }
		if (PC()) { PC()->SetControlRotation(FRotator(-15.f, 180.f, 0.f)); }
	})
	.Wait(0.5f).WaitUntil(Streamed, 30.f).Wait(1.5f)
	.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector(-1, 0, 0)); } })
	.Wait(2.0f)
	.Do([Char]() { if (const AHeistPlayerCharacter* C = Char()) { UE_LOG(LogTemp, Display, TEXT("HeistShots: people swim in water=%d swimming=%d speed %.0f"), C->IsInWaterNow(), C->GetCharacterMovement()->IsSwimming(), C->GetVelocity().Size2D()); } })
	.Shot(TEXT("HeistPeople_16_Swim_Behind"))
	.Do(UseCam(true));
	static const TCHAR* SwimSide[] = { TEXT("HeistPeople_17_Swim_Side_a"), TEXT("HeistPeople_17_Swim_Side_b"), TEXT("HeistPeople_17_Swim_Side_c"), TEXT("HeistPeople_17_Swim_Side_d"), TEXT("HeistPeople_17_Swim_Side_e"), TEXT("HeistPeople_17_Swim_Side_f") };
	auto SwimLog = [Char]()
	{
		if (const AHeistPlayerCharacter* C = Char())
		{
			const UAnimInstance* A = C->GetMesh()->GetAnimInstance();
			const UAnimMontage* M = A ? A->GetCurrentActiveMontage() : nullptr;
			UE_LOG(LogTemp, Display, TEXT("HeistShots: people swim frame z %.0f speed %.0f mode %d climbing %d montage %s pos %.2f"), C->GetActorLocation().Z, C->GetVelocity().Size2D(),
				(int32)C->GetCharacterMovement()->MovementMode.GetValue(), C->IsClimbingOut(), M ? *M->GetName() : TEXT("-"), M && A ? A->Montage_GetPosition(M) : -1.f);
		}
	};
	Seq->Do(WaterVisible(false));
	for (const TCHAR* N : SwimSide) { Seq->Repeat(0.27f, Follow(330.f, 60.f, 0.f)).Do(SwimLog).Shot(N); }
	Seq->Repeat(0.3f, Follow(120.f, 260.f, 260.f)).Shot(TEXT("HeistPeople_18_Swim_Above"))
	.Do([Char]() { if (AHeistPlayerCharacter* C = Char()) { C->SetDevMoveInput(FVector::ZeroVector); } })
	.Repeat(2.5f, Follow(300.f, 70.f, -60.f)).Shot(TEXT("HeistPeople_19_Tread_a"))
	.Repeat(0.5f, Follow(300.f, 70.f, -60.f)).Shot(TEXT("HeistPeople_19_Tread_b"))
	.Do(WaterVisible(true))
	.Do(UseCam(false))
	.Do([Cam]() { if (Cam->IsValid()) { Cam->Get()->Destroy(); } });
}

#endif
