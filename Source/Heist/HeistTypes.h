#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "HeistTypes.generated.h"

UENUM(BlueprintType)
enum class EHeistRole : uint8
{
	Mastermind, Hacker, Safecracker, Driver, Infiltrator, Muscle
};

UENUM(BlueprintType)
enum class EHeistMotive : uint8
{
	Money, Revenge, Redemption, Ideology, Debt, Fame
};

inline const TCHAR* HeistRoleName(EHeistRole Role)
{
	switch (Role)
	{
	case EHeistRole::Mastermind:  return TEXT("Mastermind");
	case EHeistRole::Hacker:      return TEXT("Hacker");
	case EHeistRole::Safecracker: return TEXT("Safecracker");
	case EHeistRole::Driver:      return TEXT("Driver");
	case EHeistRole::Infiltrator: return TEXT("Infiltrator");
	case EHeistRole::Muscle:      return TEXT("Muscle");
	}
	return TEXT("Unknown");
}

inline const TCHAR* HeistMotiveName(EHeistMotive Motive)
{
	switch (Motive)
	{
	case EHeistMotive::Money:      return TEXT("Money");
	case EHeistMotive::Revenge:    return TEXT("Revenge");
	case EHeistMotive::Redemption: return TEXT("Redemption");
	case EHeistMotive::Ideology:   return TEXT("A cause");
	case EHeistMotive::Debt:       return TEXT("Clearing a debt");
	case EHeistMotive::Fame:       return TEXT("Fame");
	}
	return TEXT("Unknown");
}

/** Static data for one recruitable character. Can also be imported from a DataTable. */
USTRUCT(BlueprintType)
struct FHeistMemberRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EHeistRole Role = EHeistRole::Infiltrator;
	/** What they tell the team. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EHeistMotive PublicMotive = EHeistMotive::Money;
	/** What they actually want. Hidden until the player finds out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EHeistMotive SecretMotive = EHeistMotive::Money;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 100)) int32 Skill = 50;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Cost = 1000;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 100)) int32 StartingTrust = 50;
	/** How easily they are pulled toward their secret motive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 100)) int32 Temptation = 30;
};

/** Runtime state for one character. */
USTRUCT(BlueprintType)
struct FHeistMemberState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName Id;
	UPROPERTY(BlueprintReadOnly) bool bRecruited = false;
	/** True once they have secretly turned on the player. */
	UPROPERTY(BlueprintReadOnly) bool bBetrayer = false;
	/** Player has learned this member's real motive. */
	UPROPERTY(BlueprintReadOnly) bool bSecretRevealed = false;
	/** Player has checked whether this member is compromised. */
	UPROPERTY(BlueprintReadOnly) bool bBetrayalKnown = false;
	/** How much this member trusts the player (0-100). */
	UPROPERTY(BlueprintReadOnly) int32 Trust = 50;
	/** How much they like each other member (0-100). */
	UPROPERTY(BlueprintReadOnly) TMap<FName, int32> Rapport;
};

/** One consequence of a decision. Leave names as NAME_None when unused. */
USTRUCT(BlueprintType)
struct FHeistEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName MemberId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 TrustDelta = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bRevealSecret = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName OtherMemberId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 RapportDelta = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 HeatDelta = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 PlanQualityDelta = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MoneyDelta = 0;
};

USTRUCT(BlueprintType)
struct FHeistChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Label;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MoneyCost = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FHeistEffect> Effects;
};

/** A strategic decision shown to the player. */
USTRUCT(BlueprintType)
struct FHeistDecisionRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Title;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Prompt;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FHeistChoice> Choices;
};

/** A place the crew can scout. Scouting is the abstract version of exploring. */
USTRUCT(BlueprintType)
struct FHeistLocation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ScoutCost = 300;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 PlanGain = 10;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 HeatGain = 5;
	/** If set, scouting here exposes this member's secret motive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName RevealsSecretOf;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Discovery;
};

USTRUCT(BlueprintType)
struct FHeistOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) bool bSuccess = false;
	UPROPERTY(BlueprintReadOnly) FString Title;
	UPROPERTY(BlueprintReadOnly) FString Body;
};
