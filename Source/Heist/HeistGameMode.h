#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HeistGameMode.generated.h"

class SHeistStartScreen;
class SWidget;
class AHeistVaultBackdropActor;

/**
 * Front-end game mode (main menu map): the 3D vault, the title, the save slots and the
 * first part of the loading screen. After CONFIRM it prefetches the world map and opens it
 * with AHeistWorldGameMode. Set as the project's default game mode in DefaultEngine.ini.
 */
UCLASS()
class HEIST_API AHeistGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHeistGameMode();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ShowStartScreen();
	void BeginWorldPrefetch();
	float GetWorldPrefetchProgress() const;
	void EnterWorld();
	void AddViewportWidget(const TSharedRef<SWidget>& Widget);
#if !UE_BUILD_SHIPPING
	void RunFrontEndShots();
#endif

	TSharedPtr<SHeistStartScreen> StartScreen;
	TSharedPtr<SWidget> Container;
	UPROPERTY() AHeistVaultBackdropActor* VaultBackdrop;
	bool bPrefetchStarted = false;
	bool bPrefetchDone = false;
};
