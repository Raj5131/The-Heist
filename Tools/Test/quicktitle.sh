#!/bin/zsh
# The title screen only: screenshots of the title, the slots and the delete dialog (Saved/Screenshots).
# Never loads or deletes Slot A. "-HeistDeleteSlotB" also deletes Slot B; the saves are put back after.
cd "/Users/ars/The Heist"
UE="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac"
SNAP="Saved/TestSaveSnapshot"; rm -rf "$SNAP"; mkdir -p "$SNAP"; cp -p Saved/SaveGames/*.sav "$SNAP"/ 2>/dev/null
rm -f Saved/Screenshots/MacEditor/*.png
"$UE/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Heist.uproject" -game -HeistShots -HeistTitleOnly $@ -windowed -ResX=1600 -ResY=900 -nosplash -abslog="$PWD/Saved/Logs/Title.txt" >/dev/null 2>&1
rm -f Saved/SaveGames/*.sav; cp -p "$SNAP"/*.sav Saved/SaveGames/ 2>/dev/null
grep "HeistShots:" Saved/Logs/Title.txt | grep -v captured
