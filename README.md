# String Art Machine

Too lazy or, like me, not talented enough to do art yourself? Let a machine do it for you, so you're never without a last-minute present.

A machine that turns a photo into string art. It winds one long black thread around 160 nails in a 32 cm circle, line by line, until the picture appears. You control it from your phone or computer in the browser.

> **Status: work in progress.** The parts are being printed. The firmware compiles and its calculations are tested on a PC, but it has not run on the real machine yet.

**Print files:** they will be on MakerWorld. The link follows here once the machine is built and tested.

*Deutsch: Die ausführliche [Bauanleitung](docs/bauanleitung_de.md) und der [Schaltplan](docs/verkabelung_de.svg) sind auf Deutsch dabei. Die Webseite der Maschine lässt sich zwischen Deutsch und Englisch umschalten.*

## What is in here

| Folder | Content |
|---|---|
| [firmware/stringart](firmware/stringart) | Arduino firmware for the ESP32-S3 with the web page |
| [software](software) | Two generators that turn a photo into a nail sequence: a web page and a Python script (both in German) |
| [docs](docs) | Wiring diagram in [English](docs/wiring_en.svg) and [German](docs/verkabelung_de.svg), detailed [building instructions in German](docs/bauanleitung_de.md) |

## How it works

- A stepper motor turns the board through a printed 8:1 gear.
- A small servo swings a sewing needle in and out between the nails and lays the thread around them.
- An ESP32-S3 runs both motors and hosts the web page on your own Wi-Fi.
- The nail template is reusable. It sets spacing, direction and tilt of every nail, and you lift it off before winding.

## Key data

|  |  |
|---|---|
| Picture | 32 cm nail circle, 160 nails |
| Base | 410 × 570 mm |
| Winding time | About 1 h 45 min for 3000 lines (calculated, not measured yet) |
| Printing | About 870 g PLA and 81 h on an Ender 3 S1 Plus, no supports (estimated by the slicer) |
| Print bed | The large gear is 243 × 243 mm. It does not fit on 180 mm or 220 mm beds. |
| Difficulty | Advanced: printing, sawing, drilling, wiring, uploading firmware |

## Please read before you start

- **Moving parts:** keep fingers, hair and loose clothing away from the gears and the needle. The needle is sharp. Do not leave the machine running unattended.
- **Emergency stop:** plug both power supplies into one switched power strip. The stop button on the web page only works while Wi-Fi is connected.
- **Electricity:** unplug everything before you change any wiring. Cut only the low-voltage cable of a power supply, never the mains side.
- **Two voltages:** 9 V must never touch the 5 V or 3.3 V side. It destroys the ESP32 and the servo.
- **No thread sensor:** the machine does not notice a broken thread. Check on it from time to time.
- **Web page:** it has no password. Anyone on your Wi-Fi can control the machine. The page is in English and German, the code comments are in German.
- **Heat:** PLA softens at about 55 °C. Keep the machine out of the sun and out of hot cars.

## Bill of materials

### Electronics

- 1 × ESP32-S3 dev board (N16R8, with header pins) and a USB data cable
- 1 × NEMA 17 stepper motor, 42 × 42 × 40 mm, 1.8°, 1.5 A, 5 mm shaft with a flat side
- 1 × TMC2209 driver module (StepStick) with heat sink
- 1 × MG90S servo, 180°, with horns and screws, body no larger than 23.3 × 12.4 mm
- 2 × capacitor 470 µF, at least 25 V
- 1 × resistor 10 kΩ
- 1 × breadboard, 400 points, plus jumper wires (30 male-male, 6 female-male)
- 1 × terminal strip, 4 poles
- 1 × power supply 9 V DC, 1 A (motor)
- 1 × USB charger 5 V, at least 2 A, and an old USB-A cable to cut (ESP32 and servo)
- 1 × power strip with a switch

### Hardware

- 2 × ball bearing 608-2RS
- 17 × screw M3 × 12 socket head and 9 × nut M3
- 3 × screw M3 × 40 socket head
- 5 × large washer M3, 9 mm outside
- 1 × hex bolt M8 × 40, threaded up to the head, and 1 × lock nut M8
- 21 × wood screw 4 × 20 mm, countersunk
- 4 × wood screw 3 × 12 mm, countersunk, pointed

### Wood, nails and thread

- Base board 410 × 570 mm, 18 mm plywood or MDF
- Picture board 360 × 360 mm, 12 mm poplar plywood (one per picture)
- Wood strip 25 × 30 mm, 1 m long (two feet of 490 mm)
- Beech dowel 8 mm, at least 25 cm long
- 180 × nail 1.4 × 25 mm, head no larger than 2.1 mm (160 for the picture, the rest for pinning the template and as spares)
- Black polyester sewing thread on a cone, size 120, up to 130 mm long and 90 mm wide
- White paper at least 34 cm wide, or matt white paint

### Small stuff

- 1 × steel sewing needle, 45 to 60 mm long, 0.8 to 1.5 mm thick
- 2 × large smooth paper clips (thread guides) and 1 × ballpoint pen spring (tensioner)
- 4 × stick-on felt or rubber feet, wood glue, super glue, cable ties, tape, sandpaper 120 and 240

### Tools

Jigsaw, hand saw, drill with 2.5, 4, 8, 10 and 12 mm bits, 2.5 mm hex key, 13 mm wrench, screwdriver, small hammer, pliers, file, wire stripper, clamps, multimeter. A soldering iron if your boards come without header pins.

## Assembly

