#include "HeistPeople.h"
#include "GroomComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "AnimationRuntime.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	// Id, female, age (0 young, 1 adult, 2 older), look, story character (nullptr: the crowd)
	const FHeistPersonSpec GPeople[] = {
		{ TEXT("Male_Adult_08"), false, 1, TEXT("casual"), TEXT("Eli") },
		{ TEXT("Male_Adult_09"), false, 1, TEXT("casual"), TEXT("Kenji") },
		{ TEXT("Male_Adult_10"), false, 0, TEXT("street"), TEXT("Dominic") },
		{ TEXT("Male_Adult_04"), false, 0, TEXT("street"), TEXT("Benny") },
		{ TEXT("Male_Adult_16"), false, 0, TEXT("casual"), TEXT("Alex") },
		{ TEXT("Business_Male_01"), false, 1, TEXT("business"), TEXT("SalesRep") },
		{ TEXT("Business_Male_04"), false, 2, TEXT("business"), TEXT("Harlan") },
		{ TEXT("Security_Male_01"), false, 1, TEXT("uniform"), TEXT("SentinelGuard") },
		{ TEXT("Female_Adult_05"), true, 1, TEXT("smart"), TEXT("June") },
		{ TEXT("Female_Adult_11"), true, 1, TEXT("casual"), TEXT("Rosa") },
		{ TEXT("Business_Female_01"), true, 1, TEXT("business"), TEXT("Mara") },
		{ TEXT("Business_Female_02"), true, 2, TEXT("business"), TEXT("Ortega") },
		{ TEXT("Business_Male_05"), false, 1, TEXT("business"), TEXT("Bell") },
		{ TEXT("Female_Party_01"), true, 0, TEXT("party"), TEXT("Varga") },
		{ TEXT("Business_Male_07"), false, 1, TEXT("business"), TEXT("Buyer") },
		// The crowd.
		{ TEXT("Male_Adult_01"), false, 0, TEXT("casual"), nullptr },
		{ TEXT("Male_Adult_03"), false, 2, TEXT("smart"), nullptr },
		{ TEXT("Male_Adult_06"), false, 1, TEXT("casual"), nullptr },
		{ TEXT("Male_Adult_12"), false, 1, TEXT("street"), nullptr },
		{ TEXT("Male_Adult_13"), false, 2, TEXT("casual"), nullptr },
		{ TEXT("Male_Adult_14"), false, 2, TEXT("casual"), nullptr },
		{ TEXT("Male_Adult_17"), false, 0, TEXT("street"), nullptr },
		{ TEXT("Delivery_Male_01"), false, 1, TEXT("work"), nullptr },
		{ TEXT("Female_Adult_01"), true, 0, TEXT("casual"), nullptr },
		{ TEXT("Female_Adult_03"), true, 0, TEXT("casual"), nullptr },
		{ TEXT("Female_Adult_07"), true, 1, TEXT("casual"), nullptr },
		{ TEXT("Female_Adult_08"), true, 1, TEXT("casual"), nullptr },
		{ TEXT("Female_Adult_12"), true, 0, TEXT("street"), nullptr },
		{ TEXT("Female_Adult_17"), true, 0, TEXT("casual"), nullptr },
		{ TEXT("Medical_Female_01"), true, 1, TEXT("work"), nullptr },
	};

	FString MeshPath(FName Id)
	{
		const FString S = Id.ToString();
		return FString::Printf(TEXT("/Game/Characters/People/%s/SKM_%s.SKM_%s"), *S, *S, *S);
	}

	TMap<FName, TStrongObjectPtr<USkeletalMesh>>& MeshCache()
	{
		static TMap<FName, TStrongObjectPtr<USkeletalMesh>> Cache;
		return Cache;
	}

	TSharedPtr<FStreamableHandle> GCrowdHandle;
}

