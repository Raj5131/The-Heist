#include "HeistSettings.h"

#include "Components/DirectionalLightComponent.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "RHI.h"
#include "RenderUtils.h"
#include "Scalability.h"

#define LOCTEXT_NAMESPACE "HeistSettings"

namespace
{
	const TCHAR* Section = TEXT("/Script/Heist.HeistSettings");

	/** Set a renderer variable above the project defaults (SetByCode outranks DefaultEngine.ini). */
	void SetCVar(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(*FString::SanitizeFloat(Value), ECVF_SetByCode);
		}
	}
}

FHeistSettings FHeistSettings::Load()
{
	FHeistSettings S;
	if (!GConfig) { return S; }
	int32 Graphics = -1;
	if (!GConfig->GetInt(Section, TEXT("Graphics"), Graphics, GGameUserSettingsIni))
	{
		// Older builds stored a 0-3 quality level; only Epic maps to the High preset.
		int32 OldQuality = 2;
		GConfig->GetInt(Section, TEXT("Quality"), OldQuality, GGameUserSettingsIni);
		Graphics = OldQuality >= 3 ? 1 : 0;
	}
	S.Graphics = Graphics == 1 ? EHeistGraphics::High : EHeistGraphics::Low;
	GConfig->GetInt(Section, TEXT("FrameLimit"), S.FrameLimit, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("VSync"), S.bVSync, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("MouseSensitivity"), S.MouseSensitivity, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("InvertY"), S.bInvertY, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("FieldOfView"), S.FieldOfView, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("ShowControls"), S.bShowControls, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("ShowFps"), S.bShowFps, GGameUserSettingsIni);
	S.FrameLimit = FMath::Clamp(S.FrameLimit, 0, 3);
	S.MouseSensitivity = FMath::Clamp(S.MouseSensitivity, 0.2f, 3.f);
	S.FieldOfView = FMath::Clamp(S.FieldOfView, 60.f, 110.f);
	return S;
}

