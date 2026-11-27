#pragma once

#include "CoreMinimal.h"

/** Map and game-mode paths shared by the front end and the world. */
namespace HeistMaps
{
	inline const TCHAR* MainMenu = TEXT("/Game/Maps/MainMenu");
	/** The open-world city (World Partition). */
	inline const TCHAR* PortAlamar = TEXT("/Game/Maps/PortAlamar");
	inline const TCHAR* WorldGameOption = TEXT("game=/Script/Heist.HeistWorldGameMode");
	inline const TCHAR* MenuGameOption = TEXT("game=/Script/Heist.HeistGameMode");
}
