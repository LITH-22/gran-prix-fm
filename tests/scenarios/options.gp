# the OPTIONS menu: HOME held opens it, SELECT moves, PRESETS changes. ENDLESS, a fixed tempo, kept over a reboot
wait 1500
press HOME
wait 800
release HOME
wait 100
expect menu 1
expect menuitem 0
shot menu.png
# COLORS (the third line): STYLE, then the presets round and round
spin SELECT 2
expect menuitem 2
spin PRESET 2
wait 300
expect colors 2
shot colors.png
spin PRESET -3
expect colors 6
spin PRESET 1
expect colors 0
spin SELECT -2
expect menuitem 0
# MODE: ENDLESS. The tune starts again, at once (ENDLESS counts down only the first time)
spin PRESET 1
wait 400
expect setmode 1
expect mode 1
expect laps 0
expect state 1
# up one, round to TEMPO (the last line): from AUTO (144 BPM, 145 the nearest), five up: 170 BPM
spin SELECT -1
expect menuitem 7
spin PRESET 5
wait 300
expect tempo 21
expect bpm 170
shot menu-tempo.png
# HOME tapped: closed
tap HOME
wait 200
expect menu 0
wait 15000
expect state 1
expect mode 1
shot endless.png
# SAVE held: saved now
press SAVE
wait 800
release SAVE
wait 300
expect store_writes >0
reboot
wait 2000
expect setmode 1
expect mode 1
expect tempo 21
# back to a race, and the countdown off: the next race starts straight in
press HOME
wait 800
release HOME
spin PRESET 1
wait 300
expect mode 0
spin SELECT 5
expect menuitem 5
spin PRESET 1
expect countdown 0
tap HOME
spin SELECT 1
wait 400
expect race 2
expect state 1
