#include "HeistGameMode.h"

#include "HeistSettings.h"
#include "HeistCampaignSubsystem.h"
#include "HeistDevShots.h"
#include "HeistMaps.h"
#include "SHeistStartScreen.h"
#include "HeistVaultBackdropActor.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/Package.h"
#include "Widgets/SWeakWidget.h"
#include "Framework/Application/SlateApplication.h"

AHeistGameMode::AHeistGameMode()
{
	// The front end is pure UI over a 3D backdrop, so there is no pawn.
	DefaultPawnClass = nullptr;
}

void AHeistGameMode::BeginPlay()
{
	Super::BeginPlay();
	FHeistSettings::Load().ApplyGraphics();   // the saved preset applies from the title screen on

	UGameInstance* GI = GetGameInstance();
	UHeistCampaignSubsystem* Campaign = GI ? GI->GetSubsystem<UHeistCampaignSubsystem>() : nullptr;
	if (!Campaign || !GEngine || !GEngine->GameViewport) { return; }
	Campaign->SetPendingWorldPackage(nullptr);

	// Spawn well above whatever the host level contains, inside the vault's own shroud.
	VaultBackdrop = GetWorld()->SpawnActor<AHeistVaultBackdropActor>(FVector(0.f, 0.f, 100000.f), FRotator::ZeroRotator);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0); PC && VaultBackdrop)
	{
		PC->SetViewTarget(VaultBackdrop);
	}
	ShowStartScreen();

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(StartScreen);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}

#if !UE_BUILD_SHIPPING
	// Run the front-end check once per launch, so a failed world load can never loop it.
	static bool bShotsStarted = false;
	if (HeistDevShots::IsEnabled() && !bShotsStarted) { bShotsStarted = true; RunFrontEndShots(); }
#endif
}

void AHeistGameMode::AddViewportWidget(const TSharedRef<SWidget>& Widget)
{
	if (!GEngine || !GEngine->GameViewport) { return; }
	if (Container.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Container.ToSharedRef());
	}
	Container = SNew(SWeakWidget).PossiblyNullContent(Widget);
	GEngine->GameViewport->AddViewportWidgetContent(Container.ToSharedRef(), 100);
}

void AHeistGameMode::ShowStartScreen()
{
	UGameInstance* GI = GetGameInstance();
	UHeistCampaignSubsystem* Campaign = GI ? GI->GetSubsystem<UHeistCampaignSubsystem>() : nullptr;
	if (!Campaign) { return; }
	StartScreen = SNew(SHeistStartScreen)
		.Campaign(TWeakObjectPtr<UHeistCampaignSubsystem>(Campaign))
		.VaultDuration(AHeistVaultBackdropActor::UnlockDuration)
		.WorldLoadProgress_Lambda([this]() { return GetWorldPrefetchProgress(); })
		.OnLoadingStarted(FSimpleDelegate::CreateWeakLambda(this, [this]()
		{
			if (VaultBackdrop) { VaultBackdrop->BeginUnlock(); }
			BeginWorldPrefetch();
		}))
		.OnEnterWorld(FSimpleDelegate::CreateUObject(this, &AHeistGameMode::EnterWorld));
	AddViewportWidget(StartScreen.ToSharedRef());
}

void AHeistGameMode::BeginWorldPrefetch()
{
	if (bPrefetchStarted) { return; }
	bPrefetchStarted = true;
	if (!FPackageName::DoesPackageExist(HeistMaps::PortAlamar))
	{
		UE_LOG(LogTemp, Error, TEXT("Heist: world map %s is missing. Run Tools/BuildPortAlamarLevel.py."), HeistMaps::PortAlamar);
		bPrefetchDone = true;
		return;
	}
	// The map itself is opened by LoadMap. Pre-loading its package here made LoadMap reject the
	// in-memory copy ("Failed to load package"), so the real loading work happens in the world,
	// where the loading card follows World Partition streaming.
	bPrefetchDone = true;
}

float AHeistGameMode::GetWorldPrefetchProgress() const
{
	if (!bPrefetchStarted) { return 0.f; }
	if (bPrefetchDone) { return 1.f; }
	const float Percent = GetAsyncLoadPercentage(FName(HeistMaps::PortAlamar));
	return Percent < 0.f ? 0.f : Percent / 100.f;
}

void AHeistGameMode::EnterWorld()
{
	UE_LOG(LogTemp, Display, TEXT("Heist: opening %s"), HeistMaps::PortAlamar);
	UGameplayStatics::OpenLevel(this, FName(HeistMaps::PortAlamar), true, HeistMaps::WorldGameOption);
}

