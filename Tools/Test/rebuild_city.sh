#!/bin/zsh
# Rebuild the whole city: textures, Blender (city), then rebuild.sh noshots (import, vehicles, map, HLOD).
cd "/Users/ars/The Heist"
date +%s > Saved/Agent/heartbeat
python3 Tools/City/MakeCityTextures.py > Saved/Logs/CityTextures.out 2>&1 && echo "textures ok"
/Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/City/BuildCity.py > Saved/Logs/BlenderCity.out 2>&1
grep -E "parked cars converted|Traceback|Error" Saved/Logs/BlenderCity.out | head -5
python3 Tools/City/MakeGameMap.py > /dev/null 2>&1
python3 Tools/City/MakeTrafficNet.py ${HEIST_TRAFFIC_ARGS}
Tools/Test/rebuild.sh noshots
echo "REBUILD_CITY_DONE"
