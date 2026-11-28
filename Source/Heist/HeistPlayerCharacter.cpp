#include "HeistPlayerCharacter.h"
#include "HeistPeople.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/SpringArmComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"
#include "HeistWater.h"
#include "HeistVehicles.h"
#include "HeistPlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AHeistPlayerCharacter::AHeistPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);

	// Camera turns with the mouse; the body turns toward the direction of travel.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = JogSpeed;
	Move->MaxWalkSpeedCrouched = CrouchSpeed;
	Move->SetCrouchedHalfHeight(60.f);           // 1.2 m crouched capsule (standing 1.8 m)
	Move->MaxSwimSpeed = SwimSpeed;
	Move->BrakingDecelerationSwimming = 250.f;
	Move->Buoyancy = 1.0f;
	Move->GetNavAgentPropertiesRef().bCanSwim = true;
	Move->MinAnalogWalkSpeed = 20.f;
	// Real-world-ish numbers: ~80 kg, 1 g, a 0.45 m standing jump.
	Move->Mass = 80.f;
	Move->GravityScale = 1.f;
	Move->JumpZVelocity = 420.f;
	Move->AirControl = 0.25f;
	Move->MaxAcceleration = 1500.f;
	Move->BrakingDecelerationWalking = 1600.f;
	Move->GroundFriction = 8.f;
	Move->BrakingDecelerationFalling = 200.f;
	Move->MaxStepHeight = 40.f;
	Move->SetWalkableFloorAngle(46.f);
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->bCanWalkOffLedgesWhenCrouching = false;
	// Props are pushed by PushProp() (a human-strength shove that never moves them faster than Eli
	// walks). The engine's own push was what launched light props: with "scaled to mass" its force
	// factor is an acceleration, and 60000 cm/s^2 is about 60 g.
	Move->bEnablePhysicsInteraction = false;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = DefaultArmLength;
	CameraBoom->SocketOffset = FVector(0.f, 48.f, 62.f); // over the right shoulder
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.f;
	CameraBoom->ProbeSize = 14.f; // keeps the camera out of walls in tight interiors

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
	Camera->FieldOfView = 80.f;

	// Epic's free UE5 mannequin (copied from the engine templates) until the cast models exist.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> AnimFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (MeshFinder.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MeshFinder.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	}
	if (AnimFinder.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(AnimFinder.Class);
	}
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AHeistPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	// Water is found by AHeistWaterBody boxes, not brush volumes: this character sets its own
	// physics volume (a water volume while swimming, the world's default otherwise).
	GetCapsuleComponent()->SetShouldUpdatePhysicsVolume(false);
	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	WaterVolume = GetWorld()->SpawnActor<APhysicsVolume>(APhysicsVolume::StaticClass(), FTransform::Identity, P);
	if (WaterVolume)
	{
		WaterVolume->bWaterVolume = true;
		WaterVolume->FluidFriction = 0.5f;
		WaterVolume->TerminalVelocity = 400.f;
		WaterVolume->Priority = 10;
	}
	static const TCHAR* AnimPaths[] = {
		TEXT("/Game/Characters/Mannequins/Anims/Heist/A_Heist_CrouchIdle.A_Heist_CrouchIdle"),
		TEXT("/Game/Characters/Mannequins/Anims/Heist/A_Heist_CrouchWalk.A_Heist_CrouchWalk"),
		TEXT("/Game/Characters/Mannequins/Anims/Heist/A_Heist_SwimTread.A_Heist_SwimTread"),
		TEXT("/Game/Characters/Mannequins/Anims/Heist/A_Heist_SwimForward.A_Heist_SwimForward") };
	for (const TCHAR* Path : AnimPaths) { BodyAnims.Add(LoadObject<UAnimSequence>(nullptr, Path)); }
	// Eli's own body; the dark mannequin only if the people have not been imported.
	const bool bPerson = HeistPeople::Apply(GetMesh(), HeistPeople::CastBody(TEXT("Eli")));
	if (bPerson)
	{
		GetMesh()->bEnableUpdateRateOptimizations = false;   // always close to the camera
		GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		HeistPeople::AttachMetaHuman(GetMesh(), TEXT("Eli"));   // close-up face and body when built
	}
	for (int32 i = 0; !bPerson && i < GetMesh()->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = GetMesh()->CreateAndSetMaterialInstanceDynamic(i))
		{
			MID->SetVectorParameterValue(TEXT("Paint Tint"), FLinearColor(0.035f, 0.045f, 0.06f));
			MID->SetVectorParameterValue(TEXT("LogoTint"), FLinearColor(0.02f, 0.02f, 0.025f));
		}
	}
}

void AHeistPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (bAdminFlying) { UpdateAdminFlight(DeltaSeconds); return; }
	if (VehicleMove != EVehicleMove::None) { UpdateVehicleMove(DeltaSeconds); return; }
	if (ReachLockTime > 0.f)
	{
		ReachLockTime -= DeltaSeconds;
		if (ReachLockTime <= 0.f && bMovementLocked) { SetMovementLocked(false); }
	}
	const float Target = bIsCrouched ? CrouchSpeed : (bWantsSprint ? SprintSpeed : JogSpeed);
	// Ease between gaits instead of snapping the speed cap.
	Move->MaxWalkSpeed = FMath::FInterpTo(Move->MaxWalkSpeed, Target, DeltaSeconds, 6.f);
	Move->MaxSwimSpeed = FMath::FInterpTo(Move->MaxSwimSpeed, bWantsSprint ? SwimSprintSpeed : SwimSpeed, DeltaSeconds, 3.f);

	if (!DevMoveInput.IsNearlyZero()) { AddMovementInput(DevMoveInput); }
	UpdateWater(DeltaSeconds);

	// Camera: a little closer when crouched; above the surface when swimming; the crouch snap of
	// the capsule is hidden by an offset that eases back to zero.
	CameraCrouchOffset = FMath::FInterpTo(CameraCrouchOffset, 0.f, DeltaSeconds, 9.f);
	const float SwimLift = bInWater ? 35.f : 0.f;
	CameraBoom->TargetOffset.Z = FMath::FInterpTo(CameraBoom->TargetOffset.Z - CameraCrouchOffset, SwimLift, DeltaSeconds, 4.f) + CameraCrouchOffset;
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, bIsCrouched ? DefaultArmLength * 0.8f : DefaultArmLength, DeltaSeconds, 5.f);
	UpdateBodyAnimation();
}

// ------------------------------------------------------------------ admin mode

bool AHeistPlayerCharacter::SetAdminFlying(bool bOn)
{
	if (bOn == bAdminFlying) { return true; }
	if (IsInVehicle()) { return false; }
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (bOn)
	{
		if (bClimbing) { return false; }
		if (bIsCrouched) { UnCrouch(); }
		AdminTakeOff = GetActorLocation();
		bAdminFlying = true;
		bInWater = false;
		GetCapsuleComponent()->SetPhysicsVolume(GetWorld()->GetDefaultPhysicsVolume(), true);
		PlayBodyAnim(EBodyAnim::None);
		// No collision at all: through walls, floors and the swim limit.
		SetActorEnableCollision(false);
		Move->bCheatFlying = true;
		Move->SetMovementMode(MOVE_Flying);
		Move->Velocity = FVector::ZeroVector;
		CameraBoom->bDoCollisionTest = false;
		CameraBoom->bEnableCameraLag = false;
		// A free camera: the body would only float in a running pose.
		GetMesh()->SetVisibility(false, true);
		return true;
	}

	FVector Land; bool bWater = false;
	if (!FindLandingSpot(Land, bWater)) { return false; }
	bAdminFlying = false;
	AdminVertical = 0.f;
	SetActorEnableCollision(true);
	Move->bCheatFlying = false;
	Move->Velocity = FVector::ZeroVector;
	Move->MaxFlySpeed = 600.f;
	Move->MaxAcceleration = 1500.f;
	Move->BrakingDecelerationFlying = 0.f;
	SetActorLocation(Land, false, nullptr, ETeleportType::TeleportPhysics);
	Move->SetMovementMode(MOVE_Falling);   // settles onto the floor (or into the water) next frame
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->bEnableCameraLag = true;
	GetMesh()->SetVisibility(true, true);
	if (AController* C = GetController())
	{
		FRotator View = C->GetControlRotation();
		View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch), -30.f, 10.f);
		C->SetControlRotation(View);
	}
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	return true;
}

