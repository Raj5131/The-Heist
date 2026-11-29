#include "HeistWorldActors.h"
#include "HeistPeople.h"

#include "Animation/AnimInstance.h"
#include "Components/BoxComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeistInteractionSubsystem.h"
#include "HeistPlayerController.h"
#include "HeistStorySubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "HeistWorld"

namespace
{
	UHeistStorySubsystem* StoryOf(const UObject* Context)
	{
		const UWorld* World = Context ? Context->GetWorld() : nullptr;
		const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UHeistStorySubsystem>() : nullptr;
	}
}

// ---------------------------------------------------------------- NPC

AHeistNPC::AHeistNPC(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);
	// NPCs hold their spot; they are not pushed around by the player.
	GetCharacterMovement()->GravityScale = 1.f;
	GetCharacterMovement()->bEnablePhysicsInteraction = false;
	GetCharacterMovement()->Mass = 70.f;
	DisplayName = LOCTEXT("Rosa", "Rosa Quintero");

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> AnimFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (MeshFinder.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MeshFinder.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	}
	if (AnimFinder.Succeeded()) { GetMesh()->SetAnimInstanceClass(AnimFinder.Class); }
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	AutoPossessAI = EAutoPossessAI::Disabled;
}

void AHeistNPC::BeginPlay()
{
	Super::BeginPlay();
	bool bPerson = false;
	if (USkeletalMesh* Mesh = BodyMesh.LoadSynchronous()) { GetMesh()->SetSkeletalMesh(Mesh); }
	else if (HeistPeople::Apply(GetMesh(), HeistPeople::CastBody(NpcId)))
	{
		bPerson = true;
		HeistPeople::ConfigureComponent(GetMesh(), false);
		HeistPeople::AttachMetaHuman(GetMesh(), NpcId);
	}
	for (int32 i = 0; !bPerson && i < GetMesh()->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = GetMesh()->CreateAndSetMaterialInstanceDynamic(i))
		{
			MID->SetVectorParameterValue(TEXT("Paint Tint"), BodyTint);
			MID->SetVectorParameterValue(TEXT("LogoTint"), BodyTint * 0.5f);
		}
	}
	HomeRotation = TargetRotation = GetActorRotation();
	HomeLocation = GetActorLocation();
	// NPCs stand still until a mission walks one somewhere: no movement simulation to tick.
	GetCharacterMovement()->SetComponentTickEnabled(false);
	UHeistInteractionSubsystem::RegisterActor(this);
}

void AHeistNPC::EndPlay(const EEndPlayReason::Type Reason)
{
	UHeistInteractionSubsystem::UnregisterActor(this);
	Super::EndPlay(Reason);
}

void AHeistNPC::BeginRoute(const TArray<FVector>& Points, float Speed)
{
	Route = Points;
	RouteIndex = 0;
	bRouteDone = Points.Num() == 0;
	GlanceTime = 0.f;
	NextGlance = 9.f;
	StuckTime = 0.f;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->MaxWalkSpeed = Speed;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 360.f, 0.f);
	bUseControllerRotationYaw = false;
	Move->SetComponentTickEnabled(true);
	Move->SetMovementMode(MOVE_Walking);
}

void AHeistNPC::Vanish()
{
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetComponentTickEnabled(false);
	UHeistInteractionSubsystem::UnregisterActor(this);
}

void AHeistNPC::SetHome(const FVector& Location, const FRotator& Rotation)
{
	HomeLocation = Location;
	HomeRotation = TargetRotation = Rotation;
	if (!IsWalking()) { SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::ResetPhysics); }
}

void AHeistNPC::SetPresent(bool bPresent)
{
	if (bPresent == !IsHidden()) { return; }
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);
	if (bPresent) { UHeistInteractionSubsystem::RegisterActor(this); }
	else { UHeistInteractionSubsystem::UnregisterActor(this); }
}

void AHeistNPC::ResetRoute()
{
	if (IsHidden())
	{
		SetActorHiddenInGame(false);
		SetActorEnableCollision(true);
		UHeistInteractionSubsystem::RegisterActor(this);
	}
	Route.Reset();
	bRouteDone = false;
	GlanceTime = 0.f;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->SetComponentTickEnabled(false);
	SetActorLocationAndRotation(HomeLocation, HomeRotation, false, nullptr, ETeleportType::ResetPhysics);
}

