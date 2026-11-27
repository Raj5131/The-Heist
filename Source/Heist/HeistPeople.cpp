#include "HeistPeople.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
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
		// The crowd.
		{ TEXT("Male_Adult_01"), false, 0, TEXT("casual"), nullptr },
		{ TEXT("Male_Adult_03"), false, 2, TEXT("smart"), nullptr },
		{ TEXT("Male_Adult_06"), false, 1, TEXT("casual"), nullptr },
		{ TEXT("Male_Adult_12"), false, 1, TEXT("street"), nullptr },
		{ TEXT("Male_Adult_13"), false, 2, TEXT("casual"), nullptr },
		{ TEXT("Male_Adult_14"), false, 2, TEXT("casual"), nullptr },
		{ TEXT("Male_Adult_17"), false, 0, TEXT("street"), nullptr },
		{ TEXT("Business_Male_05"), false, 1, TEXT("business"), nullptr },
		{ TEXT("Business_Male_07"), false, 1, TEXT("business"), nullptr },
		{ TEXT("Delivery_Male_01"), false, 1, TEXT("work"), nullptr },
		{ TEXT("Female_Adult_01"), true, 0, TEXT("casual"), nullptr },
		{ TEXT("Female_Adult_03"), true, 0, TEXT("casual"), nullptr },
		{ TEXT("Female_Adult_07"), true, 1, TEXT("casual"), nullptr },
		{ TEXT("Female_Adult_08"), true, 1, TEXT("casual"), nullptr },
		{ TEXT("Female_Adult_12"), true, 0, TEXT("street"), nullptr },
		{ TEXT("Female_Adult_17"), true, 0, TEXT("casual"), nullptr },
		{ TEXT("Female_Party_01"), true, 0, TEXT("party"), nullptr },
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
