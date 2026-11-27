#!/bin/zsh
# FetchRocketbox.sh : downloads the Rocketbox people and clips the game uses into ArtSource/Characters/Rocketbox/_raw (~2.5 GB, MIT licence)
DEST="${1:-$(cd "$(dirname "$0")/../.." && pwd)/ArtSource/Characters/Rocketbox/_raw}"; mkdir -p $DEST/avatars $DEST/anims
R=https://raw.githubusercontent.com/microsoft/Microsoft-Rocketbox/master
AV=(Adults/Male_Adult_01 Adults/Male_Adult_03 Adults/Male_Adult_04 Adults/Male_Adult_06 Adults/Male_Adult_08 Adults/Male_Adult_09 Adults/Male_Adult_10 Adults/Male_Adult_12 Adults/Male_Adult_13 Adults/Male_Adult_16 Adults/Male_Adult_17 Professions/Business_Male_01 Professions/Business_Male_04 Professions/Business_Male_05 Professions/Business_Male_07 Professions/Delivery_Male_01 Professions/Security_Male_01 Adults/Male_Adult_14
Adults/Female_Adult_01 Adults/Female_Adult_03 Adults/Female_Adult_05 Adults/Female_Adult_07 Adults/Female_Adult_08 Adults/Female_Adult_11 Adults/Female_Adult_12 Adults/Female_Adult_17 Adults/Female_Party_01 Professions/Business_Female_01 Professions/Business_Female_02 Professions/Medical_Female_01)
for a in $AV; do
  n=${a##*/}; mkdir -p $DEST/avatars/$n
  curl -sfL -o $DEST/avatars/$n/$n.fbx "$R/Assets/Avatars/$a/Export/$n.fbx" || echo "FAIL $n fbx"
  for t in $(gh api "repos/microsoft/Microsoft-Rocketbox/contents/Assets/Avatars/$a/Textures" --jq '.[].name'); do
    curl -sfL -o "$DEST/avatars/$n/$t" "$R/Assets/Avatars/$a/Textures/$t" || echo "FAIL $n $t"
  done
  echo "got $n"
done
AN=(m_walk_neutral_01 m_walk_neutral_02 m_walk_stroll_01 m_walk_slow_01 m_walk_fast_01 m_run_neutral_01 m_run_fast_01 m_idle_neutral_01 m_idle_neutral_02 m_idle_look_around_01 m_idle_look_around_02 m_idle_waiting_01 m_idle_breathe_01 m_turn_left_90 m_turn_right_90 m_turn_left_180
f_walk_neutral_01 f_walk_neutral_02 f_walk_stroll_01 f_walk_slow_01 f_walk_fast_01 f_run_neutral_01 f_run_fast_01 f_idle_neutral_01 f_idle_neutral_02 f_idle_look_around_01 f_idle_look_around_02 f_idle_waiting_01 f_idle_breathe_01 f_turn_left_90 f_turn_right_90 f_turn_left_180 m_sit_stand_up_chair_left f_sit_stand_up_chair_left)
for a in $AN; do
  case $a in *walk*|*run*) v=xy;; *turn*|*sit_stand*) v=xyz;; *) v=static;; esac
  curl -sfL -o "$DEST/anims/$a.fbx" "$R/Assets/Animations/all_animations_max_motextr_$v/$a.max.fbx" || echo "FAIL anim $a"
done
echo DONE
