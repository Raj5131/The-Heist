#!/bin/zsh
# Quick in-game check of named sections: Saved/Agent/quickshots.sh admin,vehicles [extra args]
# Starts straight in PortAlamar (-HeistSkipFront: no save slot, saving is off), runs only those
# sections of the automated check, logs to Saved/Logs/Quick.txt, screenshots in Saved/Screenshots.
cd "/Users/ars/The Heist"
UE="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac"
date +%s > Saved/Agent/heartbeat
SNAP="Saved/Agent/SaveSnapshot"; rm -rf "$SNAP"; mkdir -p "$SNAP"; cp Saved/SaveGames/*.sav "$SNAP"/ 2>/dev/null
rm -f Saved/Screenshots/MacEditor/*.png
"$UE/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Heist.uproject" /Game/Maps/PortAlamar -game -HeistSkipFront -HeistShots -HeistOnly="$1" ${@:2} -windowed -ResX=1600 -ResY=900 -nosplash -abslog="$PWD/Saved/Logs/Quick.txt" >/dev/null 2>&1
rm -f Saved/SaveGames/*.sav; cp "$SNAP"/*.sav Saved/SaveGames/ 2>/dev/null
date +%s > Saved/Agent/heartbeat
grep "HeistShots:" Saved/Logs/Quick.txt | grep -v captured
grep -c "HeistShots: captured" Saved/Logs/Quick.txt
