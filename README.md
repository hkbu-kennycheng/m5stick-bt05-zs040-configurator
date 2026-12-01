# M5StickC Plus2 — BT05 / ZS-040 Master-Slave Configurator

A PlatformIO firmware for the **M5StickC Plus2** that configures **BT05 (BLE 4.0 `Firmware V4.2.0`)** and **ZS-040 (`HC-05` / `HC-06`)** Bluetooth modules into **Slave** or **Master** mode (with automatic Slave MAC saving & Master binding) at the press of **Button A**.

## Wiring

| Module Pin (BT05 / ZS-040) | M5StickC Plus2 Pin | Notes |
| :--- | :--- | :--- |
| **RX** | **G32** | M5StickC Plus2 UART2 TX |
| **TX** | **G33** | M5StickC Plus2 UART2 RX |
| **VCC** | **5V** | Grove Port 5V |
| **GND** | **GND** | Common ground |

> **Note:** `M5Unified` external Port A I2C probing is explicitly disabled (`cfg.external_display_value = 0`) so `G32`/`G33` remain dedicated to UART2.
> - **BT05 (`V4.0 LE`)**: Responds to AT commands whenever unconnected (no `EN` jumper needed).
> - **Classic HC-05 (`ZS-040`)**: Hold the onboard button or tie `EN` to `3.3V` before powering on (slow ~2s LED blink).

## How to Configure a Master–Slave Pair

1. **Configure the Slave first**:
   - Ensure the home screen is in **`Mode: SLAVE`** (blue header).
   - Wire the first BT05/ZS-040 module and press **Button A** (`SET SLAVE`).
   - Sets `ROLE=0`, PIN (`000000` on BT05 BLE / `0000` on HC-05/HC-06), `IMME=0` (auto-advertise on boot), reads the module's MAC address (`AT+LADDR` / `AT+ADDR?`), saves it to ESP32 NVS Flash, and issues `AT+RESET`.
2. **Configure the Master**:
   - Press **Button B** to return to the home screen (it automatically advances to **`Mode: MASTER`** after a successful Slave configuration).
   - Unplug the Slave module and wire the second BT05/HC-05 module.
   - Press **Button A** (`SET MASTER`).
   - Sets `ROLE=1`, PIN, binds the saved Slave MAC (`AT+BAND<MAC>` on BT05 or `AT+CMODE=0` + `AT+BIND=...` on HC-05), enables `AT+IMME0` (auto-connect on power-on), verifies, and resets (`AT+RESET`).
3. **Power both modules**:
   - Once powered without `EN` held high (for HC-05), the Master automatically connects to the Slave and both status LEDs turn solid.

## Controls

- **Button A** (front `M5` button): Run configuration for the selected mode (`SLAVE` or `MASTER`), retry/repeat from result screens, or return Home from the Wiring guide.
- **Button B** (right-side button): Cycles Home (`SLAVE` → `MASTER` → `Wiring & Pair Guide` → `SLAVE`), or returns Home from result screens.
- **USB Serial (`115200` baud)** optional commands:
  - `s` / `m` / `c` — trigger Slave / Master / current mode
  - `mac=001585149C09` — manually set target Slave MAC (or `mac=` to clear)
  - `>AT+HELP` — send raw AT command passthrough (`baud=9600` to adjust passthrough baud)

## Build & Upload

```bash
# Build
pio run

# Upload to M5StickC Plus2
pio run --target upload

# Serial monitor (115200 baud)
pio device monitor
```
