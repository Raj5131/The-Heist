#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "HeistInteractable.h"
#include "HeistWorldActors.generated.h"

class UBoxComponent;
class UPostProcessComponent;
class USceneComponent;
class UStaticMeshComponent;
class UStaticMesh;
class USkeletalMesh;

/**
 * A story character standing in the world. Talking starts the conversation the story
 * subsystem provides for NpcId in the current state; the NPC turns to face the player.
 */
UCLASS()
class HEIST_API AHeistNPC : public ACharacter, public IHeistInteractable
{
	GENERATED_BODY()

public:
	AHeistNPC(const FObjectInitializer& ObjectInitializer);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FText GetInteractPrompt(const AHeistPlayerController* PC) const override;
	virtual void Interact(AHeistPlayerController* PC) override;
	virtual FVector GetInteractLocation() const override;
	virtual FName GetInteractId() const override { return NpcId; }

	void SetTalking(bool bTalking, const FVector& FacePoint);

	/** Walk a route (world cm; only x and y are followed, the ground decides height), glancing back now and then. */
	void BeginRoute(const TArray<FVector>& Points, float Speed);
	/** Back to where he stood, standing still. */
	void ResetRoute();
	bool IsRouteDone() const { return bRouteDone; }
	bool IsWalking() const { return Route.Num() > 0 && !bRouteDone; }
	/** Gone through a door: hidden and out of the way until the route is reset. */
	void Vanish();
	/** True while he has stopped to look over his shoulder. */
	bool IsLookingBack() const { return GlanceTime > 0.f; }
	/** Where he stands when not walking (the story moves people for a scene). */
	void SetHome(const FVector& Location, const FRotator& Rotation);
	const FVector& GetHome() const { return HomeLocation; }
	/** Shown and talkable, or hidden and out of the way (not in this part of the story). */
	void SetPresent(bool bPresent);
	bool IsPresent() const { return !IsHidden(); }

	UPROPERTY(EditAnywhere, Category = "Heist") FName NpcId = TEXT("Rosa");
	UPROPERTY(EditAnywhere, Category = "Heist") FText DisplayName;
	/** Optional override of the body mesh (defaults to the free UE5 mannequin). */
	UPROPERTY(EditAnywhere, Category = "Heist") TSoftObjectPtr<USkeletalMesh> BodyMesh;
	/** Tint for the stand-in mannequin ("Paint Tint" on Epic's material) so each character reads differently. */
	UPROPERTY(EditAnywhere, Category = "Heist") FLinearColor BodyTint = FLinearColor(0.32f, 0.07f, 0.08f);

private:
	void TickRoute(float Dt);

	FRotator HomeRotation;
	FRotator TargetRotation;
	FVector HomeLocation = FVector::ZeroVector;
	bool bTalking = false;
	TArray<FVector> Route;
	int32 RouteIndex = 0;
	bool bRouteDone = false;
	float NextGlance = 0.f;
	float GlanceTime = 0.f;
	float StuckTime = 0.f;
};

/** A hinged door: the leaf swings away from whoever opens it. */
UCLASS()
class HEIST_API AHeistDoor : public AActor, public IHeistInteractable
{
	GENERATED_BODY()

public:
	AHeistDoor();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	virtual FText GetInteractPrompt(const AHeistPlayerController* PC) const override;
	virtual bool CanInteract(const AHeistPlayerController* PC) const override { return !bLocked; }
	virtual void Interact(AHeistPlayerController* PC) override;
	virtual FVector GetInteractLocation() const override;

	UPROPERTY(EditAnywhere, Category = "Heist") TObjectPtr<UStaticMesh> LeafMesh;
	UPROPERTY(EditAnywhere, Category = "Heist") TObjectPtr<UStaticMesh> FrameMesh;
	/** Leaf width in cm; the hinge is at the actor origin and the leaf extends along +Y. */
	UPROPERTY(EditAnywhere, Category = "Heist") float LeafWidth = 90.f;
	UPROPERTY(EditAnywhere, Category = "Heist") float OpenAngle = 100.f;
	UPROPERTY(EditAnywhere, Category = "Heist") bool bLocked = false;
	UPROPERTY(EditAnywhere, Category = "Heist") FText DoorName;
	/** Which side the door swings into: +1 the local +X side, -1 the -X side (set by the map build
	 *  from the room or street it opens into). 0 = swing away from whoever opens it. */
	UPROPERTY(EditAnywhere, Category = "Heist") float OpenTowardX = 0.f;
	/** Opening speed in degrees per second at full swing. */
	UPROPERTY(EditAnywhere, Category = "Heist") float SwingSpeed = 170.f;

	/** Dev check: which side of the door plane the leaf's free edge is on now (local X, cm). */
	float GetLeafTipLocalX() const;

