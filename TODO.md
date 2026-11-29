# Sound

- I did not get any sound, just a click at each pass. Is the sound code correct or my se30 broken?
   -> The SE/30 is fine: the sound chip plays (5 beeps in probe 1). But the real chip never tells the ROM it has played its samples (neither its status nor its interrupt), so the ROM thinks it is dead and never plays the beep. LATER: work on the sound another time.
   -> The clicks between the probe's beeps: the chip switched on and off.
   -> Final ROM (M7, 0.7): the beep always plays, timed by the ROM itself, and the line gets a tick. Still LATER: the chip's speed and its interrupt are not checked.

# Ram

- Once the long test found a fault, Main RAM shows x on every pass, so the screen cannot tell whether a SIMM line came once or every time.

# VIA

* - "VIA1 ... clock 787 kHz": not the VIAs' clock but how fast the 68030 runs the ROM's timing loop (8058 on the SE/30, 8025 in MAME).
   -> LATER: it still gets a tick. Using the SE/30's figure would make MAME read 780 kHz instead.
