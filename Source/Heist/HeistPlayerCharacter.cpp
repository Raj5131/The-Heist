#include "HeistPlayerCharacter.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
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
	// Push simulated props by mass, not with a fixed shove.
	Move->bEnablePhysicsInteraction = true;
	Move->bPushForceUsingZOffset = false;
	Move->bPushForceScaledToMass = true;
	Move->PushForceFactor = 60000.f;
	Move->InitialPushForceFactor = 200.f;
	Move->StandingDownwardForceScale = 1.f;
	Move->bTouchForceScaledToMass = true;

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
	// Stand-in mannequin: dark charcoal so Eli never reads the same as Rosa.
	for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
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
	const float Target = bIsCrouched ? CrouchSpeed : (bWantsSprint ? SprintSpeed : JogSpeed);
	// Ease between gaits instead of snapping the speed cap.
	Move->MaxWalkSpeed = FMath::FInterpTo(Move->MaxWalkSpeed, Target, DeltaSeconds, 6.f);
	// Pull the camera in a little indoors when crouched.
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, bIsCrouched ? DefaultArmLength * 0.8f : DefaultArmLength, DeltaSeconds, 5.f);
}

void AHeistPlayerCharacter::ToggleCrouch()
{
	if (bIsCrouched) { UnCrouch(); }
	else if (!GetCharacterMovement()->IsFalling()) { Crouch(); }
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
		Move->SetMovementMode(MOVE_Walking);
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