const TArray<FHeistPersonSpec>& HeistPeople::All()
{
	static TArray<FHeistPersonSpec> List(GPeople, UE_ARRAY_COUNT(GPeople));
	return List;
}

const FHeistPersonSpec* HeistPeople::Find(FName Id)
{
	for (const FHeistPersonSpec& P : All()) { if (Id == FName(P.Id)) { return &P; } }
	return nullptr;
}

FName HeistPeople::CastBody(FName Who)
{
	for (const FHeistPersonSpec& P : All()) { if (P.Cast && Who == FName(P.Cast)) { return FName(P.Id); } }
	return NAME_None;
}

FName HeistPeople::PickCrowd(FRandomStream& Rng, int32 Gender)
{
	TArray<FName, TInlineAllocator<32>> Pool;
	for (const FHeistPersonSpec& P : All())
	{
		if (P.Cast) { continue; }
		if (Gender >= 0 && P.bFemale != (Gender == 1)) { continue; }
		Pool.Add(FName(P.Id));
	}
	return Pool.Num() ? Pool[Rng.RandRange(0, Pool.Num() - 1)] : NAME_None;
}

USkeletalMesh* HeistPeople::Mesh(FName Id)
{
	if (Id.IsNone()) { return nullptr; }
	if (TStrongObjectPtr<USkeletalMesh>* Found = MeshCache().Find(Id)) { return Found->Get(); }
	USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *MeshPath(Id), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!M) { UE_LOG(LogTemp, Warning, TEXT("Heist: person %s not imported (Tools/Characters/ImportPeople.py)"), *Id.ToString()); }
	MeshCache().Add(Id, TStrongObjectPtr<USkeletalMesh>(M));
	return M;
}

bool HeistPeople::Apply(USkeletalMeshComponent* Comp, FName Id)
{
	USkeletalMesh* M = Comp ? Mesh(Id) : nullptr;
	if (!M) { return false; }
	if (Comp->GetSkeletalMeshAsset() != M) { Comp->SetSkeletalMesh(M, false); }
	Comp->EmptyOverrideMaterials();
	return true;
}

void HeistPeople::ConfigureComponent(USkeletalMeshComponent* Comp, bool bBackground)
{
	if (!Comp) { return; }
	// Fewer pose updates (with interpolation) when a person is small on screen; none when not rendered.
	Comp->bEnableUpdateRateOptimizations = true;
	Comp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Comp->KinematicBonesUpdateType = EKinematicBonesUpdateToPhysics::SkipAllBones;
	Comp->bComponentUseFixedSkelBounds = true;      // no per-frame bounds from the pose
	Comp->SetGenerateOverlapEvents(false);
	if (bBackground)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->LDMaxDrawDistance = 12000.f;
		Comp->CachedMaxDrawDistance = 12000.f;
		Comp->bCastDynamicShadow = true;
		Comp->bAffectDynamicIndirectLighting = false;
	}
}

void HeistPeople::PreloadCrowd()
{
	if (GCrowdHandle.IsValid()) { return; }
	TArray<FSoftObjectPath> Paths;
	for (const FHeistPersonSpec& P : All()) { if (!P.Cast) { Paths.Add(FSoftObjectPath(MeshPath(FName(P.Id)))); } }
	GCrowdHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate::CreateLambda([]()
	{
		for (const FHeistPersonSpec& P : All()) { if (!P.Cast) { Mesh(FName(P.Id)); } }
		UE_LOG(LogTemp, Display, TEXT("Heist: crowd bodies loaded"));
	}));
}

bool HeistPeople::IsCrowdLoaded()
{
	return GCrowdHandle.IsValid() && GCrowdHandle->HasLoadCompleted();
}