void AHeistNPC::TickRoute(float Dt)
{
	if (!IsWalking()) { return; }
	UCharacterMovementComponent* Move = GetCharacterMovement();
	// A look over his shoulder: stop, turn round, hold it, carry on.
	if (GlanceTime > 0.f)
	{
		GlanceTime -= Dt;
		const FVector Back = -(FVector(Route[RouteIndex].X, Route[RouteIndex].Y, 0.f) - FVector(GetActorLocation().X, GetActorLocation().Y, 0.f));
		if (!Back.IsNearlyZero()) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), Back.Rotation(), Dt, 6.f)); }
		if (GlanceTime <= 0.f) { Move->bOrientRotationToMovement = true; NextGlance = FMath::FRandRange(9.f, 14.f); }
		return;
	}
	FVector To = Route[RouteIndex] - GetActorLocation();
	To.Z = 0.f;
	if (To.Size() < 60.f)
	{
		if (++RouteIndex >= Route.Num())
		{
			bRouteDone = true;
			Move->StopMovementImmediately();
			HomeRotation = GetActorRotation();
			return;
		}
		To = Route[RouteIndex] - GetActorLocation();
		To.Z = 0.f;
	}
	AddMovementInput(To.GetSafeNormal(), 1.f);
	// Blocked by something (a parked van, a bin): sidestep a little rather than walking in place forever.
	StuckTime = Move->Velocity.Size2D() < 20.f ? StuckTime + Dt : 0.f;
	if (StuckTime > 1.5f)
	{
		SetActorLocation(GetActorLocation() + To.GetSafeNormal() * 80.f + FVector(0.f, 0.f, 20.f), false, nullptr, ETeleportType::TeleportPhysics);
		StuckTime = 0.f;
	}
	NextGlance -= Dt;
	if (NextGlance <= 0.f && RouteIndex < Route.Num() - 1)
	{
		GlanceTime = 1.8f;
		Move->bOrientRotationToMovement = false;
		Move->StopMovementImmediately();
	}
}

void AHeistNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsWalking() && !bTalking) { TickRoute(DeltaSeconds); return; }
	const FRotator Goal = bTalking ? TargetRotation : HomeRotation;
	if (!GetActorRotation().Equals(Goal, 0.5f))
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Goal, DeltaSeconds, 5.f));
	}
}

FText AHeistNPC::GetInteractPrompt(const AHeistPlayerController* PC) const
{
	// "Rosa Quintero" -> "Talk to Rosa": first names, the way people actually talk.
	// Titles stay ("Mrs. Ortega"), everyone else by first name.
	FString First = DisplayName.ToString();
	FString Rest;
	if (First.Split(TEXT(" "), &First, &Rest) && First.EndsWith(TEXT("."))) { First += TEXT(" ") + Rest; }
	return FText::Format(LOCTEXT("Talk", "Talk to {0}"), FText::FromString(First));
}

void AHeistNPC::Interact(AHeistPlayerController* PC)
{
	if (PC) { PC->StartConversation(this); }
}

FVector AHeistNPC::GetInteractLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 60.f);
}

void AHeistNPC::SetTalking(bool bInTalking, const FVector& FacePoint)
{
	bTalking = bInTalking;
	FVector Dir = FacePoint - GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.IsNearlyZero()) { TargetRotation = Dir.Rotation(); }
}

// ---------------------------------------------------------------- Door

AHeistDoor::AHeistDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	Frame->SetupAttachment(Root);
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);
	Hinge->SetMobility(EComponentMobility::Movable);
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetMobility(EComponentMobility::Movable);
	Leaf->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Leaf->SetCanEverAffectNavigation(false);
	DoorName = LOCTEXT("Door", "door");
}

void AHeistDoor::BeginPlay()
{
	Super::BeginPlay();
	UHeistInteractionSubsystem::RegisterActor(this);
}

void AHeistDoor::EndPlay(const EEndPlayReason::Type Reason)
{
	UHeistInteractionSubsystem::UnregisterActor(this);
	Super::EndPlay(Reason);
}

void AHeistDoor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (LeafMesh) { Leaf->SetStaticMesh(LeafMesh); }
	if (FrameMesh) { Frame->SetStaticMesh(FrameMesh); }
}

FText AHeistDoor::GetInteractPrompt(const AHeistPlayerController* PC) const
{
	if (bLocked) { return FText::Format(LOCTEXT("Locked", "{0} (locked)"), DoorName); }
	return FText::Format(TargetAngle == 0.f ? LOCTEXT("Open", "Open {0}") : LOCTEXT("Close", "Close {0}"), DoorName);
}

