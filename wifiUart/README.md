# wifiUart – Dual UART-to-TCP Bridge for RaspberrPiPicoW & Pico2W

[English](#english) | [Deutsch](#deutsch)

---

## English

**wifiUart** turns a **Raspberry Pi Pico W** or **Raspberry Pi Pico 2 W** into a transparent Wi-Fi-to-serial bridge. Two independent hardware UART interfaces are exposed as TCP servers on your local network – with selectable server-side echo depending on your target application.

### Features

* **2 independent UART ports** accessible simultaneously over Wi-Fi
* **Selectable Echo Mode via TCP Port:**
  * **Ports `4000` / `4001` (With Echo):** Mirrors every incoming TCP character back to the TCP client (ideal for target applications that do not echo characters themselves)
  * **Ports `5000` / `5001` (Without Echo / Raw):** Pure transparent forwarding without echo (ideal for applications with their own echo or binary transfers)
* **TCP Server Mode:** Automatically obtains an IP address via DHCP and listens for incoming TCP connections
* **Serial Parameters:** `38400 baud`, `8 data bits`, `no parity`, `1 stop bit` (`38400 8N1`)
* **Lossless Burst Buffering:** Interrupt-driven RX ring buffers and non-blocking TX ring buffers with TCP flow control prevent data loss on both directions
* **No Buffer Backlog When Idle:** Incoming UART data is discarded while no TCP client is connected
* **Flexible Wi-Fi Configuration:** Wi-Fi credentials are stored separately from the firmware in flash memory (compatible with [PicoWifi](https://github.com/czietz/picowifi))

### Hardware & Pinout

| Interface | Pico Pin (TX) | Pico Pin (RX) | TCP Port (With Echo) | TCP Port (No Echo / Raw) | Baud Rate |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **UART0** | **GP0** (Pin 1) | **GP1** (Pin 2) | `4000` | `5000` | `38400 8N1` |
| **UART1** | **GP4** (Pin 6) | **GP5** (Pin 7) | `4001` | `5001` | `38400 8N1` |

> **Important:** The GPIO pins on the Raspberry Pi Pico operate strictly at **3.3 V logic levels**. Do not connect 5 V signals or true RS-232 voltage levels without an appropriate level shifter! Also make sure to connect a common ground (**GND**) between the Pico and the target device.

### Installation & Setup

#### 1. Generate Wi-Fi Credentials (`wificred.uf2`)
Wi-Fi credentials are not hardcoded into the firmware. Instead, they are flashed once as a separate `.uf2` file.

1. Run the `wificred-store.py` helper script from the [PicoWifi](https://github.com/czietz/picowifi) repository on your PC:
   ```bash
   python3 wificred-store.py
   ```
2. Enter your **WIFI SSID** (2.4 GHz network) and **WIFI Password**. The script generates a `wificred.uf2` file.
3. Hold down the **BOOTSEL** button on the Pico, plug it into your PC via USB, and release the button. The Pico will mount as a USB mass storage device (`RPI-RP2` or `RP2350`).
4. Copy `wificred.uf2` onto the USB drive.

*(Note: Stored credentials persist across firmware updates. To erase them, copy `wificred-delete.uf2` from [PicoWifi](https://github.com/czietz/picowifi) onto the Pico.)*

#### 2. Flash the Firmware
1. Put the Pico into bootloader mode again using the **BOOTSEL** button.
2. Copy the matching firmware file onto the USB drive:
   * For **Raspberry Pi Pico W**: `uartbridge-pico_w.uf2`
   * For **Raspberry Pi Pico 2 W**: `uartbridge-pico2_w.uf2`
3. The Pico will automatically reboot and connect to your Wi-Fi network.

### Status Indicators & Diagnostics

#### Onboard LED
* **Fast blinking (~3× per second):** No valid Wi-Fi credentials found in flash memory (flash `wificred.uf2` first).
* **LED off (during startup):** Connecting to Wi-Fi / waiting for a DHCP IP address.
* **Solid on:** Successfully connected to Wi-Fi; all four TCP server ports (`4000`, `4001`, `5000`, `5001`) are active.

#### USB Debug Console
The Pico exposes a virtual serial port over USB (`COMx` on Windows, `/dev/ttyACM0` on Linux). During startup, it prints the IP address assigned via DHCP as well as TCP client connection events.

### Client Configuration & Testing

#### Tera Term (Windows)
To ensure Tera Term sends every single keystroke immediately without waiting for `Enter/Return`, disable local echo and line mode in `TERATERM.INI`:
```ini
LocalEcho=off
EnableLineMode=off
TelAutoDetect=off
```
* Connect to **Port `4000` / `4001`** when your UART application needs local echo (the Pico will echo your keystrokes back immediately).
* Connect to **Port `5000` / `5001`** when your UART application already provides its own echo or expects raw binary data.

#### Linux / macOS (Terminal with Netcat)
Use raw terminal mode so single keystrokes are transmitted immediately:
```bash
# UART0 with Echo
stty -icanon -echo && nc <PICO-IP> 4000; stty sane

# UART0 without Echo (Raw)
stty -icanon -echo && nc <PICO-IP> 5000; stty sane
```

---

## Deutsch

**wifiUart** verwandelt einen **Raspberry Pi Pico W** oder **Raspberry Pi Pico 2 W** in eine transparente WLAN-Seriell-Brücke. Zwei unabhängige Hardware-UART-Schnittstellen werden als TCP-Server im lokalen Netzwerk bereitgestellt – wahlweise mit oder ohne Echo auf Serverseite.

### Funktionsübersicht

* **2 unabhängige UART-Ports** parallel über WLAN nutzbar
* **Wählbarer Echo-Modus über den TCP-Port:**
  * **Ports `4000` / `4001` (Mit Echo):** Spiegelt jedes empfangene TCP-Zeichen direkt an den TCP-Client zurück (ideal für Anwendungen hinter der UART, die selbst kein Echo erzeugen)
  * **Ports `5000` / `5001` (Ohne Echo / Raw):** Reine transparente Weiterleitung ohne Echo (ideal für Anwendungen mit eigenem Echo oder Binärübertragungen)
* **TCP-Server-Modus:** Der Pico bezieht seine IP-Adresse automatisch per DHCP und wartet auf eingehende TCP-Verbindungen
* **Serielle Parameter:** `38400 Baud`, `8 Datenbits`, `keine Parität`, `1 Stoppbit` (`38400 8N1`)
* **Verlustfreie Pufferung:** Interrupt-gesteuerte RX-Ringpuffer und non-blocking TX-Ringpuffer mit TCP-Flusskontrolle verhindern Zeichenverluste in beide Richtungen
* **Kein Puffer-Stau im Leerlauf:** Solange kein TCP-Client verbunden ist, werden eingehende UART-Daten verworfen
* **Flexible WLAN-Konfiguration:** WLAN-Zugangsdaten werden getrennt von der Firmware im Flash gespeichert (kompatibel zu [PicoWifi](https://github.com/czietz/picowifi))

### Hardware & Pinbelegung

| Schnittstelle | Pico Pin (TX) | Pico Pin (RX) | TCP-Port (Mit Echo) | TCP-Port (Ohne Echo / Raw) | Baudrate |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **UART0** | **GP0** (Pin 1) | **GP1** (Pin 2) | `4000` | `5000` | `38400 8N1` |
| **UART1** | **GP4** (Pin 6) | **GP5** (Pin 7) | `4001` | `5001` | `38400 8N1` |

> **Wichtig:** Die GPIO-Pins des Raspberry Pi Pico arbeiten ausschließlich mit **3,3 V Logikpegel**. Schließe keine 5-V-Signale oder echte RS-232-Pegel ohne geeigneten Pegelwandler an! Vergiss außerdem nicht, eine gemeinsame Masse (**GND**) zwischen dem Pico und dem angeschlossenen Gerät herzustellen.

### Installation & Einrichtung

#### 1. WLAN-Zugangsdaten erzeugen (`wificred.uf2`)
Die WLAN-Zugangsdaten sind nicht fest in der Firmware hinterlegt, sondern werden einmalig als separate `.uf2`-Datei auf den Pico kopiert.

1. Führe auf dem PC das Hilfsskript `wificred-store.py` aus dem [PicoWifi](https://github.com/czietz/picowifi)-Repository aus:
   ```bash
   python3 wificred-store.py
   ```
2. Gib deine **WIFI SSID** (2,4 GHz WLAN) und dein **WIFI Password** ein. Das Skript erzeugt die Datei `wificred.uf2`.
3. Halte auf dem Pico die **BOOTSEL**-Taste gedrückt, verbinde ihn per USB mit dem PC und lasse die Taste los. Der Pico erscheint als USB-Laufwerk (`RPI-RP2` bzw. `RP2350`).
4. Kopiere `wificred.uf2` auf das USB-Laufwerk.

*(Hinweis: Die Zugangsdaten bleiben bei späteren Firmware-Updates erhalten. Zum Löschen der Zugangsdaten kann `wificred-delete.uf2` aus [PicoWifi](https://github.com/czietz/picowifi) auf den Pico kopiert werden.)*

#### 2. Firmware flashen
1. Versetze den Pico erneut über die **BOOTSEL**-Taste in den Bootloader-Modus.
2. Kopiere die passende Firmware-Datei auf das USB-Laufwerk:
   * Für **Raspberry Pi Pico W**: `uartbridge-pico_w.uf2`
   * Für **Raspberry Pi Pico 2 W**: `uartbridge-pico2_w.uf2`
3. Der Pico startet automatisch neu und verbindet sich mit dem WLAN.

### Statusanzeigen & Diagnose

#### Onboard-LED
* **Schnelles Blinken (ca. 3× pro Sekunde):** Im Flash wurden keine gültigen WLAN-Zugangsdaten gefunden (`wificred.uf2` flashen).
* **LED aus (während Start):** Verbindungsaufbau zum WLAN / Warten auf DHCP-IP.
* **Dauerhaft an:** Erfolgreich mit dem WLAN verbunden; alle vier TCP-Server-Ports (`4000`, `4001`, `5000`, `5001`) sind aktiv.

#### USB-Debug-Konsole
Über den USB-Anschluss stellt der Pico einen virtuellen seriellen Port bereit (`COMx` unter Windows, `/dev/ttyACM0` unter Linux). Dort gibt er beim Start seine per DHCP erhaltene IP-Adresse sowie Verbindungsereignisse der TCP-Clients aus.

### Client-Konfiguration & Verbindungstest

#### Tera Term (Windows)
Damit Tera Term jeden einzelnen Tastendruck sofort ohne `Enter/Return` abschickt, müssen lokales Echo und Zeilenmodus in der `TERATERM.INI` deaktiviert sein:
```ini
LocalEcho=off
EnableLineMode=off
TelAutoDetect=off
```
* Verbinde dich mit **Port `4000` / `4001`**, wenn deine Anwendung hinter der UART ein Echo benötigt (der Pico spiegelt deine Eingaben direkt zurück).
* Verbinde dich mit **Port `5000` / `5001`**, wenn deine Anwendung bereits ein eigenes Echo sendet oder rohe Binärdaten erwartet.

#### Linux / macOS (Terminal mit Netcat)
Nutze den Raw-Modus des Terminals, damit einzelne Zeichen sofort übertragen werden:
```bash
# UART0 mit Echo
stty -icanon -echo && nc <PICO-IP> 4000; stty sane

# UART0 ohne Echo (Raw)
stty -icanon -echo && nc <PICO-IP> 5000; stty sane
```

---

## License / Lizenz

This project uses the `wificred.h` data structure from [PicoWifi](https://github.com/czietz/picowifi) (Copyright © Christian Zietz) and is licensed under the **GNU General Public License v3.0 (GPL-3.0)**.