UAnimSequence* HeistPeople::Clip(const TCHAR* Name)
{
	static TMap<FString, TStrongObjectPtr<UAnimSequence>> Cache;
	const FString Key(Name);
	if (TStrongObjectPtr<UAnimSequence>* Found = Cache.Find(Key)) { return Found->Get(); }
	UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Characters/People/Anims/A_Ped_%s.A_Ped_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!A) { UE_LOG(LogTemp, Warning, TEXT("Heist: crowd clip %s missing"), Name); }
	Cache.Add(Key, TStrongObjectPtr<UAnimSequence>(A));
	return A;
}

// ------------------------------------------------------------------ gaits

const FHeistGait& FHeistGait::Get(bool bFemale)
{
	static FHeistGait G[2];
	static bool bInit[2] = { false, false };
	const int32 I = bFemale ? 1 : 0;
	if (!bInit[I])
	{
		bInit[I] = true;
		const TCHAR* P = bFemale ? TEXT("f_") : TEXT("m_");
		auto C = [P](const TCHAR* N) { return HeistPeople::Clip(*FString::Printf(TEXT("%s%s"), P, N)); };
		FHeistGait& Out = G[I];
		Out.Idle = C(TEXT("idle_neutral_01"));
		Out.Walk = C(TEXT("walk_neutral_02"));
		Out.Run = C(TEXT("run_neutral_01"));
		// Measured from the mocap by BuildPeople.py (in-place travel of each cycle).
		Out.WalkSpeed = bFemale ? 137.f : 144.f;
		Out.RunSpeed = bFemale ? 287.f : 308.f;
		for (const TCHAR* N : { TEXT("idle_look_around_01"), TEXT("idle_look_around_02"), TEXT("idle_breathe_01"), TEXT("idle_neutral_02") })
		{
			if (UAnimSequence* A = C(N)) { Out.IdleVariants.Add(A); }
		}
		Out.TurnLeft = C(TEXT("turn_left_90"));
		Out.TurnRight = C(TEXT("turn_right_90"));
		Out.TurnBack = C(TEXT("turn_left_180"));
	}
	return G[I];
}

// ------------------------------------------------------------------ crowd animation instance

void UHeistCrowdAnimInstance::SetGait(bool bFemale, float InPhase)
{
	Gait = &FHeistGait::Get(bFemale);
	StartPhase = InPhase;
}

float UHeistCrowdAnimInstance::PlayOneShot(UAnimSequence* Clip, float Rate, float BlendIn, float BlendOut)
{
	if (!Clip) { return 0.f; }
	OneShot = Clip;
	OneShotRate = FMath::Max(0.05f, Rate);
	OneShotIn = BlendIn;
	OneShotOut = BlendOut;
	++OneShotSerial;
	const float Dur = Clip->GetPlayLength() / OneShotRate;
	OneShotEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() + Dur : 0.f;
	return Dur;
}

void UHeistCrowdAnimInstance::PlayIdleVariant(int32 Index)
{
	if (!Gait || Gait->IdleVariants.Num() == 0) { return; }
	IdleVariant = Gait->IdleVariants[FMath::Abs(Index) % Gait->IdleVariants.Num()];
	++IdleSerial;
}

FAnimInstanceProxy* UHeistCrowdAnimInstance::CreateAnimInstanceProxy()
{
	return new FHeistCrowdAnimProxy(this);
}

void UHeistCrowdAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	if (OneShot && GetWorld() && GetWorld()->GetTimeSeconds() >= OneShotEndTime) { OneShot = nullptr; }
}

void FHeistCrowdAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UHeistCrowdAnimInstance* I = CastChecked<UHeistCrowdAnimInstance>(InAnimInstance);
	Gait = I->Gait;
	Speed = I->Speed;
	if (!bPhaseSet && Gait)
	{
		bPhaseSet = true;
		Phase = I->StartPhase;
		IdleTime = I->StartPhase * 10.f;
		SmoothSpeed = Speed;
	}
	if (I->OneShotSerial != OneShotSerial)
	{
		OneShotSerial = I->OneShotSerial;
		OneShot = I->OneShot;
		OneShotTime = 0.f;
		OneShotRate = I->OneShotRate;
		OneShotIn = I->OneShotIn;
		OneShotOut = I->OneShotOut;
	}
	if (I->IdleSerial != IdleSerial)
	{
		IdleSerial = I->IdleSerial;
		Variant = I->IdleVariant;
		VariantTime = 0.f;
	}
}

