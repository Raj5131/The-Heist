#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HeistPlayerCharacter.generated.h"

class UCameraComponent;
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

	void SetSprinting(bool bSprint) { bWantsSprint = bSprint; }
	void ToggleCrouch();
	void SetFieldOfView(float Fov);
	/** Freezes movement while the world streams in or a menu/conversation is open. */
	void SetMovementLocked(bool bLocked);
	bool IsMovementLocked() const { return bMovementLocked; }
	/** Turns the camera to look at a point (used to frame conversations). */
	void FaceTowards(const FVector& Point);

	UCameraComponent* GetCamera() const { return Camera; }

	static constexpr float JogSpeed = 380.f;
	static constexpr float SprintSpeed = 620.f;
	static constexpr float CrouchSpeed = 150.f;

private:
	UPROPERTY(VisibleAnywhere) USpringArmComponent* CameraBoom;
	UPROPERTY(VisibleAnywhere) UCameraComponent* Camera;
	bool bWantsSprint = false;
	bool bMovementLocked = false;
	float DefaultArmLength = 300.f;
};
