#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

/**
 * Dev-only automated visual check (`-HeistShots`). A sequence of waits, actions and
 * screenshots driven by state rather than fixed timers, so a slow frame rate (the game
 * runs at a few fps when launched from a background shell) cannot desynchronise it.
 * Images land in Saved/Screenshots/<Platform>/, results in the log as "HeistShots:" lines.
 */
namespace HeistDevShots
{
	inline bool IsEnabled() { return FParse::Param(FCommandLine::Get(), TEXT("HeistShots")); }

	/** -HeistSlot=B makes the check use Slot B (default A). */
	inline int32 SlotIndex()
	{
		FString Slot;
		return FParse::Value(FCommandLine::Get(), TEXT("HeistSlot="), Slot) && Slot.StartsWith(TEXT("B")) ? 1 : 0;
	}

	inline FPointerEvent Pointer(const FVector2D& Pos, FKey Button = EKeys::Invalid)
	{
		FSlateApplication& App = FSlateApplication::Get();
		TSet<FKey> Pressed;
		if (Button.IsValid()) { Pressed.Add(Button); }
		return FPointerEvent(App.GetUserIndexForMouse(), FSlateApplicationBase::CursorPointerIndex, Pos, Pos, Pressed, Button, 0.f, FModifierKeysState());
	}

	inline void HoverAt(const FVector2D& Pos)
	{
		FSlateApplication::Get().SetCursorPos(Pos);
		FSlateApplication::Get().ProcessMouseMoveEvent(Pointer(Pos));
	}

	inline void ClickAt(const FVector2D& Pos)
	{
		FSlateApplication& App = FSlateApplication::Get();
		App.ProcessMouseButtonDownEvent(nullptr, Pointer(Pos, EKeys::LeftMouseButton));
		App.ProcessMouseButtonUpEvent(Pointer(Pos, EKeys::LeftMouseButton));
	}

	/** A window launched from a shell can open behind others; the OS then sends it no input. */
	inline void FocusGameWindow()
	{
		FPlatformApplicationMisc::ActivateApplication();
		if (TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr)
		{
			Window->HACK_ForceToFront();
			FSlateApplication::Get().SetAllUserFocusToGameViewport();
		}
	}

	inline void Shot(const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(Name, true, false);
		UE_LOG(LogTemp, Display, TEXT("HeistShots: captured %s"), *Name);
	}

	class FSequence : public TSharedFromThis<FSequence>
	{
	public:
		static TSharedRef<FSequence> Create(const UObject* InOwner)
		{
			TSharedRef<FSequence> S = MakeShared<FSequence>();
			S->Owner = InOwner;
			return S;
		}

		FSequence& Wait(float Seconds) { Steps.Add({ Seconds, nullptr, nullptr, nullptr }); return *this; }
		FSequence& Do(TFunction<void()> Fn) { Steps.Add({ 0.f, MoveTemp(Fn), nullptr, nullptr }); return *this; }
		FSequence& Shot(const TCHAR* Name) { const FString N = Name; return Do([N]() { HeistDevShots::Shot(N); }).Wait(0.25f); }
		/** Calls Fn every frame for Seconds. */
		FSequence& Repeat(float Seconds, TFunction<void()> Fn) { Steps.Add({ Seconds, nullptr, nullptr, MoveTemp(Fn) }); return *this; }
		/** Waits until Cond is true (or Timeout passes, which is logged). */
		FSequence& WaitUntil(TFunction<bool()> Cond, float Timeout) { Steps.Add({ Timeout, nullptr, MoveTemp(Cond), nullptr }); return *this; }

		void Start()
		{
			TSharedRef<FSequence> Self = AsShared();
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Self](float Dt) { return Self->Tick(Dt); }));
		}

	private:
		struct FStep { float Seconds; TFunction<void()> Fn; TFunction<bool()> Cond; TFunction<void()> EveryFrame; };

		bool Tick(float Dt)
		{
			if (!Owner.IsValid()) { return false; } // map changed: the next map runs its own sequence
			// Clamp so a single long hitch (shader compile, map load) cannot skip a whole wait.
			StepTime += FMath::Min(Dt, 0.1f);
			while (Steps.IsValidIndex(Index))
			{
				FStep& S = Steps[Index];
				if (S.Fn) { S.Fn(); }
				else if (S.Cond)
				{
					if (!S.Cond())
					{
						if (StepTime < S.Seconds) { return true; }
						UE_LOG(LogTemp, Warning, TEXT("HeistShots: wait %d timed out after %.1fs"), Index, S.Seconds);
					}
				}
				else
				{
					if (S.EveryFrame) { S.EveryFrame(); }
					if (StepTime < S.Seconds) { return true; }
				}
				++Index;
				StepTime = 0.f;
			}
			return false;
		}

		TWeakObjectPtr<const UObject> Owner;
		TArray<FStep> Steps;
		int32 Index = 0;
		float StepTime = 0.f;
	};
}

#endif