void FHeistSettings::Save() const
{
	if (!GConfig) { return; }
	GConfig->SetInt(Section, TEXT("Graphics"), static_cast<int32>(Graphics), GGameUserSettingsIni);
	GConfig->RemoveKey(Section, TEXT("Quality"), GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("FrameLimit"), FrameLimit, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("VSync"), bVSync, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("MouseSensitivity"), MouseSensitivity, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("FieldOfView"), FieldOfView, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("ShowControls"), bShowControls, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("ShowFps"), bShowFps, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool FHeistSettings::SupportsLumen()
{
	return FDataDrivenShaderPlatformInfo::GetSupportsLumenGI(GMaxRHIShaderPlatform);
}

bool FHeistSettings::SupportsHardwareRayTracing()
{
	// Needs r.RayTracing in the project (shaders built for it) and a GPU/driver that supports it.
	return IsRayTracingEnabled();
}

void FHeistSettings::ApplyGraphics() const
{
	UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!GUS) { return; }
	const bool bHigh = Graphics == EHeistGraphics::High;

	// Engine scalability groups first: LOW keeps the tuned High tier with lighter effects and foliage,
	// HIGH uses Epic across the board.
	Scalability::FQualityLevels Q;
	Q.SetFromSingleQualityLevel(bHigh ? 3 : 2);
	if (!bHigh)
	{
		Q.EffectsQuality = 1;
		Q.FoliageQuality = 1;
		Q.GlobalIlluminationQuality = 1;
	}
	else
	{
		// Lumen's standard tier: most of Epic's look at a fraction of the cost on Apple GPUs.
		Q.GlobalIlluminationQuality = 2;
	}
	GUS->ScalabilityQuality = Q;
	static const float Limits[] = { 30.f, 60.f, 120.f, 0.f };
	GUS->SetFrameRateLimit(Limits[FrameLimit]);
	GUS->SetVSyncEnabled(bVSync);
	// Graphics only: ApplySettings would also re-apply the saved resolution and window mode,
	// overriding -windowed and the player's display choice.
	GUS->ApplyNonResolutionSettings();
	GUS->SaveSettings();

	// Renderer settings the scalability groups do not cover.
	SetCVar(TEXT("r.Shadow.Virtual.Enable"), 0.f);                      // cascaded shadow maps in both presets
	SetCVar(TEXT("r.Shadow.MaxCSMResolution"), bHigh ? 4096.f : 2048.f);
	SetCVar(TEXT("r.Shadow.CSM.MaxCascades"), bHigh ? 4.f : 3.f);
	SetCVar(TEXT("r.Shadow.RadiusThreshold"), bHigh ? 0.01f : 0.03f);   // small objects keep their shadows longer
	SetCVar(TEXT("r.ContactShadows"), bHigh ? 1.f : 0.f);
	SetCVar(TEXT("r.SSR.Quality"), bHigh ? 4.f : 2.f);
	SetCVar(TEXT("r.ViewDistanceScale"), bHigh ? 1.6f : 1.f);
	SetCVar(TEXT("r.SkylightIntensityMultiplier"), 1.f);
	SetCVar(TEXT("r.MaxAnisotropy"), bHigh ? 16.f : 8.f);
	SetCVar(TEXT("r.DistanceFieldAO"), 1.f);
	SetCVar(TEXT("r.FilmGrain"), 0.f);   // Epic scalability turns film grain on; the look doesn't use it
	// The Florida sun drives auto exposure to ~EV 14; shift Lumen's and the sky capture's cached
	// lighting range to [-5.5, 14.5] EV so bright exteriors are not clipped.
	SetCVar(TEXT("r.EyeAdaptation.CachedLightingPreExposure"), 6.5f);

	// Global illumination and reflections: Lumen on HIGH when the machine supports it (software
	// tracing; hardware ray tracing only if the project was built with it and the GPU has it).
	const bool bLumen = bHigh && SupportsLumen();
	SetCVar(TEXT("r.DynamicGlobalIlluminationMethod"), bLumen ? 1.f : 0.f);
	SetCVar(TEXT("r.ReflectionMethod"), bLumen ? 1.f : 2.f);
	SetCVar(TEXT("r.Lumen.HardwareRayTracing"), (bLumen && SupportsHardwareRayTracing()) ? 1.f : 0.f);
	UE_LOG(LogTemp, Display, TEXT("Heist: graphics preset %s (Lumen %d, hardware ray tracing %d)"),
		bHigh ? TEXT("HIGH") : TEXT("LOW"), bLumen ? 1 : 0, (bLumen && SupportsHardwareRayTracing()) ? 1 : 0);
}

void FHeistSettings::ApplyToWorld(UWorld* World) const
{
	if (!World) { return; }
	const bool bHigh = Graphics == EHeistGraphics::High;
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (!Sun) { continue; }
		// Detailed cascades near the player; distance-field shadows carry the towers' shadows beyond.
		Sun->SetDynamicShadowDistanceMovableLight(bHigh ? 20000.f : 12000.f);
		Sun->SetDynamicShadowCascades(bHigh ? 4 : 3);
		Sun->DistanceFieldShadowDistance = bHigh ? 100000.f : 60000.f;
		Sun->ContactShadowLength = bHigh ? 0.04f : 0.f;
		Sun->MarkRenderStateDirty();
	}
}

FText FHeistSettings::GraphicsName(EHeistGraphics G)
{
	return G == EHeistGraphics::High ? LOCTEXT("High", "HIGH") : LOCTEXT("Low", "LOW");
}

const TCHAR* FHeistSettings::FrameLimitName(int32 F)
{
	static const TCHAR* Names[] = { TEXT("30 FPS"), TEXT("60 FPS"), TEXT("120 FPS"), TEXT("Unlimited") };
	return Names[FMath::Clamp(F, 0, 3)];
}

#undef LOCTEXT_NAMESPACE
