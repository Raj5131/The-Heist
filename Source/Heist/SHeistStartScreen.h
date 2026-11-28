#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class UHeistCampaignSubsystem;
class UTexture2D;
class SHeistLoadingScreen;

/**
 * Front end over the 3D vault:
 *   Title  - grunge "THE HEIST" logo, PLAY right below it, QUIT under that.
 *   Slots  - two large save-slot cards with the slot's progress; CONFIRM stays greyed
 *            out until one is selected.
 *   Loading- the vault opens, then a loading card with a progress bar takes over and
 *            OnEnterWorld fires once the world map can be opened.
 */
class SHeistStartScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistStartScreen) : _WorldLoadProgress(1.f) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UHeistCampaignSubsystem>, Campaign)
		/** Fired after CONFIRM, once the slot is active; the 3D vault starts opening. */
		SLATE_EVENT(FSimpleDelegate, OnLoadingStarted)
		/** Fired when the loading bar has reached the hand-off point: open the world. */
		SLATE_EVENT(FSimpleDelegate, OnEnterWorld)
		/** 0-1 progress of the world map prefetch, read while loading. */
		SLATE_ATTRIBUTE(float, WorldLoadProgress)
		SLATE_ARGUMENT(float, VaultDuration)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

	/** The share of the loading bar the front end fills before handing over to the world. */
	static constexpr float HandOffProgress = 0.35f;

#if !UE_BUILD_SHIPPING
	TOptional<FVector2D> DevPlayButtonCenter() const;
	bool DevIsOnSlots() const { return Page == EPage::Slots; }
	bool DevIsPlayHovered() const { const TSharedPtr<SWidget> P = PlayButton.Pin(); return P.IsValid() && P->IsHovered(); }
	void DevSelectSlot(int32 SlotIndex) { SelectSlot(SlotIndex); }
	bool DevIsConfirmEnabled() const { return SelectedSlot != INDEX_NONE; }
	void DevConfirm() { Confirm(); }
	void DevAskDelete() { AskDelete(); }
	void DevCancelDelete() { bAskDelete = false; }
	void DevConfirmDelete() { DeleteSelected(); }
	bool DevIsAskingDelete() const { return bAskDelete; }
#endif

private:
	enum class EPage : uint8 { Title, Slots, Loading };

	void ShowPage(EPage NewPage);
	void SelectSlot(int32 SlotIndex);
	void Confirm();
	TSharedRef<SWidget> MakeTitle();
	TSharedRef<SWidget> MakeTitlePage();
	TSharedRef<SWidget> MakeSlotsPage();
	TSharedRef<SWidget> MakeFooter();
	TSharedRef<SWidget> MakeButton(const FText& Label, TFunction<void()> Action, float Width, float Height, int32 FontSize, TAttribute<bool> Enabled = true, bool bDanger = false);
	/** Delete save: asks first (an overlay with DELETE and CANCEL), then rebuilds the cards. */
	void AskDelete();
	void DeleteSelected();
	void RebuildCards();
	TSharedRef<SWidget> MakeDeleteDialog();
	bool CanDeleteSelected() const;
	TSharedRef<SWidget> MakeSlotCard(int32 SlotIndex);

	float PageAlpha(EPage ForPage) const;
	float TitleAlpha() const;
	FSlateRenderTransform TitleTransform() const;
	float LoadingTarget() const;

	TWeakObjectPtr<UHeistCampaignSubsystem> Campaign;
	FSimpleDelegate OnLoadingStarted;
	FSimpleDelegate OnEnterWorld;
	TAttribute<float> WorldLoadProgress;
	float VaultDuration = 3.2f;

	TWeakPtr<SWidget> PlayButton;
	TSharedPtr<SHeistLoadingScreen> LoadingCard;
	TStrongObjectPtr<UTexture2D> TitleTexture;
	TStrongObjectPtr<UTexture2D> VignetteTexture;
	FSlateBrush TitleBrush;
	FSlateBrush VignetteBrush;
	FButtonStyle ButtonStyle;
	FButtonStyle CardStyle;
	FSlateBrush CardBrush;
	FSlateBrush CardHoverBrush;
	FSlateBrush CardSelectedBrush;

	EPage Page = EPage::Title;
	int32 SelectedSlot = INDEX_NONE;
	FText LoadingSubheading;
	float Elapsed = 0.f;
	float PageElapsed = 0.f;
	bool bHandedOff = false;
	bool bAskDelete = false;
	TSharedPtr<class SBox> CardsHost;
};
