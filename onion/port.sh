#!/bin/sh
# Standalone Ports Script Template

# main configuration :
GameName="Anger of Stick 2"
GameDir="AngerOfStick2"
GameExecutable="launch.sh"
GameDataFile="game.apk"

# additional configuration
# The game writes to Onion's audio server, so it must keep running. launch.sh sets the CPU governor.
KillAudioserver=0
PerformanceMode=0

# specific to this port :
Arguments=""
touch /tmp/disable_menu_button    # MENU opens the game's own settings

# running command line :
/mnt/SDCARD/Emu/PORTS/launch_standalone.sh "$GameName" "$GameDir" "$GameExecutable" "$Arguments" "$GameDataFile" "$KillAudioserver" "$PerformanceMode"

rm -f /tmp/disable_menu_button
