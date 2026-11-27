#include "HeistCivilian.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeistPeople.h"
#include "HeistVehicles.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AHeistCivilian::AHeistCivilian(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 600.f, 0.f);
	Move->MaxWalkSpeed = 520.f;
	Move->MaxAcceleration = 1400.f;
	Move->bEnablePhysicsInteraction = false;
	Move->bRunPhysicsWithNoController = true;     // no AI controller needed to run away
	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::Disabled;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> AnimFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (MeshFinder.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MeshFinder.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	}
	if (AnimFinder.Succeeded()) { GetMesh()->SetAnimInstanceClass(AnimFinder.Class); }
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AHeistCivilian::SetTint(const FLinearColor& Tint)
{
	for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = GetMesh()->CreateAndSetMaterialInstanceDynamic(i)) { MID->SetVectorParameterValue(TEXT("Paint Tint"), Tint); }
	}
}

bool AHeistCivilian::SetBody(FName PersonId)
{
	if (!HeistPeople::Apply(GetMesh(), PersonId)) { return false; }
	HeistPeople::ConfigureComponent(GetMesh(), false);
	return true;
}

void AHeistCivilian::PlaceMeshAt(const FTransform& MeshWorld)
{
	SetActorTransform(GetMesh()->GetRelativeTransform().Inverse() * MeshWorld, false, nullptr, ETeleportType::TeleportPhysics);
}

void AHeistCivilian::BeginExitVehicle(AHeistVehicle* Vehicle, AActor* InThreat)
{
	FromVehicle = Vehicle;
	Threat = InThreat;
	State = EState::Exiting;
	StateTime = 0.f;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	if (Vehicle) { PlaceMeshAt(Vehicle->GetExitPathMeshTransform(0.f)); }
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		if (UAnimSequence* Clip = HeistVehicles::Anim(HeistVehicles::ExitClip(Vehicle && Vehicle->GetSpec() && Vehicle->GetSpec()->IsLow())))
		{
			Anim->PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), 0.0f, 0.2f, Clip->GetPlayLength() / HeistVehicles::ExitSeconds);
		}
	}
}

void AHeistCivilian::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTime += DeltaSeconds;
	LifeTime += DeltaSeconds;
	if (State == EState::Exiting)
	{
		AHeistVehicle* V = FromVehicle.Get();
		const float T = StateTime / HeistVehicles::ExitSeconds;
		if (V && T < 1.f)
		{
			PlaceMeshAt(V->GetExitPathMeshTransform(T));
			return;
		}
		// Out and standing: hand over to the character's own movement and run.
		if (V)
		{
			const FTransform Stand = V->GetDoorStandTransform();
			SetActorLocationAndRotation(Stand.GetLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f), FRotator(0.f, Stand.Rotator().Yaw, 0.f));
			// Out from the door and along the car, whichever way leads away from the thief.
			const FVector Out = Stand.GetRotation().GetForwardVector().GetSafeNormal2D();
			FVector Along = V->GetActorForwardVector().GetSafeNormal2D();
			if (Threat.IsValid() && FVector::DotProduct(Along, Threat->GetActorLocation() - Stand.GetLocation()) > 0.f) { Along = -Along; }
			FleeDir = (Along * 1.0f + Out * 0.45f).GetSafeNormal2D();
			V->SetDoorTarget(V->DriverDoor(), 1.f);
		}
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		State = EState::Fleeing;
		StateTime = 0.f;
		UE_LOG(LogTemp, Display, TEXT("Heist: civilian out of the car, running"));
		return;
	}
	if (State == EState::Fleeing || State == EState::Calm) { UpdateFlee(DeltaSeconds); }
}

void AHeistCivilian::UpdateFlee(float Dt)
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Me = GetActorLocation();
	if (State == EState::Fleeing)
	{
		// Away from the thief, but keep the first direction for a moment (out from the car).
		if (Threat.IsValid() && StateTime > 0.8f)
		{
			const FVector Away = (Me - Threat->GetActorLocation()).GetSafeNormal2D();
			if (!Away.IsNearlyZero()) { FleeDir = (FleeDir * 0.95f + Away * 0.05f).GetSafeNormal2D(); }
		}
		if (StateTime > 9.f)
		{
			State = EState::Calm;
			GetCharacterMovement()->MaxWalkSpeed = 140.f;
		}
	}
	// Steer around walls, cars and poles: probe ahead and turn toward the freer side.
	FCollisionQueryParams Q(TEXT("HeistFlee"), false, this);
	FHitResult Hit;
	const FVector Ahead = Me + FleeDir * 120.f;
	if (GetWorld()->SweepSingleByChannel(Hit, Me, Ahead, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.f), Q))
	{
		const FVector L = FleeDir.RotateAngleAxis(-55.f, FVector::UpVector);
		const FVector R = FleeDir.RotateAngleAxis(55.f, FVector::UpVector);
		FHitResult HL, HR;
		const bool bL = GetWorld()->SweepSingleByChannel(HL, Me, Me + L * 200.f, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.f), Q);
		const bool bR = GetWorld()->SweepSingleByChannel(HR, Me, Me + R * 200.f, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.f), Q);
		const float FreeL = bL ? HL.Distance : 200.f, FreeR = bR ? HR.Distance : 200.f;
		FleeDir = (FreeL >= FreeR ? L : R);
	}
	AddMovementInput(FleeDir, 1.f);
	// Gone once far away and out of sight (or after a minute either way).
	const float Dist = Player ? FVector::Dist(Me, Player->GetActorLocation()) : 0.f;
	if ((Dist > 6000.f && !WasRecentlyRendered(2.f)) || Dist > 15000.f || LifeTime > 60.f) { Destroy(); }
}
