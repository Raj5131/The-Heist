#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HeistPlayerCharacter.generated.h"

class AHeistVehicle;
class UAnimSequence;
class UCameraComponent;
class APhysicsVolume;
class USpringArmComponent;

/**
 * Eli Navarro, third person. Walk / jog / sprint, crouch and jump through the
 * physics-based CharacterMovement component; pushes simulated props with a force
 * proportional to his mass instead of shoving them unrealistically.
 */
UCLASS()
class HEIST_API AHeistPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHeistPlayerCharacter(const FObjectInitializer& ObjectInitializer);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual void MoveBlockedBy(const FHitResult& Impact) override;
	/** Jump vaults over a waist-high railing, fence or low wall in front when there is one. */
	virtual void Jump() override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	void SetSprinting(bool bSprint) { bWantsSprint = bSprint; }
	void ToggleCrouch();
	/** In the water (swimming or climbing out). */
	bool IsInWaterNow() const { return bInWater; }
	bool IsClimbingOut() const { return bClimbing; }
	void SetFieldOfView(float Fov);
	/** Freezes movement while the world streams in or a menu/conversation is open. */
	void SetMovementLocked(bool bLocked);
	bool IsMovementLocked() const { return bMovementLocked; }
	/** Turns the camera to look at a point (used to frame conversations). */
	void FaceTowards(const FVector& Point);

	// Admin mode (development only; compiled out of shipping builds): fly anywhere, no collision.
	/** Turns flying on or off. Landing needs ground (or water) below; returns false and stays airborne if there is none. */
	bool SetAdminFlying(bool bOn);
	bool IsAdminFlying() const { return bAdminFlying; }
	/** Steps the fly speed up (+) or down (-) along a doubling-ish scale. */
	void AdjustAdminSpeed(float Steps);
	float GetAdminSpeed() const { return AdminSpeed; }
	/** -1 down .. +1 up, held this frame. */
	void SetAdminVertical(float Axis) { AdminVertical = FMath::Clamp(Axis, -1.f, 1.f); }
	/** Where Eli would be put if he landed now (ground or water surface under him, or where he took off). */
	FVector GetAdminLandingPoint(bool* bOutFound = nullptr) const;
	static constexpr float AdminMinSpeed = 500.f;     // 5 m/s
	static constexpr float AdminMaxSpeed = 30000.f;   // 300 m/s
	static constexpr float AdminDefaultSpeed = 2500.f;

	// Vehicles: reaching for a handle, getting in, sitting at the wheel, getting out.
	/** Turns to a point and reaches for it (door handles); a short upper-body move. */
	void PlayReach(const FVector& Target);
	void BeginEnterVehicle(AHeistVehicle* Vehicle);
	/** Starts getting out (the controller has already handed control back). False if there is no room. */
	bool BeginExitVehicle();
	bool CanExitVehicle() const;
	bool IsInVehicle() const { return VehicleMove != EVehicleMove::None; }
	bool IsInVehicleMove() const { return VehicleMove == EVehicleMove::Approach || VehicleMove == EVehicleMove::Entering || VehicleMove == EVehicleMove::Exiting; }
	bool IsSeated() const { return VehicleMove == EVehicleMove::Seated; }
	AHeistVehicle* GetVehicle() const { return Vehicle.Get(); }

	UCameraComponent* GetCamera() const { return Camera; }
	/** Dev check only: hold a movement direction (world space) as if the stick were held. */
	void SetDevMoveInput(const FVector& Dir) { DevMoveInput = Dir; }

	static constexpr float JogSpeed = 380.f;
	static constexpr float SprintSpeed = 620.f;
	static constexpr float CrouchSpeed = 150.f;
	static constexpr float SwimSpeed = 260.f;
	static constexpr float SwimSprintSpeed = 380.f;
	/** Largest push a person can give a prop, in newtons (applied as an impulse per frame). */
	static constexpr float PushForceNewtons = 350.f;

private:
	void PushProp(const FHitResult& Impact);
	void UpdateWater(float DeltaSeconds);
	bool TryStartClimbOut();
	bool TryStartVault();
	void UpdateClimbOut(float DeltaSeconds);
	void UpdateBodyAnimation();

	enum class EBodyAnim : uint8 { None, CrouchIdle, CrouchWalk, SwimTread, SwimForward };
	void PlayBodyAnim(EBodyAnim Anim);
	void UpdateAdminFlight(float DeltaSeconds);
	enum class EVehicleMove : uint8 { None, Approach, Entering, Seated, Exiting };
	void UpdateVehicleMove(float DeltaSeconds);
	void PlaceMeshAt(const FTransform& MeshWorld);
	void SetVehicleCollision(bool bInVehicle);
	EVehicleMove VehicleMove = EVehicleMove::None;
	TWeakObjectPtr<AHeistVehicle> Vehicle;
	float VehicleMoveTime = 0.f;
	FTransform ApproachFrom;
	float ReachLockTime = 0.f;
	bool bExitClipStarted = false;
	bool FindLandingSpot(FVector& OutLocation, bool& bOutWater) const;

	bool bAdminFlying = false;
	float AdminSpeed = AdminDefaultSpeed;
	float AdminVertical = 0.f;
	FVector AdminTakeOff = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere) USpringArmComponent* CameraBoom;
	UPROPERTY(VisibleAnywhere) UCameraComponent* Camera;
	bool bWantsSprint = false;
	FVector DevMoveInput = FVector::ZeroVector;
	bool bMovementLocked = false;
	float DefaultArmLength = 300.f;

	/** Camera offset that hides the capsule snap when crouching, eased back to zero. */
	float CameraCrouchOffset = 0.f;
	/** Push budget: one person's shove per frame, however many hits the move produced. */
	uint64 PushFrame = 0;
	float PushImpulseUsed = 0.f;

	// Water
	UPROPERTY(Transient) APhysicsVolume* WaterVolume = nullptr;
	bool bInWater = false;
	float WaterSurfaceZ = 0.f;
	bool bClimbing = false;
	float ClimbTime = 0.f;
	FVector ClimbStart = FVector::ZeroVector;
	FVector ClimbLedge = FVector::ZeroVector;
	FVector ClimbEnd = FVector::ZeroVector;
	/** A vault ends in a fall (onto ground or into the water); a climb-out ends standing. */
	bool bVaulting = false;

	// Crouch and swim animations (DefaultSlot montages over the locomotion graph).
	UPROPERTY(Transient) TArray<UAnimSequence*> BodyAnims;
	EBodyAnim BodyAnim = EBodyAnim::None;
};