#if !UE_BUILD_SHIPPING
void AHeistGameMode::RunFrontEndShots()
{
	// Driven by state, not fixed times, so a slow frame rate cannot desynchronise it.
	TSharedRef<FVector2D> PlayPos = MakeShared<FVector2D>(FVector2D::ZeroVector);
	const int32 Slot = HeistDevShots::SlotIndex();
	TSharedRef<HeistDevShots::FSequence> Seq = HeistDevShots::FSequence::Create(this);
	Seq->Wait(3.0f).Shot(TEXT("HeistTitle"))
	.Do([]() { HeistDevShots::FocusGameWindow(); })
	.Wait(0.3f)
	.Do([this, PlayPos]()
	{
		const TOptional<FVector2D> Center = StartScreen.IsValid() ? StartScreen->DevPlayButtonCenter() : TOptional<FVector2D>();
		UE_LOG(LogTemp, Display, TEXT("HeistShots: PLAY centre %s"), Center ? *Center->ToString() : TEXT("not found"));
		if (Center) { *PlayPos = *Center; HeistDevShots::HoverAt(*PlayPos); }
	})
	.Repeat(0.8f, [PlayPos]() { if (!PlayPos->IsZero()) { HeistDevShots::HoverAt(*PlayPos); } })
	.Do([this]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: PLAY hovered=%d"), StartScreen.IsValid() && StartScreen->DevIsPlayHovered()); })
	.Shot(TEXT("HeistPlayHover"))
	.Do([PlayPos]() { HeistDevShots::ClickAt(*PlayPos); })
	.WaitUntil([this]() { return StartScreen.IsValid() && StartScreen->DevIsOnSlots(); }, 5.f)
	.Wait(0.8f)
	.Do([this]()
	{
		UE_LOG(LogTemp, Display, TEXT("HeistShots: PLAY click %s; CONFIRM enabled before selecting=%d"),
			StartScreen.IsValid() && StartScreen->DevIsOnSlots() ? TEXT("opened the slots") : TEXT("did NOT open the slots"),
			StartScreen.IsValid() && StartScreen->DevIsConfirmEnabled());
	})
	.Shot(TEXT("HeistSlots"));
	if (FParse::Param(FCommandLine::Get(), TEXT("HeistTitleOnly")))
	{
		// The title screen only (Tools/Test/quicktitle.sh): Slot B selected, the delete dialog, cancel; with
		// -HeistDeleteSlotB it deletes Slot B for real (the script puts the saves back). Never Slot A.
		Seq->Do([this]() { if (StartScreen.IsValid()) { StartScreen->DevSelectSlot(1); } })
		.Wait(0.6f).Shot(TEXT("HeistSlotB"))
		.Do([this]() { if (StartScreen.IsValid()) { StartScreen->DevAskDelete(); } })
		.Wait(0.5f)
		.Do([this]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: delete dialog up=%d"), StartScreen.IsValid() && StartScreen->DevIsAskingDelete()); })
		.Shot(TEXT("HeistDeleteAsk"));
		if (FParse::Param(FCommandLine::Get(), TEXT("HeistDeleteSlotB")))
		{
			Seq->Do([this]() { if (StartScreen.IsValid()) { StartScreen->DevConfirmDelete(); } })
			.Wait(0.6f)
			.Do([this]()
			{
				const UHeistCampaignSubsystem* C = GetGameInstance()->GetSubsystem<UHeistCampaignSubsystem>();
				UE_LOG(LogTemp, Display, TEXT("HeistShots: check Slot B deleted: %s; Slot A still there: %s"), C && !C->HasSaveSlot(1) ? TEXT("ok") : TEXT("FAILED"), C && C->HasSaveSlot(0) ? TEXT("ok") : TEXT("FAILED"));
			})
			.Shot(TEXT("HeistAfterDelete"));
		}
		else
		{
			Seq->Do([this]() { if (StartScreen.IsValid()) { StartScreen->DevCancelDelete(); } }).Wait(0.4f).Shot(TEXT("HeistDeleteCancelled"));
		}
		Seq->Do([]() { FPlatformMisc::RequestExit(false); });
		Seq->Start();
		return;
	}
	Seq->Do([this, Slot]() { if (StartScreen.IsValid()) { StartScreen->DevSelectSlot(Slot); } })
	.Wait(0.6f)
	.Do([this]() { UE_LOG(LogTemp, Display, TEXT("HeistShots: CONFIRM enabled after selecting=%d"), StartScreen.IsValid() && StartScreen->DevIsConfirmEnabled()); })
	.Shot(TEXT("HeistSlotSelected"))
	.Do([this]() { if (StartScreen.IsValid()) { StartScreen->DevConfirm(); } })
	.Wait(1.6f).Shot(TEXT("HeistVaultOpening"))
	.Wait(2.4f).Shot(TEXT("HeistLoading"));
	Seq->Start();
}
#endif

void AHeistGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GEngine && GEngine->GameViewport && Container.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Container.ToSharedRef());
	}
	Container.Reset();
	StartScreen.Reset();
	Super::EndPlay(EndPlayReason);
}
