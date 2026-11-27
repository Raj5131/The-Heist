#pragma once

#include "CoreMinimal.h"

/**
 * Player settings, stored in GameUserSettings.ini next to the engine's own graphics
 * settings so they survive restarts and are shared by both save slots.
 */
struct FHeistSettings
{
	/** 0 Low, 1 Medium, 2 High, 3 Epic (engine scalability). */
	int32 Quality = 2;
	/** 0 = 30, 1 = 60, 2 = 120, 3 = unlimited. */
	int32 FrameLimit = 1;
	bool bVSync = true;
	float MouseSensitivity = 1.f;
	bool bInvertY = false;
	float FieldOfView = 80.f;
	bool bShowControls = true;
	bool bShowFps = false;

	static FHeistSettings Load();
	void Save() const;
	/** Pushes graphics settings to the engine (scalability, frame cap, vsync). */
	void ApplyGraphics() const;

	static const TCHAR* QualityName(int32 Q);
	static const TCHAR* FrameLimitName(int32 F);
};