	UPROPERTY(VisibleAnywhere) USceneComponent* Hinge;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Leaf;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Frame;

private:
	/** +1 when the leaf mesh runs along +Y from the hinge, -1 along -Y. */
	float LeafDirection() const;
	float Angle = 0.f;
	float TargetAngle = 0.f;
};

/**
 * Something the player can use once or many times (a lockbox, a register, a terminal).
 * Reports to the story subsystem with its Id. Optionally needs a story flag first.
 */
UCLASS()
class HEIST_API AHeistUsableActor : public AActor, public IHeistInteractable
{
	GENERATED_BODY()

public:
	AHeistUsableActor();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	virtual FText GetInteractPrompt(const AHeistPlayerController* PC) const override;
	virtual bool CanInteract(const AHeistPlayerController* PC) const override;
	virtual void Interact(AHeistPlayerController* PC) override;
	virtual FVector GetInteractLocation() const override;
	virtual FName GetInteractId() const override { return UsableId; }

	UPROPERTY(EditAnywhere, Category = "Heist") FName UsableId;
	UPROPERTY(EditAnywhere, Category = "Heist") FText Prompt;
	UPROPERTY(EditAnywhere, Category = "Heist") FText LockedPrompt;
	/** Story flag needed before this can be used. */
	UPROPERTY(EditAnywhere, Category = "Heist") FName RequiredFlag;
	/** Once this flag is set the object is spent and shows no prompt. */
	UPROPERTY(EditAnywhere, Category = "Heist") FName SpentFlag;
	/** Only usable (and only shows a prompt) while the active story step asks for it. */
	UPROPERTY(EditAnywhere, Category = "Heist") bool bObjectiveOnly = false;
	UPROPERTY(EditAnywhere, Category = "Heist") TObjectPtr<UStaticMesh> BodyMesh;
	/** Optional lid that hinges open (around its own pivot, about local Y) once used. */
	UPROPERTY(EditAnywhere, Category = "Heist") TObjectPtr<UStaticMesh> LidMesh;
	UPROPERTY(EditAnywhere, Category = "Heist") FVector LidOffset = FVector::ZeroVector;
	/** Takes Eli somewhere (a stairwell, a storm drain): a short fade, and he's there, facing TeleportYaw. */
	UPROPERTY(EditAnywhere, Category = "Heist") bool bTeleports = false;
	UPROPERTY(EditAnywhere, Category = "Heist") FVector TeleportLocation = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Heist") float TeleportYaw = 0.f;
	/** Using it records a story choice (in the vault: the crown or the ledger). */
	UPROPERTY(EditAnywhere, Category = "Heist") FName ChoiceDecision;
	UPROPERTY(EditAnywhere, Category = "Heist") FName ChoiceValue;
	/** Opens the safe-cracking dial; the step completes when the last tumbler sets. */
	UPROPERTY(EditAnywhere, Category = "Heist") bool bSafeCrack = false;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Body;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Lid;

private:
	bool IsSpent() const;
	float LidAngle = 0.f;
};

/** A named part of the map. Entering it can complete an objective and record a discovery. */
UCLASS()
class HEIST_API AHeistAreaVolume : public AActor
{
	GENERATED_BODY()

public:
	AHeistAreaVolume();
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

	UPROPERTY(EditAnywhere, Category = "Heist") FName AreaId;
	UPROPERTY(EditAnywhere, Category = "Heist") FText DisplayName;
	/** Shows "Location discovered" the first time and lists it in the Journal. */
	UPROPERTY(EditAnywhere, Category = "Heist") bool bDiscoverable = false;
	UPROPERTY(VisibleAnywhere) UBoxComponent* Box;
};

/**
 * Interior lighting override: inside its box, sky (indirect) light that leaks through
 * the coarse distance fields is cut and the grade is warmed toward the room's lamps.
 * A post-process component takes its bounds from the box it is attached to.
 */
UCLASS()
class HEIST_API AHeistInteriorVolume : public AActor
{
	GENERATED_BODY()

public:
	AHeistInteriorVolume();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Share of the sky light kept while the camera is inside (the room's own lamps take over). */
	UPROPERTY(EditAnywhere, Category = "Heist", meta = (ClampMin = 0, ClampMax = 1)) float InteriorSkyScale = 0.06f;
	/** Seconds to fade between outdoor and indoor sky light. */
	UPROPERTY(EditAnywhere, Category = "Heist") float FadeTime = 0.6f;

	UPROPERTY(VisibleAnywhere) UBoxComponent* Box;
	UPROPERTY(VisibleAnywhere) UPostProcessComponent* PostProcess;

private:
	bool IsCameraInside() const;

	TWeakObjectPtr<class USkyLightComponent> SkyLight;
	float OutdoorIntensity = 1.f;
	float Inside = 0.f;
};