void FHeistCrowdAnimProxy::Update(float DeltaSeconds)
{
	if (!Gait || !Gait->Walk) { return; }
	SmoothSpeed = FMath::FInterpTo(SmoothSpeed, Speed, DeltaSeconds, 5.f);
	const float S = SmoothSpeed;
	if (S > 5.f)
	{
		// Walk and run share one cycle phase; each is played at the rate that matches the speed.
		const float B = FMath::Clamp((S - Gait->WalkSpeed) / FMath::Max(1.f, Gait->RunSpeed - Gait->WalkSpeed), 0.f, 1.f);
		const float WalkRate = FMath::Clamp(S / Gait->WalkSpeed, 0.55f, 1.5f);
		const float RunRate = FMath::Clamp(S / Gait->RunSpeed, 0.7f, 1.6f);
		const float Lw = Gait->Walk->GetPlayLength();
		const float Lr = Gait->Run ? Gait->Run->GetPlayLength() : Lw;
		Phase = FMath::Fmod(Phase + DeltaSeconds * ((1.f - B) * WalkRate / Lw + B * RunRate / Lr), 1.f);
	}
	IdleTime += DeltaSeconds;
	if (Variant)
	{
		VariantTime += DeltaSeconds;
		const float L = Variant->GetPlayLength();
		const float In = FMath::Clamp(VariantTime / 0.5f, 0.f, 1.f);
		const float Out = FMath::Clamp((L - VariantTime) / 0.6f, 0.f, 1.f);
		VariantWeight = FMath::Min(In, Out) * (S < 20.f ? 1.f : 0.f);
		if (VariantTime >= L || S > 40.f) { Variant = nullptr; VariantWeight = 0.f; }
	}
	if (OneShot)
	{
		OneShotTime += DeltaSeconds * OneShotRate;
		if (OneShotTime >= OneShot->GetPlayLength()) { OneShot = nullptr; }
	}
}

namespace
{
	void Extract(const UAnimSequence* Seq, float Time, bool bLoop, FPoseContext& Out)
	{
		const float L = FMath::Max(Seq->GetPlayLength(), 0.001f);
		const float T = bLoop ? FMath::Fmod(FMath::Max(Time, 0.f), L) : FMath::Clamp(Time, 0.f, L);
		FAnimationPoseData Data(Out);
		Seq->GetAnimationPose(Data, FAnimExtractContext(double(T), false, FDeltaTimeRecord(), bLoop));
	}

	void Blend(FPoseContext& InOutA, const FPoseContext& B, float WeightA)
	{
		if (WeightA >= 0.999f) { return; }
		if (WeightA <= 0.001f)
		{
			InOutA.Pose.CopyBonesFrom(B.Pose);
			InOutA.Curve.CopyFrom(B.Curve);
			return;
		}
		FAnimationPoseData A(InOutA);
		const FAnimationPoseData BData(const_cast<FPoseContext&>(B));
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(A, BData, WeightA);
	}
}

