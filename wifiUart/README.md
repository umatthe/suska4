# wifiUart – Dual UART-to-TCP Bridge for Raspberry Pi PicoW & Pico 2W

[English](#english) | [Deutsch](#deutsch)

---

## English

**wifiUart** turns a **Raspberry Pi Pico W** or **Raspberry Pi Pico 2 W** into a transparent Wi-Fi-to-serial bridge. Two independent hardware UART interfaces are exposed as TCP servers on your local network.

### Features

* **2 independent UART ports** accessible simultaneously over Wi-Fi
* **TCP Server Mode:** Automatically obtains an IP address via DHCP and listens for incoming TCP connections
* **Serial Parameters:** `38400 baud`, `8 data bits`, `no parity`, `1 stop bit` (`38400 8N1`)
* **No Buffer Backlog When Idle:** Incoming UART data is discarded while no TCP client is connected
* **Flexible Wi-Fi Configuration:** Wi-Fi credentials are stored separately from the firmware in flash memory (compatible with [PicoWifi](https://github.com/czietz/picowifi))

### Hardware & Pinout

| Interface | Pico Pin (TX) | Pico Pin (RX) | TCP Port | Baud Rate |
| :--- | :--- | :--- | :--- | :--- |
| **UART0** | **GP0** (Pin 1) | **GP1** (Pin 2) | `4000` | `38400 8N1` |
| **UART1** | **GP4** (Pin 6) | **GP5** (Pin 7) | `4001` | `38400 8N1` |

> **Important:** The GPIO pins on the Raspberry Pi Pico operate strictly at **3.3 V logic levels**. Do not connect 5 V signals or true RS-232 voltage levels without an appropriate level shifter! Also make sure to connect a common ground (**GND**) between the Pico and the target device.

### Installation & Setup

#### 1. Generate Wi-Fi Credentials (`wificred.uf2`)
Wi-Fi credentials are not hardcoded into the firmware. Instead, they are flashed once as a separate `.uf2` file.

1. Run the `wificred-store.py` helper script (from the [PicoWifi project](https://github.com/czietz/picowifi)) on your PC:
   ```bash
   python3 wificred-store.py
   ```
2. Enter your **WIFI SSID** (2.4 GHz network) and **WIFI Password**. The script generates a `wificred.uf2` file.
3. Hold down the **BOOTSEL** button on the Pico, plug it into your PC via USB, and release the button. The Pico will mount as a USB mass storage device (`RPI-RP2` or `RP2350`).
4. Copy `wificred.uf2` onto the USB drive.

*(Note: Stored credentials persist across firmware updates. To erase them, copy `wificred-delete.uf2` from the PicoWifi project onto the Pico.)*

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
* **Solid on:** Successfully connected to Wi-Fi; both TCP servers (`port 4000` and `port 4001`) are active.

#### USB Debug Console
The Pico exposes a virtual serial port over USB (`COMx` on Windows, `/dev/ttyACM0` on Linux). During startup, it prints the IP address assigned via DHCP as well as TCP client connection events.

### Testing the Connection

Once the onboard LED is solid on, you can connect directly to the Pico's IP address from your PC:

* **Linux / macOS (Terminal with Netcat):**
  ```bash
  # Connect to UART0 (GP0/GP1)
  nc <PICO-IP> 4000

  # Connect to UART1 (GP4/GP5)
  nc <PICO-IP> 4001
  ```
* **Windows (PuTTY):**
  1. Enter the Pico's IP address under *Host Name*.
  2. Set *Port* to `4000` (for UART0) or `4001` (for UART1).
  3. Select **Raw** as the *Connection type* and click *Open*.

Any bytes sent over TCP are immediately transmitted on the corresponding UART TX pin, and any bytes received on the UART RX pin are forwarded directly to the connected TCP client.

---

## Deutsch

**wifiUart** verwandelt einen **Raspberry Pi Pico W** oder **Raspberry Pi Pico 2 W** in eine transparente WLAN-Seriell-Brücke. Zwei unabhängige Hardware-UART-Schnittstellen werden als TCP-Server im lokalen Netzwerk bereitgestellt.

### Funktionsübersicht

* **2 unabhängige UART-Ports** parallel über WLAN nutzbar
* **TCP-Server-Modus:** Der Pico bezieht seine IP-Adresse automatisch per DHCP und wartet auf eingehende TCP-Verbindungen
* **Serielle Parameter:** `38400 Baud`, `8 Datenbits`, `keine Parität`, `1 Stoppbit` (`38400 8N1`)
* **Kein Puffer-Stau im Leerlauf:** Solange kein TCP-Client verbunden ist, werden eingehende UART-Daten verworfen
* **Flexible WLAN-Konfiguration:** WLAN-Zugangsdaten werden getrennt von der Firmware im Flash gespeichert (kompatibel zu [PicoWifi](https://github.com/czietz/picowifi))

### Hardware & Pinbelegung

| Schnittstelle | Pico Pin (TX) | Pico Pin (RX) | TCP-Port | Baudrate |
| :--- | :--- | :--- | :--- | :--- |
| **UART0** | **GP0** (Pin 1) | **GP1** (Pin 2) | `4000` | `38400 8N1` |
| **UART1** | **GP4** (Pin 6) | **GP5** (Pin 7) | `4001` | `38400 8N1` |

> **Wichtig:** Die GPIO-Pins des Raspberry Pi Pico arbeiten ausschließlich mit **3,3 V Logikpegel**. Schließe keine 5-V-Signale oder echte RS-232-Pegel ohne geeigneten Pegelwandler an! Vergiss außerdem nicht, eine gemeinsame Masse (**GND**) zwischen dem Pico und dem angeschlossenen Gerät herzustellen.

### Installation & Einrichtung

#### 1. WLAN-Zugangsdaten erzeugen (`wificred.uf2`)
Die WLAN-Zugangsdaten sind nicht fest in der Firmware hinterlegt, sondern werden einmalig als separate `.uf2`-Datei auf den Pico kopiert.

1. Führe auf dem PC das Hilfsskript `wificred-store.py` (aus dem [PicoWifi-Projekt](https://github.com/czietz/picowifi)) aus:
   ```bash
   python3 wificred-store.py
   ```
2. Gib deine **WIFI SSID** (2,4 GHz WLAN) und dein **WIFI Password** ein. Das Skript erzeugt die Datei `wificred.uf2`.
3. Halte auf dem Pico die **BOOTSEL**-Taste gedrückt, verbinde ihn per USB mit dem PC und lasse die Taste los. Der Pico erscheint als USB-Laufwerk (`RPI-RP2` bzw. `RP2350`).
4. Kopiere `wificred.uf2` auf das USB-Laufwerk.

*(Hinweis: Die Zugangsdaten bleiben bei späteren Firmware-Updates erhalten. Zum Löschen der Zugangsdaten kann `wificred-delete.uf2` aus dem PicoWifi-Projekt auf den Pico kopiert werden.)*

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
* **Dauerhaft an:** Erfolgreich mit dem WLAN verbunden, beide TCP-Server (`Port 4000` und `Port 4001`) sind aktiv.

#### USB-Debug-Konsole
Über den USB-Anschluss stellt der Pico einen virtuellen seriellen Port bereit (`COMx` unter Windows, `/dev/ttyACM0` unter Linux). Dort gibt er beim Start seine per DHCP erhaltene IP-Adresse sowie Verbindungsereignisse der TCP-Clients aus.

### Verbindung testen

Sobald die Onboard-LED dauerhaft leuchtet, kannst du dich vom PC aus direkt über die IP-Adresse des Pico verbinden:

* **Linux / macOS (Terminal mit Netcat):**
  ```bash
  # Verbindung zu UART0 (GP0/GP1)
  nc <PICO-IP> 4000

  # Verbindung zu UART1 (GP4/GP5)
  nc <PICO-IP> 4001
  ```
* **Windows (PuTTY):**
  1. Unter *Host Name* die IP-Adresse des Pico eintragen.
  2. Als *Port* `4000` (für UART0) oder `4001` (für UART1) angeben.
  3. Als *Connection type* **Raw** auswählen und auf *Open* klicken.

Alle über TCP gesendeten Bytes werden unmittelbar auf dem jeweiligen UART-TX-Pin ausgegeben; alle am UART-RX-Pin empfangenen Bytes werden direkt an den verbundenen TCP-Client weitergeleitet.

---

## License / Lizenz

This project uses the `wificred.h` data structure from [PicoWifi](https://github.com/czietz/picowifi) (Copyright © Christian Zietz) and is licensed under the **GNU General Public License v3.0 (GPL-3.0)**.

