# Word Clock

A large physical word clock driven by an Arduino Nano, two NeoPixel LED strips, and a DS1307 real-time clock module. The clock displays the time in plain English words — "It is about quarter past three afternoon Thursday" — with animated colour effects, a full mode menu, and automatic hour celebrations.

---

## Hardware

| Component | Detail |
|---|---|
| Microcontroller | Arduino Nano |
| Real-time clock | DS1307 (I²C, address 0x68) |
| RGBW LED strip | 115 pixels, pin D5, NEO_GRBW |
| RGB LED strip | 63 pixels, pin D6, NEO_GRB |
| Button — UP | D2, active LOW (INPUT_PULLUP) |
| Button — MID | D4, active LOW (INPUT_PULLUP) |
| Button — DOWN | D3, active LOW (INPUT_PULLUP) |

> **Note:** The W (white) channel of the RGBW strip is never used. All colours — including white — are rendered through the RGB channels only, so both strips behave consistently.

---

## How the time display works

The clock reads the RTC every loop and redraws the display whenever the minute changes. The time is expressed in five-minute bands with natural qualifiers for the minutes in between:

| Minute offset within band | Words added |
|---|---|
| :00 exactly | *(none — clean band)* |
| :01 | "just after …" |
| :02, :03 | "about …" |
| :04 | "almost …" |

So for example:
- 08:00 → **It is eight o'clock morning Thursday**
- 08:06 → **It is about five past eight morning Thursday**
- 08:14 → **It is almost quarter past eight morning Thursday**
- 08:30 → **It is half past eight morning Thursday**
- 08:47 → **It is about quarter to nine morning Thursday**

Midnight and midday are handled specially — "twelve o'clock" becomes **Midnight** or **Midday** respectively.

The period of day (morning / afternoon / evening) is shown alongside the hour, except at midnight and midday where it would be redundant.

### Colour explosion on the hour

Whenever the hour changes — in normal clock mode, rainbow clock mode, or night mode — a radial colour burst fires outward from the centre of the clock face for 1.5 seconds before the new time is displayed. This happens automatically with no button press needed.

---

## Buttons

Three buttons control the clock. All button reads are non-blocking — debounced using `millis()` with no `delay()` calls — so the clock display and RTC polling are never interrupted.

| Button | Pin | Normal press | Long press (≥ 1 second) |
|---|---|---|---|
| UP | D2 | Scroll menu up / increment value | — |
| MID | D4 | Select / accept | **Open menu** |
| DOWN | D3 | Scroll menu down / decrement value | — |

---

## Accessing the menu

**Long-press the MID button (D4) for one second.**

The display will clear and flash the word **"one"**, indicating menu slot 1 is highlighted. Use UP and DOWN to scroll through the six slots — the flashing word changes to **one, two, three, four, five, six** as you scroll. The menu wraps around at both ends.

**Short-press MID** to enter the highlighted mode.

If no button is pressed for **10 seconds** the menu times out and the clock resumes normally.

---

## Modes

### Mode One — Demo

Runs seven animations in sequence, approximately three seconds each, then returns to the normal clock automatically. No button input is needed.

| # | Animation |
|---|---|
| 1 | Rainbow swipe up |
| 2 | Swipe right (green) |
| 3 | Colour explosion |
| 4 | Rainbow spiral |
| 5 | Meteor shower |
| 6 | Twinkle stars |
| 7 | Colour chase |

All animations use the physical pixel coordinates of the clock face so effects travel correctly across the actual layout.

---

### Mode Two — Countdown

Lights the words **ten, nine, eight … one** in sequence, one per second, in the currently selected colour. Returns to the clock automatically when complete. No button input is needed.

---

### Mode Three — Colour picker

Cycles through 20 preset colours using UP and DOWN. The current time is shown in the candidate colour as you scroll so you can see exactly how it will look on the clock face. Short-press MID to accept, or let the 10-second timeout revert to the previous colour.

| # | Colour | # | Colour |
|---|---|---|---|
| 0 | White | 10 | Sky blue |
| 1 | Warm white | 11 | Blue |
| 2 | Red *(default)* | 12 | Indigo |
| 3 | Orange | 13 | Violet |
| 4 | Amber | 14 | Purple |
| 5 | Yellow | 15 | Magenta |
| 6 | Lime | 16 | Rose |
| 7 | Green | 17 | Hot pink |
| 8 | Spring green | 18 | Ice blue |
| 9 | Cyan | 19 | Mint |

The chosen colour applies to all modes (normal clock, rainbow clock, countdown, night mode). It resets to red on power cycle. To make it persistent across resets, the colour index could be saved to EEPROM or the DS1307's 56-byte battery-backed RAM.

---

### Mode Four — Rainbow clock

Displays the normal time but each word is lit in a different hue, cycling slowly through the full colour spectrum. The hue offset rotates every 80 ms, giving a gentle continuously-animating effect. The hour explosion still fires when the hour changes.

Long-press MID to return to the menu at any time.

---

### Mode Five — Night mode

The clock goes dark between **22:00 and 07:00**. Outside those hours it behaves identically to the normal clock, including the hour explosion. The display turns off and on automatically at the scheduled times — no manual intervention needed.

Long-press MID at any time (even while dark) to open the menu.

---

### Mode Six — Set clock

Adjusts the time in one-minute steps and writes the result back to the DS1307 RTC, so the change persists across power cycles.

1. Enter the mode — the current time flashes on the display.
2. Press **UP** or **DOWN** to move the minutes forward or backward one minute at a time. The display updates immediately with each press, showing the full wording including any qualifier ("just after", "about", "almost").
3. Hours carry correctly — rolling past :59 increments the hour, rolling back past :00 decrements it. The day of the week adjusts automatically if midnight is crossed.
4. **Short-press MID** to accept. The new time is written to the RTC (seconds are zeroed to give a clean minute boundary) and the clock resumes.
5. If no button is pressed for **10 seconds** the mode times out and the original time is restored — nothing is written to the RTC.

This mode is useful for correcting RTC drift and for adjusting for daylight saving time.

---

## Libraries required

- [RTClib](https://github.com/adafruit/RTClib) by Adafruit
- [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) by Adafruit
- Wire (built in to Arduino IDE)
- avr/pgmspace.h (built in to Arduino AVR core)

---

## Memory notes

The Arduino Nano has 2 KB of RAM and 32 KB of flash. This sketch makes heavy use of `PROGMEM` to keep constant data (word names, colour names, pixel coordinate arrays, lookup tables) in flash rather than RAM. All animation scratch buffers share a single `union` since only one animation runs at a time. At compile time the IDE should report approximately 65–70% flash usage and around 65% RAM usage, leaving roughly 700 bytes for the call stack.