void AHeistDoor::Interact(AHeistPlayerController* PC)
{
	if (bLocked) { return; }
	if (TargetAngle != 0.f)
	{
		TargetAngle = 0.f;
	}
	else
	{
		// Doors swing one way only: room doors into the room, entrances out of the building
		// (OpenTowardX, from the map data). The leaf lies in the local YZ plane; which way it runs
		// from the hinge (+Y or -Y) comes from the mesh, so the swing works either way.
		const float LeafSide = LeafDirection();
		float Toward = OpenTowardX;
		if (Toward == 0.f)
		{
			const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			const FVector Local = Pawn ? GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation()) : FVector(-1.f, 0.f, 0.f);
			Toward = Local.X < 0.f ? 1.f : -1.f;   // legacy: away from whoever opens it
		}
		TargetAngle = -Toward * LeafSide * OpenAngle;
	}
	SetActorTickEnabled(true);
}

void AHeistDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Fast at first, easing into the end stop like a real door on a closer.
	const float Remaining = TargetAngle - Angle;
	const float Step = FMath::Sign(Remaining) * FMath::Min(FMath::Abs(Remaining), DeltaSeconds * FMath::Max(25.f, SwingSpeed * FMath::Min(1.f, FMath::Abs(Remaining) / 35.f)));
	// A real door stops against whoever is standing in its way instead of passing through them.
	const FQuat Next = GetActorQuat() * FQuat(FVector::UpVector, FMath::DegreesToRadians(Angle + Step));
	const FVector HingeLoc = Hinge->GetComponentLocation();
	const FVector Tip = HingeLoc + Next.RotateVector(FVector(0.f, LeafDirection() * LeafWidth, 0.f));
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector P = Pawn->GetActorLocation();
		const FVector Closest = FMath::ClosestPointOnSegment(FVector(P.X, P.Y, HingeLoc.Z), HingeLoc, Tip);
		if (FVector::Dist2D(Closest, P) < 38.f && FMath::Abs(P.Z - HingeLoc.Z) < 220.f)
		{
			return; // blocked; it keeps trying while the tick is on
		}
	}
	Angle += Step;
	Hinge->SetRelativeRotation(FRotator(0.f, Angle, 0.f));
	if (FMath::IsNearlyEqual(Angle, TargetAngle, 0.05f))
	{
		Angle = TargetAngle;
		SetActorTickEnabled(false);
	}
}

float AHeistDoor::GetLeafTipLocalX() const
{
	const FVector Tip = Hinge->GetComponentTransform().TransformPosition(FVector(0.f, LeafDirection() * LeafWidth, 0.f));
	return GetActorTransform().InverseTransformPosition(Tip).X;
}

float AHeistDoor::LeafDirection() const
{
	const UStaticMesh* Mesh = Leaf->GetStaticMesh();
	return Mesh && Mesh->GetBounds().Origin.Y < 0.f ? -1.f : 1.f;
}

FVector AHeistDoor::GetInteractLocation() const
{
	return Hinge->GetComponentTransform().TransformPosition(FVector(0.f, LeafDirection() * LeafWidth * 0.5f, 105.f));
}

// ---------------------------------------------------------------- Usable

AHeistUsableActor::AHeistUsableActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lid"));
	Lid->SetupAttachment(Body);
	Lid->SetMobility(EComponentMobility::Movable);
	Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AHeistUsableActor::BeginPlay()
{
	Super::BeginPlay();
	UHeistInteractionSubsystem::RegisterActor(this);
}

void AHeistUsableActor::EndPlay(const EEndPlayReason::Type Reason)
{
	UHeistInteractionSubsystem::UnregisterActor(this);
	Super::EndPlay(Reason);
}

void AHeistUsableActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BodyMesh) { Body->SetStaticMesh(BodyMesh); }
	if (LidMesh) { Lid->SetStaticMesh(LidMesh); }
	Lid->SetRelativeLocation(LidOffset);
}

bool AHeistUsableActor::IsSpent() const
{
	const UHeistStorySubsystem* Story = StoryOf(this);
	return Story && !SpentFlag.IsNone() && Story->HasFlag(SpentFlag);
}

FText AHeistUsableActor::GetInteractPrompt(const AHeistPlayerController* PC) const
{
	if (IsSpent()) { return FText::GetEmpty(); }
	if (bObjectiveOnly) { return CanInteract(PC) ? Prompt : FText::GetEmpty(); }
	return CanInteract(PC) ? Prompt : LockedPrompt;
}

bool AHeistUsableActor::CanInteract(const AHeistPlayerController* PC) const
{
	const UHeistStorySubsystem* Story = StoryOf(this);
	if (bObjectiveOnly && !(Story && Story->IsInteractStep(UsableId))) { return false; }
	return !IsSpent() && (RequiredFlag.IsNone() || (Story && Story->HasFlag(RequiredFlag)));
}

