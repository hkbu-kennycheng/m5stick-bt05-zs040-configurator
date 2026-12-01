#include <Arduino.h>
#include <M5Unified.h>
#include <Preferences.h>

#include "config.h"
#include "ui.h"
#include "zs040.h"

namespace {

enum class AppScreen {
    HOME,
    WIRING,
    RESULT_OK,
    RESULT_FAIL
};

constexpr const char* PREFS_NAMESPACE = "bt05cfg";
constexpr const char* PREFS_KEY_MAC = "slave_mac";

ZS040Configurator zs040(Serial2);
Preferences prefs;
AppScreen currentScreen = AppScreen::HOME;
TargetRole selectedRole = TargetRole::SLAVE;
String savedSlaveMac;

void loadSavedMac() {
    if (prefs.begin(PREFS_NAMESPACE, false)) {
        if (prefs.isKey(PREFS_KEY_MAC)) {
            savedSlaveMac = prefs.getString(PREFS_KEY_MAC, "");
        }
        prefs.end();
    }
    savedSlaveMac = ZS040Configurator::normalizeMac12(savedSlaveMac);
}

void persistSavedMac(const String& mac12) {
    String clean = ZS040Configurator::normalizeMac12(mac12);
    savedSlaveMac = clean;
    if (prefs.begin(PREFS_NAMESPACE, false)) {
        if (clean.length() == 12) {
            prefs.putString(PREFS_KEY_MAC, clean);
        } else {
            prefs.remove(PREFS_KEY_MAC);
        }
        prefs.end();
    }
}

void playStartTone() {
    M5.Speaker.tone(1800, 70);
}

void playSuccessTone() {
    M5.Speaker.tone(2000, 90);
    delay(110);
    M5.Speaker.tone(2600, 140);
}

void playFailTone() {
    M5.Speaker.tone(600, 180);
    delay(200);
    M5.Speaker.tone(420, 260);
}

void onConfigStep(int stepIndex, const char* label, StepState state) {
    ui::drawRunningStep(stepIndex, label, state);
}

void runConfiguration(TargetRole role) {
    playStartTone();
    ui::drawRunningHeader(role);

    Serial.printf("\n=== Starting BT05 / ZS-040 Configuration (%s) ===\n",
                  role == TargetRole::MASTER ? "MASTER" : "SLAVE");
    if (role == TargetRole::MASTER && savedSlaveMac.length() == 12) {
        Serial.printf("Target Slave MAC: %s\n", savedSlaveMac.c_str());
    }

    ConfigResult result = zs040.configureModule(PIN_BT_RX, PIN_BT_TX, role,
                                                ZS040_TARGET_PIN, savedSlaveMac, onConfigStep);
    delay(250);

    if (result.success && role == TargetRole::SLAVE && result.localMac.length() == 12) {
        persistSavedMac(result.localMac);
        Serial.printf("Saved Slave MAC to NVS: %s\n", savedSlaveMac.c_str());
    }

    ui::drawResultScreen(result, savedSlaveMac);
    currentScreen = result.success ? AppScreen::RESULT_OK : AppScreen::RESULT_FAIL;

    if (result.success) {
        Serial.printf("=== Configuration SUCCEEDED (%s @%lu baud) ===\n",
                      role == TargetRole::MASTER ? "MASTER" : "SLAVE",
                      static_cast<unsigned long>(result.detectedBaud));
        playSuccessTone();
    } else {
        Serial.printf("=== Configuration FAILED at [%s]: %s ===\n",
                      result.errorStep.c_str(), result.errorDetail.c_str());
        playFailTone();
    }
}

void handleSerialInput() {
    static String serialLine;
    while (Serial.available() > 0) {
        char c = static_cast<char>(Serial.read());
        if (serialLine.length() == 0) {
            if (c == 's' || c == 'S') {
                Serial.println("[INPUT] Serial trigger: SLAVE");
                selectedRole = TargetRole::SLAVE;
                runConfiguration(selectedRole);
                continue;
            }
            if (c == 'm' || c == 'M') {
                Serial.println("[INPUT] Serial trigger: MASTER");
                selectedRole = TargetRole::MASTER;
                runConfiguration(selectedRole);
                continue;
            }
            if (c == 'c' || c == 'C' || c == 'a' || c == 'A') {
                Serial.println("[INPUT] Serial trigger: current role");
                runConfiguration(selectedRole);
                continue;
            }
        }
        if (c == '\r' || c == '\n') {
            serialLine.trim();
            if (serialLine.startsWith(">")) {
                String cmd = serialLine.substring(1);
                Serial.printf("[PASSTHROUGH] >> %s\n", cmd.c_str());
                Serial2.print(cmd);
                Serial2.print("\r\n");
                Serial2.flush();
                uint32_t t0 = millis();
                String resp;
                while (millis() - t0 < 1200) {
                    while (Serial2.available() > 0) {
                        resp += static_cast<char>(Serial2.read());
                    }
                    delay(10);
                }
                Serial.printf("[PASSTHROUGH] <<\n%s\n[END]\n", resp.c_str());
            } else if (serialLine.startsWith("baud=")) {
                uint32_t b = serialLine.substring(5).toInt();
                if (b > 0) {
                    zs040.setBaud(b);
                    Serial.printf("[PASSTHROUGH] Baud set to %lu\n", static_cast<unsigned long>(b));
                }
            } else if (serialLine.startsWith("mac=")) {
                String rawMac = serialLine.substring(4);
                persistSavedMac(rawMac);
                Serial.printf("[MAC] Saved Slave MAC = %s\n",
                              savedSlaveMac.length() ? savedSlaveMac.c_str() : "(cleared)");
                if (currentScreen == AppScreen::HOME) {
                    ui::drawHomeScreen(selectedRole, savedSlaveMac);
                }
            }
            serialLine = "";
        } else if (serialLine.length() < 96) {
            serialLine += c;
        }
    }
}

}  // namespace

