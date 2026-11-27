#pragma once

#include "CoreMinimal.h"

class UWorld;

/** The two graphics presets the player chooses between. */
enum class EHeistGraphics : uint8
{
	/** The tuned default: the current lighting and shadows, performance first. */
	Low = 0,
	/** Epic scalability, sharper and longer shadows, contact shadows, better reflections, longer view
	 *  distance, and Lumen global illumination and reflections where the hardware supports them. */
	High = 1,
};

/**
 * Player settings, stored in GameUserSettings.ini next to the engine's own graphics
 * settings so they survive restarts and are shared by both save slots.
 */
struct FHeistSettings
{
	EHeistGraphics Graphics = EHeistGraphics::Low;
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
	/** Pushes the graphics preset to the engine: scalability, renderer settings, frame cap, vsync. */
	void ApplyGraphics() const;
	/** Per-world parts of the preset (the sun's shadow distances and contact shadows). */
	void ApplyToWorld(UWorld* World) const;

	/** True when this machine can run Lumen (software ray tracing through distance fields). */
	static bool SupportsLumen();
	/** True when hardware ray tracing is both built into the project and available on this GPU. */
	static bool SupportsHardwareRayTracing();

	static FText GraphicsName(EHeistGraphics G);
	static const TCHAR* FrameLimitName(int32 F);
};