void AHeistPlayerCharacter::AdjustAdminSpeed(float Steps)
{
	AdminSpeed = FMath::Clamp(AdminSpeed * FMath::Pow(1.25f, Steps), AdminMinSpeed, AdminMaxSpeed);
}

void AHeistPlayerCharacter::UpdateAdminFlight(float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const float Speed = AdminSpeed * (bWantsSprint ? 4.f : 1.f);
	Move->MaxFlySpeed = Speed;
	// Starts and stops quickly at any speed (about a fifth of a second to full speed).
	Move->MaxAcceleration = Speed * 5.f;
	Move->BrakingDecelerationFlying = Speed * 6.f;
	if (!FMath::IsNearlyZero(AdminVertical)) { AddMovementInput(FVector::UpVector, AdminVertical); }
	if (!DevMoveInput.IsNearlyZero()) { AddMovementInput(DevMoveInput); }
	AdminVertical = 0.f;
	CameraCrouchOffset = 0.f;
	CameraBoom->TargetOffset.Z = FMath::FInterpTo(CameraBoom->TargetOffset.Z, 0.f, DeltaSeconds, 6.f);
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, 120.f, DeltaSeconds, 5.f);
	// Face where the camera looks, so the view never swings around the hidden body.
	if (const AController* C = GetController()) { SetActorRotation(FRotator(0.f, C->GetControlRotation().Yaw, 0.f)); }
}

bool AHeistPlayerCharacter::FindLandingSpot(FVector& OutLocation, bool& bOutWater) const
{
	// Straight down from here: the first floor below (roofs count), or the water surface if the bay
	// comes first. A spot where the standing capsule does not fit is moved to the nearest free one.
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	const float HH = Cap->GetUnscaledCapsuleHalfHeight();
	const FVector From = GetActorLocation();
	FCollisionQueryParams Q(TEXT("HeistAdminLand"), false, this);
	FHitResult Hit;
	const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, From, From - FVector(0.f, 0.f, 300000.f), ECC_Visibility, Q);
	float Surface = 0.f;
	// Without ground (open bay whose floor has not streamed) probe just under the bay surface (-1.2 m).
	const FVector Probe = bGround ? Hit.ImpactPoint + FVector(0.f, 0.f, HH) : FVector(From.X, From.Y, -200.f);
	if (AHeistWaterBody::FindWaterAt(GetWorld(), Probe, Surface) && Surface > (bGround ? Hit.ImpactPoint.Z : -BIG_NUMBER) && Surface < From.Z + HH)
	{
		OutLocation = FVector(From.X, From.Y, Surface - 40.f);
		bOutWater = true;
		return true;
	}
	if (!bGround) { return false; }
	FVector Spot = Hit.ImpactPoint + FVector(0.f, 0.f, HH + 4.f);
	FRotator Rot = GetActorRotation();
	if (!GetWorld()->FindTeleportSpot(this, Spot, Rot)) { return false; }
	OutLocation = Spot;
	bOutWater = false;
	return true;
}

FVector AHeistPlayerCharacter::GetAdminLandingPoint(bool* bOutFound) const
{
	FVector Land; bool bWater = false;
	const bool bFound = FindLandingSpot(Land, bWater);
	if (bOutFound) { *bOutFound = bFound; }
	return bFound ? Land : AdminTakeOff;
}

// ------------------------------------------------------------------ vehicles

void AHeistPlayerCharacter::PlaceMeshAt(const FTransform& MeshWorld)
{
	SetActorTransform(GetMesh()->GetRelativeTransform().Inverse() * MeshWorld, false, nullptr, ETeleportType::TeleportPhysics);
}

void AHeistPlayerCharacter::SetVehicleCollision(bool bInVehicle)
{
	// In or climbing into a car the capsule must not fight the car's own collision box, the body must
	// not stop the car's camera arm, and Eli's own camera arm must not be pushed into the cabin.
	GetCapsuleComponent()->SetCollisionEnabled(bInVehicle ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	GetMesh()->SetCollisionEnabled(bInVehicle ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	CameraBoom->bDoCollisionTest = !bInVehicle;
}

void AHeistPlayerCharacter::PlayReach(const FVector& Target)
{
	if (IsInVehicle() || bAdminFlying) { return; }
	FVector Dir = Target - GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.IsNearlyZero()) { SetActorRotation(Dir.Rotation()); }
	if (bIsCrouched) { UnCrouch(); }
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		if (UAnimSequence* Clip = HeistVehicles::Anim(TEXT("A_Heist_ReachDoor"))) { Anim->PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), 0.12f, 0.2f, 1.f); }
	}
	BodyAnim = EBodyAnim::None;
	// Stand still for the reach so the feet do not slide under the arm.
	SetMovementLocked(true);
	ReachLockTime = 0.55f;
}

