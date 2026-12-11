# a race from power-on: READY, the countdown, the laps, her keys, the final lap, the finish and the cup
wav race.wav
wait 1500
shot ready.png
expect playing 1
expect state 0
expect count 4
wait 2400
shot count.png
expect state 0
wait 3500
expect state 1
expect lap 1
shot lap1.png
key w7 down
wait 60
key w7 up
tapkey w9
tapkey b3
wait 150
shot keys.png
expect keyglow12 >50
wait 36000
expect lap 2
shot lap2.png
tap HOME
wait 200
shot help.png
wait 6000
turn K1 2
wait 100
shot knob.png
wait 36000
shot lap3.png
expect lap 3
wait 26000
expect state >1
shot finish.png
wavstop
expect peak_db_max -0.2
expect peak_db_min -20
tap PLAY
wait 300
expect playing 0
shot paused.png
tap PLAY
wait 200
expect playing 1