void setup() {
    auto cfg = M5.config();
    cfg.serial_baudrate = 115200;
    cfg.fallback_board = m5gfx::board_t::board_M5StickCPlus2;
    cfg.external_display_value = 0;  // Do NOT probe Port A (G32/G33) for I2C displays
    cfg.external_imu = false;
    cfg.external_rtc = false;
    cfg.output_power = true;         // Keep Grove 5V output powered

    M5.begin(cfg);
    M5.Speaker.setVolume(128);

    loadSavedMac();

    Serial.println("\nM5StickC Plus2 - BT05 / ZS-040 Master-Slave Configurator");
    Serial.printf("Detected board ID: %d\n", static_cast<int>(M5.getBoard()));
    Serial.printf("Saved Slave MAC: %s\n",
                  savedSlaveMac.length() ? savedSlaveMac.c_str() : "(none)");

    LineDiagnostics bootDiag = ZS040Configurator::diagnoseLines(PIN_BT_RX, PIN_BT_TX);
    Serial.printf("Boot line check: G%d(RX/BT-TX)=%s | G%d(TX/BT-RX)=%s\n",
                  PIN_BT_RX, LineDiagnostics::stateName(bootDiag.rxPinState),
                  PIN_BT_TX, LineDiagnostics::stateName(bootDiag.txPinState));

    Serial.printf("UART2: M5 TX (G%d) -> Module RX | M5 RX (G%d) <- Module TX\n",
                  PIN_BT_TX, PIN_BT_RX);

    zs040.begin(PIN_BT_RX, PIN_BT_TX, ZS040_AT_BAUD);

    ui::init();
    ui::drawHomeScreen(selectedRole, savedSlaveMac);
    currentScreen = AppScreen::HOME;
}

void loop() {
    M5.update();
    handleSerialInput();

    if (M5.BtnA.wasPressed()) {
        Serial.println("[INPUT] Button A pressed");
        if (currentScreen == AppScreen::WIRING) {
            ui::drawHomeScreen(selectedRole, savedSlaveMac);
            currentScreen = AppScreen::HOME;
        } else {
            runConfiguration(selectedRole);
        }
    } else if (M5.BtnB.wasPressed()) {
        Serial.println("[INPUT] Button B pressed");
        if (currentScreen == AppScreen::HOME) {
            if (selectedRole == TargetRole::SLAVE) {
                selectedRole = TargetRole::MASTER;
                ui::drawHomeScreen(selectedRole, savedSlaveMac);
            } else {
                ui::drawWiringScreen();
                currentScreen = AppScreen::WIRING;
            }
        } else if (currentScreen == AppScreen::WIRING) {
            selectedRole = TargetRole::SLAVE;
            ui::drawHomeScreen(selectedRole, savedSlaveMac);
            currentScreen = AppScreen::HOME;
        } else {
            // Returning from RESULT_OK after configuring SLAVE -> advance conveniently to MASTER
            if (currentScreen == AppScreen::RESULT_OK && selectedRole == TargetRole::SLAVE) {
                selectedRole = TargetRole::MASTER;
            }
            ui::drawHomeScreen(selectedRole, savedSlaveMac);
            currentScreen = AppScreen::HOME;
        }
    }

    delay(15);
}