bool FHeistCrowdAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Gait || !Gait->Idle || !Gait->Walk)
	{
		Output.ResetToRefPose();
		return true;
	}
	const float S = SmoothSpeed;
	const float MoveW = FMath::Clamp((S - 8.f) / 40.f, 0.f, 1.f);
	// Standing: the idle loop, with any variation (looking around) over it.
	if (MoveW < 1.f)
	{
		Extract(Gait->Idle, IdleTime, true, Output);
		if (Variant && VariantWeight > 0.001f)
		{
			FPoseContext V(Output);
			Extract(Variant, VariantTime, false, V);
			Blend(Output, V, 1.f - VariantWeight);
		}
	}
	// Moving: walk, run, in step.
	if (MoveW > 0.f)
	{
		FPoseContext Loco(Output);
		Extract(Gait->Walk, Phase * Gait->Walk->GetPlayLength(), true, Loco);
		const float B = FMath::Clamp((S - Gait->WalkSpeed) / FMath::Max(1.f, Gait->RunSpeed - Gait->WalkSpeed), 0.f, 1.f);
		if (B > 0.f && Gait->Run)
		{
			FPoseContext R(Output);
			Extract(Gait->Run, Phase * Gait->Run->GetPlayLength(), true, R);
			Blend(Loco, R, 1.f - B);
		}
		if (MoveW >= 1.f) { Output.Pose.CopyBonesFrom(Loco.Pose); Output.Curve.CopyFrom(Loco.Curve); }
		else { Blend(Output, Loco, 1.f - MoveW); }
	}
	// A one-shot (a turn on the spot, getting out of a car) over everything.
	if (OneShot)
	{
		const float L = OneShot->GetPlayLength();
		const float W = FMath::Min3(OneShotIn > 0.f ? OneShotTime / OneShotIn : 1.f, OneShotOut > 0.f ? (L - OneShotTime) / OneShotOut : 1.f, 1.f);
		if (W > 0.001f)
		{
			FPoseContext O(Output);
			Extract(OneShot, OneShotTime, false, O);
			Blend(Output, O, 1.f - FMath::Clamp(W, 0.f, 1.f));
		}
	}
	return true;
}

// ------------------------------------------------------------------ editor helpers

void UHeistEditorTools::SetProportionalRetargeting(USkeleton* Skeleton)
{
#if WITH_EDITOR
	if (!Skeleton) { return; }
	Skeleton->Modify();
	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	int32 Counts[3] = { 0, 0, 0 };
	for (int32 i = 0; i < Ref.GetRawBoneNum(); ++i)
	{
		const FName N = Ref.GetBoneName(i);
		const FString S = N.ToString();
		EBoneTranslationRetargetingMode::Type M = EBoneTranslationRetargetingMode::Skeleton;
		if (i == 0 || S.StartsWith(TEXT("ik_")) || N == TEXT("interaction") || N == TEXT("center_of_mass")) { M = EBoneTranslationRetargetingMode::Animation; }
		else if (N == TEXT("pelvis")) { M = EBoneTranslationRetargetingMode::AnimationScaled; }
		Skeleton->SetBoneTranslationRetargetingMode(i, M, false);
		++Counts[M == EBoneTranslationRetargetingMode::Skeleton ? 0 : (M == EBoneTranslationRetargetingMode::AnimationScaled ? 1 : 2)];
	}
	Skeleton->MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("Heist: %s retargeting: %d from the body, %d scaled, %d from the animation"), *Skeleton->GetName(), Counts[0], Counts[1], Counts[2]);
#endif
}

int32 UHeistEditorTools::SetPersonLods(USkeletalMesh* Mesh, const TArray<float>& ScreenSizes, const TArray<float>& TriangleShares)
{
#if WITH_EDITOR
	if (!Mesh) { return 0; }
	Mesh->Modify();
	const int32 N = Mesh->GetLODNum();
	for (int32 i = 0; i < N; ++i)
	{
		FSkeletalMeshLODInfo* Info = Mesh->GetLODInfo(i);
		if (!Info) { continue; }
		if (ScreenSizes.IsValidIndex(i)) { Info->ScreenSize = FPerPlatformFloat(ScreenSizes[i]); }
		Info->LODHysteresis = 0.02f;
		if (i > 0 && TriangleShares.IsValidIndex(i))
		{
			Info->ReductionSettings.TerminationCriterion = SkeletalMeshTerminationCriterion::SMTC_NumOfTriangles;
			Info->ReductionSettings.NumOfTrianglesPercentage = TriangleShares[i];
			Info->ReductionSettings.NumOfVertPercentage = TriangleShares[i];
		}
	}
	Mesh->MarkPackageDirty();
	return N;
#else
	return 0;
#endif
}