void AHeistPlayerCharacter::BeginEnterVehicle(AHeistVehicle* V)
{
	if (!V || IsInVehicle() || bAdminFlying || bInWater) { return; }
	if (bIsCrouched) { UnCrouch(); }
	Vehicle = V;
	VehicleMove = EVehicleMove::Approach;
	VehicleMoveTime = 0.f;
	ApproachFrom = GetActorTransform();
	SetMovementLocked(true);
	SetVehicleCollision(true);
	V->SetDoorTarget(V->DriverDoor(), 1.f);
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		if (UAnimSequence* Clip = HeistVehicles::Anim(TEXT("A_Heist_ReachDoor"))) { Anim->PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), 0.12f, 0.15f, 1.f); }
	}
	BodyAnim = EBodyAnim::None;
}

bool AHeistPlayerCharacter::CanExitVehicle() const
{
	const AHeistVehicle* V = Vehicle.Get();
	if (!V || VehicleMove != EVehicleMove::Seated) { return false; }
	const FTransform Stand = V->GetDoorStandTransform();
	const float HH = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Q(TEXT("HeistExitRoom"), false, this);
	Q.AddIgnoredActor(V);
	return !GetWorld()->OverlapBlockingTestByChannel(Stand.GetLocation() + FVector(0.f, 0.f, HH + 6.f), FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.9f, HH - 4.f), Q);
}

bool AHeistPlayerCharacter::BeginExitVehicle()
{
	AHeistVehicle* V = Vehicle.Get();
	if (!V || VehicleMove != EVehicleMove::Seated) { return false; }
	VehicleMove = EVehicleMove::Exiting;
	VehicleMoveTime = 0.f;
	bExitClipStarted = false;
	V->SetDoorTarget(V->DriverDoor(), 1.f);
	return true;
}

