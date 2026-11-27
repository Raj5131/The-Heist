#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HeistPeople.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;
class USkeleton;

/**
 * Port Alamar's people: 30 Microsoft Rocketbox characters (MIT licence) rebuilt on the UE5 mannequin
 * skeleton by Tools/Characters/BuildPeople.py and imported by ImportPeople.py into
 * /Game/Characters/People/<Id>/SKM_<Id>. Because they share SK_Mannequin, every existing clip (the
 * walk/run blend space, crouch, swim, car seats and doors) plays on any of them.
 *
 * Story characters each have their own body (never reused by the crowd); the rest make up the crowd.
 */
struct FHeistPersonSpec
{
	const TCHAR* Id;
	bool bFemale;
	uint8 Age;           // 0 young adult, 1 adult, 2 older
	const TCHAR* Look;   // casual, business, street, work...
	const TCHAR* Cast;   // story character who owns this body, or nullptr for the crowd
};

namespace HeistPeople
{
	HEIST_API const TArray<FHeistPersonSpec>& All();
	HEIST_API const FHeistPersonSpec* Find(FName Id);
	/** The body for a story character (NPC id, or "Eli"); NAME_None if they have none. */
	HEIST_API FName CastBody(FName Who);
	/** A crowd body: Gender -1 any, 0 men, 1 women. */
	HEIST_API FName PickCrowd(FRandomStream& Rng, int32 Gender = -1);
	/** The body mesh (loads it if needed); nullptr if that person was not imported. */
	HEIST_API USkeletalMesh* Mesh(FName Id);
	/** Puts the body on a component (keeps its animation); returns false if the body is missing. */
	HEIST_API bool Apply(USkeletalMeshComponent* Comp, FName Id);
	/**
	 * Cost settings for a person on screen: update-rate optimisation (fewer pose updates when small
	 * or far), no pose update when not rendered, and shadows only for the nearer LODs.
	 */
	HEIST_API void ConfigureComponent(USkeletalMeshComponent* Comp, bool bBackground);
	/** Loads every crowd body in the background (no hitch when the crowd first spawns). */
	HEIST_API void PreloadCrowd();
	HEIST_API bool IsCrowdLoaded();
	/** Mocap clip /Game/Characters/People/Anims/A_Ped_<Name>, cached. */
	HEIST_API UAnimSequence* Clip(const TCHAR* Name);
}

/** The crowd's clips for one body type (gendered mocap). */
struct FHeistGait
{
	UAnimSequence* Idle = nullptr;
	UAnimSequence* Walk = nullptr;
	UAnimSequence* Run = nullptr;
	float WalkSpeed = 140.f;     // cm/s the walk clip covers at rate 1
	float RunSpeed = 350.f;
	TArray<UAnimSequence*> IdleVariants;   // looking around, waiting, shifting weight
	UAnimSequence* TurnLeft = nullptr;     // 90 degrees on the spot
	UAnimSequence* TurnRight = nullptr;
	UAnimSequence* TurnBack = nullptr;     // 180
	static const FHeistGait& Get(bool bFemale);
};

/**
 * A native (no graph) animation instance for crowd people: idle / walk / run blended by speed with
 * the cycles in step, idle variations (look around, wait), and one-shot clips (turns, getting out of a
 * car) blended over the top. Evaluated on the animation worker threads like any graph; much cheaper
 * than ABP_Unarmed because there is no character movement to read and no state machine.
 */
UCLASS(Transient, NotBlueprintable)
class HEIST_API UHeistCrowdAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	void SetGait(bool bFemale, float InPhase);
	void SetSpeed(float CmPerSecond) { Speed = CmPerSecond; }
	/** Plays a clip once over the locomotion (Rate 1 = its own length). Returns the clip's duration. */
	float PlayOneShot(UAnimSequence* Clip, float Rate = 1.f, float BlendIn = 0.2f, float BlendOut = 0.25f);
	/** Starts an idle variation (when standing still). */
	void PlayIdleVariant(int32 Index);
	bool IsPlayingOneShot() const { return OneShot != nullptr; }

	// Game thread state, copied to the proxy each update.
	const FHeistGait* Gait = nullptr;
	float Speed = 0.f;
	UAnimSequence* OneShot = nullptr;
	float OneShotRate = 1.f, OneShotIn = 0.2f, OneShotOut = 0.25f;
	int32 OneShotSerial = 0;
	UAnimSequence* IdleVariant = nullptr;
	int32 IdleSerial = 0;
	float StartPhase = 0.f;
	float OneShotEndTime = 0.f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
};

struct FHeistCrowdAnimProxy : public FAnimInstanceProxy
{
	FHeistCrowdAnimProxy() = default;
	explicit FHeistCrowdAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	const FHeistGait* Gait = nullptr;
	float Speed = 0.f;
	float SmoothSpeed = 0.f;
	float Phase = 0.f;            // locomotion cycle, 0..1 (walk and run in step)
	float IdleTime = 0.f;
	UAnimSequence* OneShot = nullptr;
	float OneShotTime = 0.f, OneShotRate = 1.f, OneShotIn = 0.2f, OneShotOut = 0.25f;
	int32 OneShotSerial = 0;
	UAnimSequence* Variant = nullptr;
	float VariantTime = 0.f, VariantWeight = 0.f;
	int32 IdleSerial = 0;
	bool bPhaseSet = false;
};

/** Editor helpers called from the import scripts. */
UCLASS()
class HEIST_API UHeistEditorTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/**
	 * Translation retargeting that lets differently built people share one skeleton: bone lengths come
	 * from each body (Skeleton), the pelvis height is scaled to the body (AnimationScaled), and the root
	 * and IK targets follow the animation.
	 */
	UFUNCTION(BlueprintCallable, Category = "Heist|Editor")
	static void SetProportionalRetargeting(USkeleton* Skeleton);

	/** LOD switch sizes and how far each generated LOD is reduced (share of LOD 0's triangles). */
	UFUNCTION(BlueprintCallable, Category = "Heist|Editor")
	static int32 SetPersonLods(USkeletalMesh* Mesh, const TArray<float>& ScreenSizes, const TArray<float>& TriangleShares);
};
