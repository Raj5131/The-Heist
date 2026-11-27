#!/bin/zsh
# Rebuild the people: Blender conversion (bodies + mocap clips), then the Unreal import and the
# procedural clips (crouch, swim, car seats and doors). Needs ArtSource/Characters/Rocketbox/_raw
# (Tools/Characters/FetchRocketbox.sh). Logs in Saved/Logs/People.txt and Anims.txt.
cd "/Users/ars/The Heist"
UE="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac"
B=/Applications/Blender.app/Contents/MacOS/Blender
if [ "$1" != "importonly" ]; then
  $B -b --factory-startup -P Tools/Characters/BuildPeople.py -- people 2>&1 | grep "HEIST_PEOPLE"
  $B -b --factory-startup -P Tools/Characters/BuildPeople.py -- anims 2>&1 | grep -c "HEIST_PEOPLE anim"
fi
"$UE/UnrealEditor-Cmd" "$PWD/Heist.uproject" -run=pythonscript -script="$PWD/Tools/Characters/ImportPeople.py" -EnablePlugins=PythonScriptPlugin -AllowCommandletRendering -unattended -nosplash -abslog="$PWD/Saved/Logs/People.txt" >/dev/null 2>&1
grep "IMPORT_DONE" Saved/Logs/People.txt | tail -1
"$UE/UnrealEditor-Cmd" "$PWD/Heist.uproject" -run=pythonscript -script="$PWD/Tools/Anims/BuildMannequinAnims.py" -EnablePlugins=PythonScriptPlugin -unattended -nosplash -abslog="$PWD/Saved/Logs/Anims.txt" >/dev/null 2>&1
grep -c "ANIMS_DONE" Saved/Logs/Anims.txt