void AHeistPlayerCharacter::UpdateVehicleMove(float Dt)
{
	AHeistVehicle* V = Vehicle.Get();
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (!V)
	{
		// The car went away (streamed out): stand up where we are.
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		VehicleMove = EVehicleMove::None;
		SetVehicleCollision(false);
		SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
		SetMovementLocked(false);
		return;
	}
	VehicleMoveTime += Dt;
	const float Approach = 0.45f;
	switch (VehicleMove)
	{
	case EVehicleMove::Approach:
	{
		// Step to the door, turned to face the car's front (the get-in clip starts from there).
		const float T = FMath::Clamp(VehicleMoveTime / Approach, 0.f, 1.f);
		const float E = T * T * (3.f - 2.f * T);
		const FTransform Start = V->GetDoorStandMeshTransform();
		const FTransform To = GetMesh()->GetRelativeTransform().Inverse() * Start;
		const FVector L = FMath::Lerp(ApproachFrom.GetLocation(), To.GetLocation(), E);
		const FQuat R = FQuat::Slerp(ApproachFrom.GetRotation(), To.GetRotation(), E);
		SetActorLocationAndRotation(L, R, false, nullptr, ETeleportType::TeleportPhysics);
		if (T >= 1.f && V->GetDoorOpen(V->DriverDoor()) > 0.6f)
		{
			VehicleMove = EVehicleMove::Entering;
			VehicleMoveTime = 0.f;
			AttachToComponent(V->Visual, FAttachmentTransformRules::KeepWorldTransform);
			if (Anim)
			{
				if (UAnimSequence* Clip = HeistVehicles::Anim(HeistVehicles::EnterClip(V->GetSpec() && V->GetSpec()->IsLow())))
				{
					// No blend in: the mesh origin jumps to the seat as the clip starts (standing at the door).
					Anim->PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), 0.0f, 0.0f, Clip->GetPlayLength() / HeistVehicles::ExitSeconds);
				}
			}
		}
		break;
	}
	case EVehicleMove::Entering:
	{
		const float T = VehicleMoveTime / HeistVehicles::ExitSeconds;
		PlaceMeshAt(V->GetExitPathMeshTransform(1.f - FMath::Min(T, 1.f)));
		if (T >= 1.f)
		{
			VehicleMove = EVehicleMove::Seated;
			VehicleMoveTime = 0.f;
			PlaceMeshAt(V->GetSeatedMeshTransform());
			if (Anim)
			{
				const FHeistVehicleSpec* S = V->GetSpec();
				if (UAnimSequence* Clip = HeistVehicles::Anim(S && S->IsLow() ? TEXT("A_Heist_SitLow") : TEXT("A_Heist_SitDrive")))
				{
					Anim->PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), 0.2f, 0.2f, 1.f, 100000);
				}
			}
			if (AHeistPlayerController* PC = Cast<AHeistPlayerController>(GetController())) { PC->FinishEnterVehicle(V); }
		}
		break;
	}
	case EVehicleMove::Seated:
		break;     // carried by the car (attached)
	case EVehicleMove::Exiting:
	{
		// Door first, then the get-out clip along the path, then back on foot beside the car.
		const float DoorWait = 0.3f;
		if (VehicleMoveTime < DoorWait) { break; }
		const float T = (VehicleMoveTime - DoorWait) / HeistVehicles::ExitSeconds;
		if (!bExitClipStarted && Anim)
		{
			bExitClipStarted = true;
			if (UAnimSequence* Clip = HeistVehicles::Anim(HeistVehicles::ExitClip(V->GetSpec() && V->GetSpec()->IsLow())))
			{
				Anim->PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), 0.15f, 0.25f, Clip->GetPlayLength() / HeistVehicles::ExitSeconds);
			}
		}
		if (T < 1.f)
		{
			PlaceMeshAt(V->GetExitPathMeshTransform(T));
			break;
		}
		const FTransform Stand = V->GetDoorStandTransform();
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		SetActorLocationAndRotation(Stand.GetLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f), FRotator(0.f, Stand.Rotator().Yaw, 0.f),
			false, nullptr, ETeleportType::TeleportPhysics);
		SetVehicleCollision(false);
		VehicleMove = EVehicleMove::None;
		Vehicle = nullptr;
		SetMovementLocked(false);
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		V->SetDoorTarget(V->DriverDoor(), 0.f);
		UE_LOG(LogTemp, Display, TEXT("Heist: out of the %s"), V->GetSpec() ? *V->GetSpec()->DisplayName() : TEXT("car"));
		break;
	}
	default:
		break;
	}
}

void AHeistPlayerCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	CameraCrouchOffset += ScaledHalfHeightAdjust;   // the capsule just dropped; keep the camera where it was
	CameraBoom->TargetOffset.Z += ScaledHalfHeightAdjust;
}

void AHeistPlayerCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	CameraCrouchOffset -= ScaledHalfHeightAdjust;
	CameraBoom->TargetOffset.Z -= ScaledHalfHeightAdjust;
}

// ------------------------------------------------------------------ props

void AHeistPlayerCharacter::Jump()
{
	if (bMovementLocked || bClimbing || bAdminFlying || IsInVehicle()) { return; }
	if (!bInWater && !GetCharacterMovement()->IsFalling() && TryStartVault()) { return; }
	Super::Jump();
}

