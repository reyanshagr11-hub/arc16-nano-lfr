# ARC-16 line follower for Arduino Nano

A simple line-following robot program for an Arduino Nano (ATmega328P), the 16-sensor ARC-16 bar and a TB6612FNG
motor driver. It follows a **dark line on a light floor**.

> **Status:** both sketches compile for the Nano. The follower is a port of our Arduino Mega version and has **not
> been run on a Nano robot yet**. Do the first run with the wheels off the ground.

| Folder | What it does |
|---|---|
| `arc16_nano_sensor_test/` | Shows the 16 sensors on the Serial Monitor. Run this first to check the wiring. |
| `arc16_nano_lfr/` | The line follower: calibrate, follow, search when the line is lost. |

## Wiring

| Nano | Goes to |
|---|---|
| A1, A5, A4, A3 | ARC-16 S0, S1, S2, S3 |
| A2 | ARC-16 E |
| A7 | ARC-16 SIG |
| D5, D7, D8 | TB6612 PWMA, AIN1, AIN2 (left motor) |
| D6, D9, D10 | TB6612 PWMB, BIN1, BIN2 (right motor) |
| D4 | TB6612 STBY |
| D2 | START button, other side to GND |
| D3 | CAL button, other side to GND |
| 5V, GND | ARC-16 power, TB6612 VCC and GND |

- A6 and A7 on a Nano can only read. Never put S0-S3 or E on them.
- The battery feeds TB6612 VM and a 5 V regulator, not the Nano's 5V pin directly. All grounds must be joined.

## First run

1. Upload `arc16_nano_sensor_test`, open the Serial Monitor at 115200, "Newline". Send `c` and slide the bar over the
   line for 5 s. Every sensor should show a range above 100.
2. Upload `arc16_nano_lfr`. In the IDE choose **Arduino Nano**, **ATmega328P** (or **Old Bootloader** if it fails).
3. Put the robot on the line and press CAL. It turns left and right for about 2.5 s. The Serial Monitor prints
   `CAL OK` and the LED stays on.
4. **Check left/right:** with the line under the robot's right side, the printed position must be **positive**.
   If it is negative, change `ARC_FLIP`.
5. With the wheels off the ground, press START. Both wheels should turn forwards. If one runs backwards, change
   `INV_LEFT` or `INV_RIGHT`.
6. Put it on the track and press START. Any button stops it.

## Tuning (top of `arc16_nano_lfr.ino`)

| Setting | Default | Meaning |
|---|---|---|
| `BASE` | 120 | Straight speed, 0-255 |
| `KP` | 4.0 | How hard it steers per mm of error. Too low: runs wide. Too high: wobbles. |
| `KD` | 25.0 | Damps the wobble |
| `PIVOT_IN`, `PIVOT_OUT` | -110, 150 | Wheel speeds while searching for a lost line |

Change one thing at a time. The defaults are only a starting point.

## Not included

No low-battery cutoff, run time limit, saved settings or special handling of crossings and gaps. Use a battery alarm
with LiPo or Li-ion packs, and note that the robot keeps searching until a button is pressed if it loses the line.

## Contributors
Reyansh Agrawal 
Vivaan Chugh 
Claudelius Maximus III (also known as 'Claude')