This is the short version. The [German instructions](docs/bauanleitung_de.md) describe every step in detail.

1. **Base.** Cut the motor opening (48 × 52 mm, centred 45 mm from the rear edge). Clamp the drill guide to the front edge and drill the holes. Glue the two wood strips underneath, standing on their 25 mm side.
2. **Nut plates.** Press an M3 nut into each plate and glue both under the base.
3. **Motor.** Push the M8 bolt through the motor mount from below, fit the motor loosely with 4 × M3 × 12 and screw the mount to the base.
4. **Hub.** Join hub and large gear with 4 × M3 × 12 and nuts. Press in the two bearings by hand with the spacer sleeve between them.
5. **Gears.** Put the pinion on the flat of the motor shaft and secure it with an M3 × 12 screw and nut. Set the gear gap with a strip of paper, then tighten the motor.
6. **Turntable.** Add the printed washer and the M8 lock nut. The gear must turn freely without wobbling.
7. **Support arms.** Turn a 3 × 12 screw into each arm from below so that its tip sticks out 2 mm. Screw the four arms loosely to the gear.
8. **Tower.** Glue two 19 mm dowel pins into the foot. Clamp the needle upside down in the lever, eye at the bottom. Fit the lever, the servo, the paper clip guides and the thread tensioner.
9. **Box and spool stand.** Screw both to the base, one on each side of the tower.
10. **Picture board.** Cut the round board and cover it with white paper. Pin the ring to it, drive in the nails with the nail guide, then pull out the 8 pinning nails.

## Wiring

![Wiring diagram](docs/wiring_en.svg)

Check both supplies with a multimeter before you connect the ESP32. Always follow the labels printed on your own boards.
| From | To |
|---|---|
| 9 V plus | VM on the driver only |
| 5 V plus | 5V on the ESP32, red servo wire |
| 9 V minus, 5 V minus | Common GND: ESP32, both driver GND pins, brown servo wire |
| ESP32 3V3 | VIO, MS1 and MS2 on the driver |
| ESP32 GPIO 4 | STEP |
| ESP32 GPIO 5 | DIR |
| ESP32 GPIO 15 | EN, with the 10 kΩ resistor from EN to 3.3 V |
| ESP32 GPIO 16 | Orange servo wire |
| Capacitor 1 | Between VM and GND, right at the driver, stripe to GND |
| Capacitor 2 | Between 5 V and GND, stripe to GND |
| Motor | One coil to 1A and 1B, the other to 2A and 2B |

Set the motor current to about 0.5 A. On most modules with R110 resistors that is a Vref of 0.7 V. For other modules use the formula of the manufacturer. Never plug or unplug the motor while the power is on.

## Firmware

1. Download this repository (green "Code" button, "Download ZIP") and open the folder **firmware/stringart**.
2. Open **stringart.ino** in the Arduino IDE with the ESP32 boards package 3.x.
3. Enter your Wi-Fi name and password in **wlan.h**. Only 2.4 GHz works.
4. Choose the board "ESP32S3 Dev Module" and upload. Never connect the computer's USB cable and the power supplies at the same time.
5. Open **http://stringart.local** on a device in the same Wi-Fi. If that does not work, use the IP address from the serial monitor (115200 baud).

If you change the code and share it, put the placeholders back into **wlan.h** first. Otherwise your Wi-Fi password ends up online.

## Generators

- **Web page:** open [software/stringart-generator.html](software/stringart-generator.html) in a browser. It runs offline and your photo stays on your computer.
- **Python:** needs `numpy` and `Pillow`. Example: `python stringart.py photo.jpg --groesse 32`

## Your first picture

1. **Test the motor without a picture board.** With "+10 nails" the turntable must turn clockwise when seen from above. Otherwise reverse it on the web page, or the picture will be mirrored.
2. **Mount the board.** Press it onto the four screw tips, lift off the ring, then fix the tower with two M3 × 40 screws.
3. **Adjust the needle.** Set it vertical, then check that it swings through the gaps without touching a nail.
4. **Set the zero point.** Turn the board until the needle stands in the gap between the last nail and nail 0. Then run the measuring routine for the new board. Set the zero point again every time you switch the machine on.
5. **Make the nail sequence.** Create it from a photo with the included generator or on stringar.com, with 160 nails, and load the TXT file on the web page. High-contrast portraits on a plain background are a good start.
6. **Run 50 lines without thread.** If the needle touches anything, stop and correct it.
7. **Thread the machine.** The path is: cone, first guide, tensioner, second guide, lever, needle eye. Knot the thread to the start nail and wind 50 lines while watching.
8. **Wind the whole picture.** The web page shows the remaining time.

## Troubleshooting

| Problem | What to do |
|---|---|
| Picture is mirrored | Reverse the turntable direction at the bottom of the web page |
| Lines sag | Tighten the thread tensioner a little |
| Needle touches nails | Stop, straighten the nails, measure the board again |
| Needle catches the thread late in the picture | Increase the swing angle, 32° at most |
| Motor hums or stalls | Check the coil pairs and the motor current, check that the gears turn freely |
| Thread broke or power failed | Set the zero point again, enter the last good line and continue from there |
| stringart.local does not open | Use the IP address, check that both devices are in the same Wi-Fi and not in a guest network |

## Credits

- Designed with the help of AI (Claude).
- Parts of the web generator are based on [StringArtGenerator](https://github.com/halfmonty/StringArtGenerator) by halfmonty, [MIT License](software/LICENSE-StringArtGenerator.txt).
