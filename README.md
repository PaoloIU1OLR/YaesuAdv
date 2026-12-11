# YaesuAdv - Yaesu CAT web remote for M5Stack Cardputer ADV

![YaesuAdv](docs/cover.jpg)

**YaesuAdv** turns an M5Stack **Cardputer ADV** into a pocket remote for **Yaesu** HF radios.
Connect the Cardputer to the radio's USB port with one cable: the Cardputer talks CAT to the
radio and serves a web page that you open on a smartphone, tablet or PC. From the page you
control the main functions of the radio and **the whole radio menu**, with readable names and
values instead of the small display and the MULTI knob.

The radio model and the CAT baud rate are **detected automatically**: nothing to set on the radio.

by **IU1OLR** - YouTube [@iu1olr](https://youtube.com/@iu1olr). Born as [891Adv](https://github.com/PaoloIU1OLR/891adv).

> ### ⚠️ BETA - testers wanted
> YaesuAdv v1.0 is a **beta**. Only the FT-891 has been tested on a real radio; the other models
> were written from Yaesu's CAT manuals and **need tests and reports from users**.
> If you own one of the supported radios, please try it and send a report (working or not!) to
> **iu1oscarlimaradio@gmail.com** or open a [GitHub issue](https://github.com/PaoloIU1OLR/YaesuAdv/issues).
> Please include: radio model and firmware version, what works and what does not, and a photo or
> copy of the **CAT console** (bottom of the web page).

> Not affiliated with Yaesu Musen Co., Ltd. "Yaesu" and the model names are used only to describe compatibility.

## Supported radios

| Radio | CAT ID | Menu items | Status |
|---|---|---|---|
| FT-891 | 0650 | 155 | **tested** |
| FT-991 / FT-991A | 0570 / 0670 | 150 | beta |
| FTDX10 | 0761 | 193 | beta |
| FTDX101D / FTDX101MP | 0681 / 0682 | 176 | beta |
| FT-710 | 0800 | 198 | beta |

*beta* = written from Yaesu's CAT Operation Reference Manual, not yet tested on that radio.
If something does not work, write to **iu1oscarlimaradio@gmail.com** or open an issue, with a photo of the **CAT console** of the web page.

**Radio settings:** none. YaesuAdv tries 4800 / 9600 / 19200 / 38400 / 115200 baud until the
radio answers, and keeps RTS high, so the radio's CAT RTS setting can be either ON or OFF.
Radios with a built-in USB sound card (FT-991/A, FTDX10, FTDX101, FT-710) have an internal USB
hub: YaesuAdv opens only the Silicon Labs CAT chip and ignores the other devices.

## Features

**Web page** (no internet needed, works on the Cardputer's own WiFi), adapted to the connected model:
- Large frequency display: tune with mouse wheel, drag up/down, step buttons or direct entry
- VFO A/B, A→B, B→A, swap, dial lock
- Band buttons (FT-991/A also AIR, 2 m, 70 cm) and mode buttons (C4FM on FT-991/A, PSK on the new series)
- **6 quick memories**: custom buttons with name, frequency, mode and optional power
  (empty = keep the radio setting), saved on the Cardputer
- Meters: S-meter in RX, PO / SWR / ALC in TX
- Levels: power, AF, RF gain, squelch, mic gain
- RX: IPO / AMP (1/2), ATT (on/off or 6/12/18 dB), narrow, AGC, NB, DNR, DNF, manual notch,
  contour, APF, width, IF shift
- CW speed and pitch, VOX, external tuner and TUNE
- **Full radio menu (EX command)**: every item with its radio name and readable values,
  read from the radio and written immediately
- **Profiles**: save the whole menu to a `.json` file (e.g. "POTA SSB", "FT8") and load it back
  (only on the same radio model)
- **Auto Information**: changes made on the radio front panel show up immediately
- Collapsible sections, CAT console, WiFi setup (home network, `yaesuadv.local`)
- **Italian / English**: IT/EN button in the page, same language as the Cardputer

**Cardputer screen**: startup screen, radio model, frequency and mode, network name,
password and page address. Press **S** or **OK** for settings: network name and password,
CAT baud rate (automatic or fixed), radio USB port, language.

**Safety**: the firmware never puts the radio in transmit through CAT (TX1/TX2 blocked),
keeps DTR low, refuses changes to the CAT RATE menu item and blocks reset / maintenance items.

## Install

Files in [`bin/`](bin) - also on the [IU1OLR web flasher](https://paoloiu1olr.github.io/iu1olr-firmware/) (install from the browser or download for M5Launcher):

| File | Use |
|---|---|
| `YaesuAdv_v1.0.bin` | app only - install with **M5Launcher** from the SD card |
| `YaesuAdv_v1.0_merged.bin` | full image - write at address **0x0** (web flasher / esptool) |

## Hardware

- M5Stack Cardputer ADV
- One of the radios above
- USB cable from the Cardputer USB-C (host / OTG) to the radio's USB port
  (an OTG adapter may be needed depending on the cable)

## First use

1. Connect the radio to the Cardputer and switch both on.
2. Connect to the WiFi network **YaesuAdv** (password **yaesuadv73**).
3. Open **http://192.168.4.1**.
4. Optional: in the page, open "WiFi" and enter your home network; the Cardputer restarts and
   is reachable at **http://yaesuadv.local** or at the IP shown on its screen.

**Note:** while YaesuAdv runs, the Cardputer USB-C works as USB **host**. To flash from a PC,
hold **G0** while plugging the cable in (download mode). Installing from SD with M5Launcher
is not affected.

## Build

Arduino IDE 2.x, board **M5Cardputer** (M5Stack ESP32 core 3.3.x), library M5Cardputer.

| Option | Value |
|---|---|
| Partition scheme | Huge APP (3MB No OTA/1MB SPIFFS) |
| USB CDC On Boot | Disabled |
| USB Mode | USB-OTG (TinyUSB) |

Sources in [`src/YaesuAdv_v1.0`](src/YaesuAdv_v1.0): `YaesuAdv_v1.0.ino`, `cat.h` (USB host with hub,
CAT, model and baud detection), `ui.h` (Cardputer screens), `web.h` (web page), `menus.h`
(menu tables per model, **generated** by `tools/gen_menus.py` - edit the generator, not `menus.h`).

## License

Non-commercial use only: [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0/)
with additional conditions - see [LICENSE](LICENSE).
If you want to use, modify or redistribute substantial parts of this code, please contact me first
(GitHub [@PaoloIU1OLR](https://github.com/PaoloIU1OLR) or iu1oscarlimaradio@gmail.com) and share your changes with me.

If you like the project, a donation is welcome: [paypal.me/PaoloRendano](https://paypal.me/PaoloRendano)

73 de IU1OLR
