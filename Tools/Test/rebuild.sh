#!/bin/zsh
# Import changed meshes, rebuild the map, rebuild HLODs, run the automated check. Logs in Saved/Logs.
cd "/Users/ars/The Heist"
UE="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac"
P="$PWD/Heist.uproject"
date +%s > Saved/Agent/heartbeat
if [ "$1" != "shotsonly" ]; then
[ "$1" != "noimport" ] && "$UE/UnrealEditor-Cmd" "$P" -run=pythonscript -script="$PWD/Tools/City/ImportCityAssets.py" -EnablePlugins=PythonScriptPlugin -unattended -nosplash -abslog="$PWD/Saved/Logs/ImportCity.txt" >/dev/null 2>&1
echo "import done $(grep -c IMPORT_DONE Saved/Logs/ImportCity.txt)"
[ "$1" != "noimport" ] && "$UE/UnrealEditor-Cmd" "$P" -run=pythonscript -script="$PWD/Tools/Vehicles/ImportVehicles.py" -EnablePlugins=PythonScriptPlugin -unattended -nosplash -abslog="$PWD/Saved/Logs/ImportVehicles.txt" >/dev/null 2>&1
echo "vehicles import done $(grep -c IMPORT_DONE Saved/Logs/ImportVehicles.txt)"
date +%s > Saved/Agent/heartbeat
"$UE/UnrealEditor-Cmd" "$P" -run=pythonscript -script="$PWD/Tools/City/BuildPortAlamar.py" -EnablePlugins=PythonScriptPlugin -unattended -nosplash -abslog="$PWD/Saved/Logs/BuildCity.txt" >/dev/null 2>&1
echo "map done $(grep -c BUILD_DONE Saved/Logs/BuildCity.txt)"
date +%s > Saved/Agent/heartbeat
"$UE/UnrealEditor-Cmd" "$P" /Game/Maps/PortAlamar -run=WorldPartitionBuilderCommandlet -Builder=WorldPartitionHLODsBuilder -AllowCommandletRendering -unattended -nosplash -abslog="$PWD/Saved/Logs/BuildHLOD.txt" >/dev/null 2>&1
echo "hlod: $(grep -o 'Built [0-9]* HLOD actors' Saved/Logs/BuildHLOD.txt)"
fi
date +%s > Saved/Agent/heartbeat
[ "$1" = "noshots" ] && exit 0
# Snapshot the owner's current saves (the check plays Mission 1 in Slot A) and put exactly those back afterwards.
SNAP="Saved/Agent/SaveSnapshot"; rm -rf "$SNAP"; mkdir -p "$SNAP"
cp Saved/SaveGames/*.sav "$SNAP"/ 2>/dev/null
rm -f Saved/Screenshots/MacEditor/*.png
"$UE/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$P" -game -HeistShots -windowed -ResX=1600 -ResY=900 -nosplash -abslog="$PWD/Saved/Logs/Shots.txt" >/dev/null 2>&1
date +%s > Saved/Agent/heartbeat
rm -f Saved/SaveGames/*.sav; cp "$SNAP"/*.sav Saved/SaveGames/ 2>/dev/null
echo "shots: $(grep -c 'HeistShots: captured' Saved/Logs/Shots.txt) captured; $(grep 'average fps' Saved/Logs/Shots.txt | grep -o 'fps.*')"