// ------------------------------------------------------------------ MetaHumans for the story cast

UClass* HeistPeople::MetaHumanClass(FName Who)
{
	static TMap<FName, TStrongObjectPtr<UClass>> Cache;
	if (Who.IsNone() || FParse::Param(FCommandLine::Get(), TEXT("HeistNoMetaHumans"))) { return nullptr; }
	if (TStrongObjectPtr<UClass>* Found = Cache.Find(Who)) { return Found->Get(); }
	const FString S = Who.ToString();
	UClass* C = LoadClass<AActor>(nullptr, *FString::Printf(TEXT("/Game/Characters/MetaHumans/Built/%s/BP_%s.BP_%s_C"), *S, *S, *S), nullptr, LOAD_NoWarn | LOAD_Quiet);
	Cache.Add(Who, TStrongObjectPtr<UClass>(C));
	return C;
}

bool HeistPeople::AttachMetaHuman(USkeletalMeshComponent* Leader, FName Who)
{
	UClass* Class = Leader ? MetaHumanClass(Who) : nullptr;
	AActor* Owner = Leader ? Leader->GetOwner() : nullptr;
	UWorld* World = Leader ? Leader->GetWorld() : nullptr;
	if (!Class || !Owner || !World || !Leader->GetSkeletalMeshAsset()) { return false; }

	FActorSpawnParameters P;
	P.Owner = Owner;
	P.ObjectFlags |= RF_Transient;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* MH = World->SpawnActor<AActor>(Class, Leader->GetComponentTransform(), P);
	if (!MH) { return false; }
	MH->SetActorEnableCollision(false);
	MH->AttachToComponent(Leader, FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	// The body is the component the pipeline calls "Body"; the face, clothes and grooms follow it
	// the way the MetaHuman blueprint already sets them up.
	TArray<USkeletalMeshComponent*> Meshes;
	MH->GetComponents(Meshes);
	USkeletalMeshComponent* Body = nullptr;
	for (USkeletalMeshComponent* C : Meshes) { if (C->GetFName() == TEXT("Body")) { Body = C; break; } }
	if (!Body || !Body->GetSkeletalMeshAsset() || Body->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(TEXT("pelvis")) == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("Heist: MetaHuman %s has no Body on the mannequin bones; keeping the Rocketbox body"), *Who.ToString());
		MH->Destroy();
		return false;
	}
	Body->SetLeaderPoseComponent(nullptr);
	Body->SetAnimInstanceClass(UHeistFollowAnimInstance::StaticClass());
	if (UHeistFollowAnimInstance* Anim = Cast<UHeistFollowAnimInstance>(Body->GetAnimInstance())) { Anim->Source = Leader; }
	Body->AddTickPrerequisiteComponent(Leader);   // copy this frame's pose, not last frame's
	// Shoes: the cast's MetaHumans wear only their one wardrobe garment, so give everyone a pair of
	// sneakers on the foot bones, sized and placed from this body's own feet (heel, ankle and ball).
	if (UStaticMesh* Shoe = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/City/Meshes/SM_Cast_Sneaker/StaticMeshes/SM_Cast_Sneaker.SM_Cast_Sneaker"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		const FReferenceSkeleton& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		for (const TCHAR* Side : { TEXT("l"), TEXT("r") })
		{
			const FName FootName(*FString::Printf(TEXT("foot_%s"), Side));
			const int32 Foot = Ref.FindBoneIndex(FootName);
			const int32 Ball = Ref.FindBoneIndex(FName(*FString::Printf(TEXT("ball_%s"), Side)));
			if (Foot == INDEX_NONE || Ball == INDEX_NONE) { continue; }
			const FTransform FootCS = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Foot);
			const FTransform BallCS = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Ball);
			// The shoe is built for a 13.5 cm ankle-to-ball foot: scale to this one, sole on the ground
			// under the ankle, pointing the way the foot points.
			const FVector Along = (BallCS.GetLocation() - FootCS.GetLocation()) * FVector(1.f, 1.f, 0.f);
			const float Scale = FMath::Clamp(Along.Size() / 13.5f, 0.8f, 1.25f);
			const FTransform ShoeCS(FRotator(0.f, Along.Rotation().Yaw - 90.f, 0.f), FVector(FootCS.GetLocation().X, FootCS.GetLocation().Y, 0.f), FVector(Scale * 1.04f, Scale, Scale));
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Body, NAME_None, RF_Transient);
			C->SetStaticMesh(Shoe);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetupAttachment(Body, FootName);
			C->SetRelativeTransform(ShoeCS.GetRelativeTransform(FootCS));
			C->RegisterComponent();
		}
	}
	// Hair, brows and lashes: no strand simulation (it trailed behind the head at driving speed), and
	// they update after physics has moved the car or the body this frame, never a frame late.
	TArray<UGroomComponent*> Grooms;
	MH->GetComponents(Grooms);
	for (UGroomComponent* G : Grooms)
	{
		G->SetEnableSimulation(false);
		G->SetTickGroup(TG_PostUpdateWork);
		G->AddTickPrerequisiteComponent(Body);
	}
	for (USkeletalMeshComponent* C : Meshes)
	{
		C->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		if (C != Body) { C->AddTickPrerequisiteComponent(Body); }
	}

	UHeistMetaHumanLink* Link = NewObject<UHeistMetaHumanLink>(Owner, NAME_None, RF_Transient);
	Link->RegisterComponent();
	Link->Init(Leader, MH, Body);
	UE_LOG(LogTemp, Display, TEXT("Heist: MetaHuman %s on %s"), *Who.ToString(), *Owner->GetName());
	return true;
}

