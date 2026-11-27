#!/bin/zsh
# Rebuild the vehicle collection end to end: textures, Blender meshes, Unreal import.
cd "/Users/ars/The Heist"
UE="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac"
date +%s > Saved/Agent/heartbeat
python3 Tools/Vehicles/MakeVehicleTextures.py
/Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/Vehicles/BuildVehicles.py -- ${@} 2>&1 | grep -E "VEHICLES_DONE|Error|Traceback" 
date +%s > Saved/Agent/heartbeat
"$UE/UnrealEditor-Cmd" "$PWD/Heist.uproject" -run=pythonscript -script="$PWD/Tools/Vehicles/ImportVehicles.py" -EnablePlugins=PythonScriptPlugin -unattended -nosplash -abslog="$PWD/Saved/Logs/ImportVehicles.txt" >/dev/null 2>&1
date +%s > Saved/Agent/heartbeat
grep "HEIST_VEH" Saved/Logs/ImportVehicles.txt | grep -v "LogInit" | tail -4