bool AHeistPlayerCharacter::TryStartVault()
{
	// A railing, fence or low wall right in front (top between knee and chest height), thin enough
	// to clear, with room to stand on the far side or a drop to fall into.
	FVector Fwd = GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (Fwd.IsNearlyZero()) { Fwd = GetActorForwardVector().GetSafeNormal2D(); }
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	const float R = Cap->GetScaledCapsuleRadius();
	const float HH = Cap->GetScaledCapsuleHalfHeight();
	const FVector Center = GetActorLocation();
	const float FeetZ = Center.Z - HH;
	FCollisionQueryParams Q(TEXT("HeistVault"), true, this);
	FHitResult Front;
	// A tall thin capsule from shin to chest height, so rails above or below the knee are found.
	const FVector Mid(Center.X, Center.Y, FeetZ + 75.f);
	if (!GetWorld()->SweepSingleByChannel(Front, Mid, Mid + Fwd * (R + 60.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeCapsule(6.f, 50.f), Q)) { return false; }
	// Find the top of the obstacle just behind its face (several probes: railings are thin).
	float TopZ = -BIG_NUMBER;
	for (const float In : { 1.5f, 4.f, 8.f, 14.f })
	{
		FHitResult Top;
		const FVector Over = Front.ImpactPoint + Fwd * In;
		if (GetWorld()->LineTraceSingleByChannel(Top, FVector(Over.X, Over.Y, FeetZ + 160.f), FVector(Over.X, Over.Y, FeetZ + 20.f), ECC_Visibility, Q))
		{
			TopZ = FMath::Max(TopZ, Top.ImpactPoint.Z);
		}
	}
	if (TopZ < FeetZ) { return false; }
	if (TopZ - FeetZ < 45.f || TopZ - FeetZ > 140.f) { return false; }
	// Thickness: the far side must drop away within 70 cm.
	FVector Beyond = FVector::ZeroVector;
	bool bFound = false;
	for (float D = 25.f; D <= 75.f; D += 10.f)
	{
		const FVector P = Front.ImpactPoint + Fwd * D;
		FHitResult Down;
		if (!GetWorld()->LineTraceSingleByChannel(Down, FVector(P.X, P.Y, TopZ + 5.f), FVector(P.X, P.Y, TopZ - 40.f), ECC_Visibility, Q))
		{
			Beyond = P + Fwd * (R + 8.f);
			bFound = true;
			break;
		}
	}
	if (!bFound) { return false; }
	const FVector OverTop(Front.ImpactPoint.X - Fwd.X * (R * 0.2f), Front.ImpactPoint.Y - Fwd.Y * (R * 0.2f), TopZ + HH + 12.f);
	const FVector Landing(Beyond.X, Beyond.Y, TopZ + HH + 4.f);
	FHitResult Blocked;
	if (GetWorld()->SweepSingleByChannel(Blocked, OverTop, Landing, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(R, HH), Q)) { return false; }

	bClimbing = true;
	bVaulting = true;
	ClimbTime = 0.f;
	ClimbStart = Center;
	ClimbLedge = OverTop;
	ClimbEnd = Landing;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
	SetActorRotation(Fwd.Rotation());
	return true;
}

void AHeistPlayerCharacter::MoveBlockedBy(const FHitResult& Impact)
{
	Super::MoveBlockedBy(Impact);
	PushProp(Impact);
}

void AHeistPlayerCharacter::PushProp(const FHitResult& Impact)
{
	UPrimitiveComponent* Prop = Impact.GetComponent();
	if (!Prop || !Prop->IsSimulatingPhysics(Impact.BoneName)) { return; }
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	FVector Dir = -Impact.ImpactNormal;
	Dir.Z = 0.f;
	if (!Dir.Normalize()) { return; }

	// How fast Eli is trying to go into the prop (his input, not his blocked velocity).
	const FVector Wish = Move->GetCurrentAcceleration().GetSafeNormal2D() * Move->GetMaxSpeed();
	const float WishSpeed = FMath::Min(FVector::DotProduct(Wish, Dir), JogSpeed) * 0.85f;
	const float PropSpeed = FVector::DotProduct(Prop->GetPhysicsLinearVelocity(Impact.BoneName), Dir);
	const float Needed = WishSpeed - PropSpeed;
	if (Needed <= 1.f) { return; }

	const uint64 Frame = GFrameCounter;
	if (Frame != PushFrame) { PushFrame = Frame; PushImpulseUsed = 0.f; }
	// A person's shove: PushForceNewtons over this frame (kg*cm/s), shared by every hit this frame.
	const float Budget = PushForceNewtons * 100.f * FMath::Max(GetWorld()->GetDeltaSeconds(), 1.f / 120.f) - PushImpulseUsed;
	const float Mass = FMath::Max(Prop->GetMass(), 1.f);
	const float Impulse = FMath::Min(Needed * Mass, Budget);
	if (Impulse <= 0.f) { return; }
	PushImpulseUsed += Impulse;
	// Push through the prop's centre of mass height so it slides instead of flipping.
	FVector At = Impact.ImpactPoint;
	At.Z = Prop->GetCenterOfMass(Impact.BoneName).Z;
	Prop->AddImpulseAtLocation(Dir * Impulse, At, Impact.BoneName);
}

// ------------------------------------------------------------------ water

void AHeistPlayerCharacter::UpdateWater(float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (bClimbing) { UpdateClimbOut(DeltaSeconds); return; }

	float Surface = 0.f;
	const FVector Center = GetActorLocation();
	const bool bWater = !bMovementLocked && AHeistWaterBody::FindWaterAt(GetWorld(), Center, Surface);
	if (bWater != bInWater)
	{
		bInWater = bWater;
		WaterSurfaceZ = Surface;
		if (bInWater && bIsCrouched) { UnCrouch(); }
		GetCapsuleComponent()->SetPhysicsVolume(bInWater && WaterVolume ? WaterVolume : GetWorld()->GetDefaultPhysicsVolume(), true);
		if (bInWater && !Move->IsSwimming()) { Move->SetMovementMode(MOVE_Swimming); }
	}
	if (!bInWater) { return; }
	WaterSurfaceZ = Surface;

	// Float with the head and shoulders out: hold the capsule centre just under the surface, so the
	// swimmer never sinks to the bottom or bobs out of the water.
	const float TargetZ = WaterSurfaceZ - 48.f;
	FVector V = Move->Velocity;
	V.Z = FMath::Clamp((TargetZ - Center.Z) * 3.f, -250.f, 120.f);
	Move->Velocity = V;

	if (Move->GetCurrentAcceleration().SizeSquared2D() > 1.f) { TryStartClimbOut(); }
}

bool AHeistPlayerCharacter::TryStartClimbOut()
{
	// Climb out onto a seawall, dock or deck in front when its top is within reach above the water.
	const FVector Fwd = GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (Fwd.IsNearlyZero()) { return false; }
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	const float R = Cap->GetScaledCapsuleRadius();
	const float HH = Cap->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Q(TEXT("HeistClimbOut"), false, this);
	const FVector Start = GetActorLocation();
	FHitResult Wall;
	if (!GetWorld()->LineTraceSingleByChannel(Wall, Start, Start + Fwd * (R + 45.f), ECC_Visibility, Q)) { return false; }
	// Look for a floor to stand on just past the wall (a railing may stand on its edge): the
	// first walkable spot within reach above the water where the capsule fits.
	float HighestTop = WaterSurfaceZ;
	FVector Land = FVector::ZeroVector;
	bool bFound = false;
	for (const float D : { 30.f, 55.f, 80.f, 110.f, 140.f })
	{
		const FVector Probe = Wall.ImpactPoint + Fwd * D;
		FHitResult Top;
		if (!GetWorld()->LineTraceSingleByChannel(Top, FVector(Probe.X, Probe.Y, WaterSurfaceZ + 260.f), FVector(Probe.X, Probe.Y, WaterSurfaceZ - 10.f), ECC_Visibility, Q)) { continue; }
		HighestTop = FMath::Max(HighestTop, Top.ImpactPoint.Z);
		if (Top.ImpactNormal.Z < 0.75f || Top.ImpactPoint.Z > WaterSurfaceZ + 190.f || Top.ImpactPoint.Z < WaterSurfaceZ + 5.f) { continue; }
		const FVector Candidate = Top.ImpactPoint + FVector(0.f, 0.f, HH + 2.f);
		FHitResult Blocked;
		if (GetWorld()->SweepSingleByChannel(Blocked, Candidate, Candidate + FVector(0, 0, 1.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(R, HH), Q)) { continue; }
		Land = Candidate;
		bFound = true;
		break;
	}
	if (!bFound) { return false; }

	bClimbing = true;
	ClimbTime = 0.f;
	ClimbStart = Start;
	// Lift straight up until the feet clear the highest thing on the way (a railing), then over.
	ClimbLedge = FVector(Start.X, Start.Y, FMath::Max(Land.Z + 10.f, HighestTop + HH + 12.f));
	ClimbEnd = Land;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
	SetActorRotation(Fwd.Rotation());
	return true;
}

void AHeistPlayerCharacter::UpdateClimbOut(float DeltaSeconds)
{
	// Two moves: hands on the ledge and lift, then over onto it (a vault is quicker than a climb-out).
	ClimbTime += DeltaSeconds;
	const float Lift = bVaulting ? 0.22f : 0.45f;
	const float Step = bVaulting ? 0.22f : 0.3f;
	const float LiftT = FMath::Clamp(ClimbTime / Lift, 0.f, 1.f);
	const float StepT = FMath::Clamp((ClimbTime - Lift) / Step, 0.f, 1.f);
	const FVector P = StepT <= 0.f ? FMath::Lerp(ClimbStart, ClimbLedge, FMath::InterpEaseInOut(0.f, 1.f, LiftT, 2.f))
		: FMath::Lerp(ClimbLedge, ClimbEnd, FMath::InterpEaseInOut(0.f, 1.f, StepT, 2.f));
	SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
	if (StepT >= 1.f)
	{
		bClimbing = false;
		bInWater = false;
		GetCapsuleComponent()->SetPhysicsVolume(GetWorld()->GetDefaultPhysicsVolume(), true);
		// After a vault gravity takes over: he lands on the ground or drops into the water.
		GetCharacterMovement()->SetMovementMode(bVaulting ? MOVE_Falling : MOVE_Walking);
		if (bVaulting) { GetCharacterMovement()->Velocity = GetActorForwardVector() * 150.f; }
		bVaulting = false;
	}
}

// ------------------------------------------------------------------ crouch and swim animation

void AHeistPlayerCharacter::UpdateBodyAnimation()
{
	const float Speed = GetVelocity().Size2D();
	EBodyAnim Want = EBodyAnim::None;
	if (bInWater && !bClimbing) { Want = Speed > 60.f ? EBodyAnim::SwimForward : EBodyAnim::SwimTread; }
	else if (bIsCrouched) { Want = Speed > 25.f ? EBodyAnim::CrouchWalk : EBodyAnim::CrouchIdle; }
	if (Want != BodyAnim) { PlayBodyAnim(Want); }
	// Match the crouch-walk and stroke rate to the actual speed.
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		if (UAnimMontage* M = Anim->GetCurrentActiveMontage())
		{
			const float Rate = BodyAnim == EBodyAnim::CrouchWalk ? FMath::Clamp(Speed / CrouchSpeed, 0.5f, 1.4f)
				: (BodyAnim == EBodyAnim::SwimForward ? FMath::Clamp(Speed / SwimSpeed, 0.6f, 1.5f) : 1.f);
			Anim->Montage_SetPlayRate(M, Rate);
		}
	}
}

void AHeistPlayerCharacter::PlayBodyAnim(EBodyAnim Anim)
{
	UAnimInstance* Inst = GetMesh()->GetAnimInstance();
	BodyAnim = Anim;
	if (!Inst) { return; }
	const int32 Index = static_cast<int32>(Anim) - 1;
	if (Index < 0 || !BodyAnims.IsValidIndex(Index) || !BodyAnims[Index])
	{
		Inst->StopSlotAnimation(0.25f, TEXT("DefaultSlot"));
		return;
	}
	Inst->PlaySlotAnimationAsDynamicMontage(BodyAnims[Index], TEXT("DefaultSlot"), 0.25f, 0.25f, 1.f, 100000);
}

void AHeistPlayerCharacter::ToggleCrouch()
{
	// UnCrouch only stands up when there is head room (the movement component checks the full
	// capsule); otherwise Eli stays down and stands as soon as he is clear.
	if (bAdminFlying || IsInVehicle()) { return; }
	if (bIsCrouched) { UnCrouch(); }
	else if (!GetCharacterMovement()->IsFalling() && !bInWater) { Crouch(); }
}

void AHeistPlayerCharacter::SetFieldOfView(float Fov)
{
	Camera->FieldOfView = FMath::Clamp(Fov, 60.f, 110.f);
}

void AHeistPlayerCharacter::SetMovementLocked(bool bLocked)
{
	bMovementLocked = bLocked;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (bLocked)
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}
	else if (Move->MovementMode == MOVE_None)
	{
		Move->SetMovementMode(bAdminFlying ? MOVE_Flying : MOVE_Walking);
	}
}

void AHeistPlayerCharacter::FaceTowards(const FVector& Point)
{
	FVector Dir = Point - GetActorLocation();
	Dir.Z = 0.f;
	if (Dir.IsNearlyZero()) { return; }
	SetActorRotation(Dir.Rotation());
	if (AController* C = GetController())
	{
		FRotator View = C->GetControlRotation();
		View.Yaw = Dir.Rotation().Yaw - 18.f; // over the shoulder, looking past Eli at the speaker
		View.Pitch = -8.f;
		C->SetControlRotation(View);
	}
}