FAnimInstanceProxy* UHeistFollowAnimInstance::CreateAnimInstanceProxy()
{
	return new FHeistFollowAnimProxy(this);
}

void FHeistFollowAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	bValid = false;
	const UHeistFollowAnimInstance* Inst = Cast<UHeistFollowAnimInstance>(InAnimInstance);
	const USkeletalMeshComponent* Src = Inst ? Inst->Source.Get() : nullptr;
	const USkeletalMeshComponent* Dst = InAnimInstance ? InAnimInstance->GetSkelMeshComponent() : nullptr;
	const USkeletalMesh* SrcMesh = Src ? Src->GetSkeletalMeshAsset() : nullptr;
	const USkeletalMesh* DstMesh = Dst ? Dst->GetSkeletalMeshAsset() : nullptr;
	if (!SrcMesh || !DstMesh) { return; }

	const FReferenceSkeleton& SrcRef = SrcMesh->GetRefSkeleton();
	const FReferenceSkeleton& DstRef = DstMesh->GetRefSkeleton();
	if (MappedSource.Get() != SrcMesh || MappedTarget.Get() != DstMesh)
	{
		MappedSource = SrcMesh;
		MappedTarget = DstMesh;
		TargetToSource.SetNumUninitialized(DstRef.GetNum());
		Mapped.SetNumZeroed(DstRef.GetNum());
		for (int32 i = 0; i < DstRef.GetNum(); ++i)
		{
			TargetToSource[i] = SrcRef.FindBoneIndex(DstRef.GetBoneName(i));
			Mapped[i] = TargetToSource[i] != INDEX_NONE ? 1 : 0;
		}
		PelvisIndex = DstRef.FindBoneIndex(TEXT("pelvis"));
		const int32 SrcPelvis = SrcRef.FindBoneIndex(TEXT("pelvis"));
		const float SrcZ = SrcPelvis != INDEX_NONE ? FAnimationRuntime::GetComponentSpaceTransformRefPose(SrcRef, SrcPelvis).GetLocation().Z : 0.f;
		const float DstZ = PelvisIndex != INDEX_NONE ? FAnimationRuntime::GetComponentSpaceTransformRefPose(DstRef, PelvisIndex).GetLocation().Z : 0.f;
		PelvisScale = SrcZ > 1.f ? DstZ / SrcZ : 1.f;
	}

	const TArray<FTransform>& Local = const_cast<USkeletalMeshComponent*>(Src)->GetBoneSpaceTransforms();
	if (Local.Num() != SrcRef.GetNum()) { return; }
	SourceRotations.SetNumUninitialized(DstRef.GetNum());
	for (int32 i = 0; i < DstRef.GetNum(); ++i)
	{
		SourceRotations[i] = Mapped[i] ? Local[TargetToSource[i]].GetRotation() : FQuat::Identity;
	}
	if (PelvisIndex != INDEX_NONE && Mapped[PelvisIndex]) { PelvisTranslation = Local[TargetToSource[PelvisIndex]].GetTranslation(); }
	bValid = true;
}