void AHeistUsableActor::Interact(AHeistPlayerController* PC)
{
	if (!CanInteract(PC)) { return; }
	if (bSafeCrack && PC) { PC->BeginSafeCrack(UsableId); return; }
	if (UHeistStorySubsystem* Story = StoryOf(this))
	{
		if (!ChoiceDecision.IsNone())
		{
			FHeistDialogueChoice Choice;
			Choice.DecisionId = ChoiceDecision;
			Choice.DecisionValue = ChoiceValue;
			Story->ApplyChoice(Choice);
			if (PC) { PC->OnStoryObjectTaken(ChoiceValue); }
		}
		Story->NotifyInteracted(UsableId);
	}
	if (bTeleports && PC) { PC->TeleportWithFade(TeleportLocation, TeleportYaw); }
	SetActorTickEnabled(LidMesh != nullptr);
}

void AHeistUsableActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The lid hinges along its back edge (local X axis) and opens upward, whichever way
	// along Y the imported mesh runs from the hinge.
	LidAngle = FMath::FInterpTo(LidAngle, 105.f, DeltaSeconds, 6.f);
	const UStaticMesh* LidAsset = Lid->GetStaticMesh();
	const float Side = LidAsset && LidAsset->GetBounds().Origin.Y < 0.f ? -1.f : 1.f;
	Lid->SetRelativeRotation(FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Side * LidAngle)));
	if (LidAngle > 104.5f) { SetActorTickEnabled(false); }
}

FVector AHeistUsableActor::GetInteractLocation() const
{
	return Body->Bounds.Origin;
}

// ---------------------------------------------------------------- Area

AHeistAreaVolume::AHeistAreaVolume()
{
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->SetBoxExtent(FVector(200.f, 200.f, 150.f));
	Box->SetCollisionProfileName(UCollisionProfile::DefaultProjectile_ProfileName);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Box->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);      // driving in counts too
	Box->SetGenerateOverlapEvents(true);
	Box->SetCanEverAffectNavigation(false);
	// Loading in around someone already standing in it (a save, a car arriving fast) still counts.
	bGenerateOverlapEventsDuringLevelStreaming = true;
	SetActorHiddenInGame(true);
	// When the cell streams in around a player who is already inside (a teleport, loading a save
	// made here), still count it as entering.
	bGenerateOverlapEventsDuringLevelStreaming = true;
}

void AHeistAreaVolume::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled()) { return; }
	if (UHeistStorySubsystem* Story = StoryOf(this))
	{
		if (bDiscoverable) { Story->DiscoverPlace(AreaId, DisplayName); }
		Story->CapturePlayerTransform(Pawn->GetActorLocation(), Pawn->GetActorRotation(), DisplayName.ToString());
		Story->NotifyReachedArea(AreaId);
	}
}

// ---------------------------------------------------------------- Interior

AHeistInteriorVolume::AHeistInteriorVolume()
{
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->SetBoxExtent(FVector(500.f, 500.f, 200.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetCanEverAffectNavigation(false);
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Box);
	PostProcess->bUnbound = false;
	PostProcess->Priority = 1.f;
	PostProcess->BlendRadius = 150.f;
	FPostProcessSettings& S = PostProcess->Settings;
	S.bOverride_IndirectLightingIntensity = true;
	S.IndirectLightingIntensity = 0.15f;
	S.bOverride_WhiteTemp = true;
	S.WhiteTemp = 7400.f; // warmer than the street grade: fluorescent-lit shop
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = 0.8f;
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
}

void AHeistInteriorVolume::BeginPlay()
{
	Super::BeginPlay();
	TActorIterator<ASkyLight> It(GetWorld());
	if (It) { SkyLight = It->GetLightComponent(); }
	if (SkyLight.IsValid()) { OutdoorIntensity = SkyLight->Intensity; }
}

bool AHeistInteriorVolume::IsCameraInside() const
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam) { return false; }
	const FVector Local = Box->GetComponentTransform().InverseTransformPosition(Cam->GetCameraLocation());
	const FVector Extent = Box->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

void AHeistInteriorVolume::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!SkyLight.IsValid()) { return; }
	// The open sky cannot be seen from inside, but distance-field occlusion is too coarse for
	// thin walls, so sky light leaked in as a blue, blotchy wash. Fade it out while the camera
	// is indoors; sunlight through the windows and the room's lamps light the interior.
	const float Target = IsCameraInside() ? 1.f : 0.f;
	if (FMath::IsNearlyEqual(Inside, Target) && Target == 0.f) { return; }
	Inside = FMath::FInterpConstantTo(Inside, Target, DeltaSeconds, 1.f / FMath::Max(FadeTime, 0.05f));
	const float Ease = Inside * Inside * (3.f - 2.f * Inside);
	SkyLight->SetIntensity(OutdoorIntensity * FMath::Lerp(1.f, InteriorSkyScale, Ease));
}

#undef LOCTEXT_NAMESPACE
