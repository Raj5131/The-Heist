#include "HeistSettings.h"

#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* Section = TEXT("/Script/Heist.HeistSettings");
}

FHeistSettings FHeistSettings::Load()
{
	FHeistSettings S;
	if (!GConfig) { return S; }
	GConfig->GetInt(Section, TEXT("Quality"), S.Quality, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("FrameLimit"), S.FrameLimit, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("VSync"), S.bVSync, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("MouseSensitivity"), S.MouseSensitivity, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("InvertY"), S.bInvertY, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("FieldOfView"), S.FieldOfView, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("ShowControls"), S.bShowControls, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("ShowFps"), S.bShowFps, GGameUserSettingsIni);
	S.Quality = FMath::Clamp(S.Quality, 0, 3);
	S.FrameLimit = FMath::Clamp(S.FrameLimit, 0, 3);
	S.MouseSensitivity = FMath::Clamp(S.MouseSensitivity, 0.2f, 3.f);
	S.FieldOfView = FMath::Clamp(S.FieldOfView, 60.f, 110.f);
	return S;
}

void FHeistSettings::Save() const
{
	if (!GConfig) { return; }
	GConfig->SetInt(Section, TEXT("Quality"), Quality, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("FrameLimit"), FrameLimit, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("VSync"), bVSync, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("MouseSensitivity"), MouseSensitivity, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("FieldOfView"), FieldOfView, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("ShowControls"), bShowControls, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("ShowFps"), bShowFps, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FHeistSettings::ApplyGraphics() const
{
	UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!GUS) { return; }
	static const float Limits[] = { 30.f, 60.f, 120.f, 0.f };
	GUS->SetOverallScalabilityLevel(Quality);
	GUS->SetFrameRateLimit(Limits[FrameLimit]);
	GUS->SetVSyncEnabled(bVSync);
	// Graphics only: ApplySettings would also re-apply the saved resolution and window mode,
	// overriding -windowed and the player's display choice.
	GUS->ApplyNonResolutionSettings();
	GUS->SaveSettings();
}

const TCHAR* FHeistSettings::QualityName(int32 Q)
{
	static const TCHAR* Names[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
	return Names[FMath::Clamp(Q, 0, 3)];
}

const TCHAR* FHeistSettings::FrameLimitName(int32 F)
{
	static const TCHAR* Names[] = { TEXT("30 FPS"), TEXT("60 FPS"), TEXT("120 FPS"), TEXT("Unlimited") };
	return Names[FMath::Clamp(F, 0, 3)];
}