bool FHeistFollowAnimProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	if (!bValid) { return true; }
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	for (const FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
	{
		const int32 M = Bones.MakeMeshPoseIndex(I).GetInt();
		if (!Mapped.IsValidIndex(M) || !Mapped[M]) { continue; }
		FTransform& T = Output.Pose[I];
		T.SetRotation(SourceRotations[M]);
		if (M == PelvisIndex) { T.SetTranslation(PelvisTranslation * PelvisScale); }
	}
	return true;
}

UHeistMetaHumanLink::UHeistMetaHumanLink()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UHeistMetaHumanLink::Init(USkeletalMeshComponent* InLeader, AActor* InMetaHuman, USkeletalMeshComponent* InBody)
{
	Leader = InLeader;
	MetaHuman = InMetaHuman;
	Body = InBody;
	LeaderTick = Leader->VisibilityBasedAnimTickOption;
	// The leader must finish its pose before the MetaHuman copies it.
	PrimaryComponentTick.AddPrerequisite(Leader, Leader->PrimaryComponentTick);
	SetUseMetaHuman(true);
}

void UHeistMetaHumanLink::SetUseMetaHuman(bool bUse)
{
	if (!Leader || !MetaHuman || bUsing == (bUse ? 1 : 0)) { return; }
	bUsing = bUse ? 1 : 0;
	MetaHuman->SetActorHiddenInGame(!bUse);
	// bHiddenInGame, not bVisible: game code shows and hides the character with SetVisibility.
	Leader->SetHiddenInGame(bUse, false);
	Leader->VisibilityBasedAnimTickOption = bUse ? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones : LeaderTick;
}

void UHeistMetaHumanLink::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Leader || !MetaHuman) { return; }
	// GetVisibleFlag, not IsVisible: IsVisible is also false while we hide the leader in game.
	const bool bShown = Leader->GetVisibleFlag() && !GetOwner()->IsHidden();
	bool bNear = true;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			const float Limit = FarDistance * (bUsing == 1 ? 1.f : 0.9f);
			bNear = FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), Leader->GetComponentLocation()) < FMath::Square(Limit);
		}
	}
	// Hidden with the character (car seats, cut-aways) hides the MetaHuman too.
	SetUseMetaHuman(bShown && bNear);
}

void UHeistMetaHumanLink::EndPlay(const EEndPlayReason::Type Reason)
{
	if (MetaHuman) { MetaHuman->Destroy(); MetaHuman = nullptr; }
	if (Leader) { Leader->SetHiddenInGame(false, false); Leader->VisibilityBasedAnimTickOption = LeaderTick; }
	Super::EndPlay(Reason);
}
