#pragma once

#include <Arduino.h>

// ============================================================================
// Hardware Wiring (M5StickC Plus2 <-> ZS-040 / BT05 Bluetooth Module)
//   Module RX  <--->  M5StickC Plus2 G32 (UART TX)
//   Module TX  <--->  M5StickC Plus2 G33 (UART RX)
//   Module VCC <--->  5V (Grove 5V)
//   Module GND <--->  GND
// ============================================================================
constexpr int PIN_BT_TX = 32;  // M5StickC Plus2 TX -> Module RX
constexpr int PIN_BT_RX = 33;  // M5StickC Plus2 RX <- Module TX

// Primary AT command baud (classic HC-05 AT mode)
constexpr uint32_t ZS040_AT_BAUD = 38400;

// Fallback baud rates probed if 38400 gets no response (BT05 defaults to 9600)
constexpr uint32_t ZS040_PROBE_BAUDS[] = {38400, 9600, 115200, 57600, 19200};
constexpr size_t ZS040_PROBE_BAUD_COUNT =
    sizeof(ZS040_PROBE_BAUDS) / sizeof(ZS040_PROBE_BAUDS[0]);

// Default Bluetooth PIN (4 digits for HC-05/HC-06; auto-padded to 6 digits if BLE rejects 4)
constexpr const char* ZS040_TARGET_PIN = "0000";

// AT command timing
constexpr uint32_t AT_PROBE_TIMEOUT_MS = 450;
constexpr uint32_t AT_CMD_TIMEOUT_MS = 1200;
constexpr uint32_t AT_IDLE_TIMEOUT_MS = 180;
constexpr uint32_t AT_INTER_CMD_DELAY_MS = 120;
constexpr int AT_HANDSHAKE_RETRIES = 3;
