#include "ui.h"

#include <M5Unified.h>
#include "config.h"

namespace ui {

namespace {

constexpr int SCREEN_W = 240;
constexpr int SCREEN_H = 135;

constexpr uint16_t COLOR_HEADER_SLAVE = 0x0195;   // Deep blue
constexpr uint16_t COLOR_HEADER_MASTER = 0x6014;  // Deep purple
constexpr uint16_t COLOR_SUCCESS_BG = 0x04A0;     // Dark green
constexpr uint16_t COLOR_ERROR_BG = 0xA000;       // Dark red
constexpr uint16_t COLOR_FOOTER_BG = 0x2104;      // Dark slate
constexpr uint16_t COLOR_ACTION_SLAVE = 0x03EF;   // Teal
constexpr uint16_t COLOR_ACTION_MASTER = 0xFB20;  // Amber/Orange
constexpr uint16_t COLOR_DIVIDER = 0x4208;        // Medium grey

void drawHeader(const char* title, uint16_t bgColor, bool showBattery = false) {
    auto& lcd = M5.Display;
    lcd.fillRect(0, 0, SCREEN_W, 22, bgColor);
    lcd.setTextFont(2);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, bgColor);
    lcd.setTextDatum(top_left);
    lcd.drawString(title, 6, 3);

    if (showBattery) {
        int32_t level = M5.Power.getBatteryLevel();
        if (level >= 0 && level <= 100) {
            char batBuf[12];
            snprintf(batBuf, sizeof(batBuf), "%ld%%", static_cast<long>(level));
            lcd.setTextFont(1);
            lcd.setTextDatum(top_right);
            lcd.setTextColor(TFT_LIGHTGREY, bgColor);
            lcd.drawString(batBuf, SCREEN_W - 6, 7);
        }
    }
}

void drawFooter(const char* text, uint16_t bgColor, uint16_t textColor = TFT_WHITE) {
    auto& lcd = M5.Display;
    lcd.fillRect(0, SCREEN_H - 20, SCREEN_W, 20, bgColor);
    lcd.setTextFont(2);
    lcd.setTextSize(1);
    lcd.setTextColor(textColor, bgColor);
    lcd.setTextDatum(middle_center);
    lcd.drawString(text, SCREEN_W / 2, SCREEN_H - 10);
    lcd.setTextDatum(top_left);
}

String truncateText(const String& s, size_t maxLen) {
    if (s.length() <= maxLen) {
        return s;
    }
    return s.substring(0, maxLen - 2) + "..";
}

}  // namespace

void init() {
    auto& lcd = M5.Display;
    lcd.setRotation(1);  // Landscape 240x135 (BtnA on right)
    lcd.setBrightness(100);
    lcd.fillScreen(TFT_BLACK);
}

void drawHomeScreen(TargetRole role, const String& savedSlaveMac) {
    auto& lcd = M5.Display;
    lcd.fillScreen(TFT_BLACK);

    const bool isMaster = (role == TargetRole::MASTER);
    drawHeader("BT05 / ZS-040 Tool",
               isMaster ? COLOR_HEADER_MASTER : COLOR_HEADER_SLAVE, true);

    lcd.setTextFont(2);
    lcd.setTextSize(1);
    lcd.setTextDatum(top_left);

    // Selected role & PIN
    lcd.setTextColor(isMaster ? TFT_ORANGE : TFT_CYAN, TFT_BLACK);
    char targetBuf[40];
    snprintf(targetBuf, sizeof(targetBuf), "Mode: %s | PIN %s",
             isMaster ? "MASTER" : "SLAVE", ZS040_TARGET_PIN);
    lcd.drawString(targetBuf, 6, 23);

    lcd.drawFastHLine(6, 40, SCREEN_W - 12, COLOR_DIVIDER);

    // Wiring instructions (Module <-> M5StickC Plus2)
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    char uartWireBuf[40];
    snprintf(uartWireBuf, sizeof(uartWireBuf), "Wire: RX->G%d  TX->G%d", PIN_BT_TX, PIN_BT_RX);
    lcd.drawString(uartWireBuf, 6, 42);
    lcd.drawString("Pwr : VCC->5V  GND->GND", 6, 58);

    lcd.drawFastHLine(6, 75, SCREEN_W - 12, COLOR_DIVIDER);

    // Role-specific guidance / saved Slave MAC
    if (isMaster) {
        if (savedSlaveMac.length() == 12) {
            lcd.setTextColor(TFT_GREEN, TFT_BLACK);
            lcd.drawString("Bind: " + savedSlaveMac, 6, 77);
        } else {
            lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
            lcd.drawString("No MAC (config Slave 1st)", 6, 77);
        }
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.drawString("BtnA:Set Master BtnB:Next", 6, 94);
        drawFooter("[BtnA] MASTER  [BtnB] Mode", COLOR_ACTION_MASTER, TFT_BLACK);
    } else {
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.drawString("BT05:direct | HC05:EN=3V3", 6, 77);
        if (savedSlaveMac.length() == 12) {
            lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
            lcd.drawString("Last MAC: " + savedSlaveMac, 6, 94);
        } else {
            lcd.setTextColor(TFT_WHITE, TFT_BLACK);
            lcd.drawString("Saves MAC for Master bind", 6, 94);
        }
        drawFooter("[BtnA] SLAVE   [BtnB] Mode", COLOR_ACTION_SLAVE, TFT_BLACK);
    }
}

void drawWiringScreen() {
    auto& lcd = M5.Display;
    lcd.fillScreen(TFT_BLACK);

    drawHeader("Wiring & Pair Guide", COLOR_HEADER_SLAVE, true);

    lcd.setTextFont(2);
    lcd.setTextSize(1);
    lcd.setTextDatum(top_left);

    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    char wireBuf[40];
    snprintf(wireBuf, sizeof(wireBuf), "RX->G%d TX->G%d 5V GND", PIN_BT_TX, PIN_BT_RX);
    lcd.drawString(wireBuf, 6, 23);

    lcd.drawFastHLine(6, 40, SCREEN_W - 12, COLOR_DIVIDER);

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.drawString("1.Set SLAVE (saves MAC)", 6, 43);
    lcd.drawString("2.Swap BT05, BtnB->MASTER", 6, 59);
    lcd.drawString("3.Set MASTER (auto-binds)", 6, 75);

    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.drawString("BT05:no EN | HC05:EN->3V3", 6, 93);

    drawFooter("[BtnA] Home    [BtnB] Next", COLOR_FOOTER_BG, TFT_WHITE);
}

void drawRunningHeader(TargetRole role) {
    auto& lcd = M5.Display;
    lcd.fillScreen(TFT_BLACK);
    const bool isMaster = (role == TargetRole::MASTER);
    drawHeader(isMaster ? "Setting MASTER..." : "Setting SLAVE...",
               isMaster ? COLOR_HEADER_MASTER : COLOR_HEADER_SLAVE);

    const char* steps[4] = {
        "1. Check AT",
        isMaster ? "2. Set Master" : "2. Set Slave",
        isMaster ? "3. PIN & Bind" : "3. Set PIN",
        "4. Verify & Reset"
    };
    for (int i = 0; i < 4; ++i) {
        drawRunningStep(i, steps[i], StepState::PENDING);
    }

    char footerBuf[40];
    snprintf(footerBuf, sizeof(footerBuf), "Auto-baud  RX->G%d TX->G%d",
             PIN_BT_TX, PIN_BT_RX);
    drawFooter(footerBuf, COLOR_FOOTER_BG, TFT_LIGHTGREY);
}

void drawRunningStep(int stepIndex, const char* label, StepState state) {
    if (stepIndex < 0 || stepIndex > 3) {
        return;
    }

    auto& lcd = M5.Display;
    const int y = 28 + stepIndex * 21;

    lcd.fillRect(0, y, SCREEN_W, 19, TFT_BLACK);
    lcd.setTextFont(2);
    lcd.setTextSize(1);
    lcd.setTextDatum(top_left);

    uint16_t labelColor = TFT_DARKGREY;
    uint16_t badgeColor = TFT_DARKGREY;
    const char* badge = "[  ]";

    switch (state) {
        case StepState::PENDING:
            labelColor = TFT_DARKGREY;
            badgeColor = TFT_DARKGREY;
            badge = "[  ]";
            break;
        case StepState::RUNNING:
            labelColor = TFT_WHITE;
            badgeColor = TFT_YELLOW;
            badge = "[..]";
            break;
        case StepState::OK:
            labelColor = TFT_WHITE;
            badgeColor = TFT_GREEN;
            badge = "[OK]";
            break;
        case StepState::FAIL:
            labelColor = TFT_RED;
            badgeColor = TFT_RED;
            badge = "[ER]";
            break;
    }

    lcd.setTextColor(labelColor, TFT_BLACK);
    lcd.drawString(label, 6, y);

    lcd.setTextDatum(top_right);
    lcd.setTextColor(badgeColor, TFT_BLACK);
    lcd.drawString(badge, SCREEN_W - 6, y);
    lcd.setTextDatum(top_left);
}

void drawResultScreen(const ConfigResult& result, const String& savedSlaveMac) {
    auto& lcd = M5.Display;
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextFont(2);
    lcd.setTextSize(1);
    lcd.setTextDatum(top_left);

    if (result.success) {
        const bool isMaster = (result.targetRole == TargetRole::MASTER);
        drawHeader(isMaster ? "MASTER READY!" : "SLAVE READY!", COLOR_SUCCESS_BG);

        lcd.setTextColor(TFT_GREEN, TFT_BLACK);
        if (result.isHc06Protocol) {
            lcd.drawString("Role: Slave (HC-06)", 6, 25);
        } else if (result.isBleV4Protocol) {
            lcd.drawString(isMaster ? "Role: Master (BLE 4.0)" : "Role: Slave (BLE 4.0)", 6, 25);
        } else {
            lcd.drawString(isMaster ? "Role: Master (HC-05)" : "Role: Slave (HC-05)", 6, 25);
        }

        char pinBuf[40];
        const char* pinShown = result.appliedPin.length() > 0 ? result.appliedPin.c_str()
                                                              : ZS040_TARGET_PIN;
        snprintf(pinBuf, sizeof(pinBuf), "PIN : %s @%lu",
                 pinShown, static_cast<unsigned long>(result.detectedBaud));
        lcd.drawString(pinBuf, 6, 43);

        lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        if (isMaster) {
            if (result.bindSucceeded && result.boundMac.length() == 12) {
                lcd.setTextColor(TFT_CYAN, TFT_BLACK);
                lcd.drawString("Bind: " + result.boundMac, 6, 61);
            } else if (result.bindAttempted) {
                lcd.drawString("Bind cmd N/A (IMME0 set)", 6, 61);
            } else {
                lcd.drawString("Auto-connect on boot", 6, 61);
            }
            lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
            lcd.drawString("Power both BT05 to link", 6, 86);
        } else {
            if (result.localMac.length() == 12) {
                lcd.setTextColor(TFT_CYAN, TFT_BLACK);
                lcd.drawString("MAC : " + result.localMac, 6, 61);
            } else if (result.deviceName.length() > 0) {
                lcd.drawString("Name: " + truncateText(result.deviceName, 18), 6, 61);
            } else if (result.versionReported.length() > 0) {
                lcd.drawString("FW  : " + truncateText(result.versionReported, 18), 6, 61);
            } else {
                lcd.drawString("Slave MAC saved: " + truncateText(savedSlaveMac, 12), 6, 61);
            }
            lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
            lcd.drawString(result.localMac.length() == 12
                               ? "MAC saved! BtnB->Master"
                               : "Remove EN & repower",
                           6, 86);
        }

        drawFooter("[BtnA] Again  [BtnB] Home", COLOR_FOOTER_BG, TFT_WHITE);
    } else {
        drawHeader("CONFIG FAILED", COLOR_ERROR_BG);

        lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
        String stepStr = "Step: " + truncateText(result.errorStep, 22);
        lcd.drawString(stepStr, 6, 25);

        lcd.setTextColor(TFT_RED, TFT_BLACK);
        String errStr = truncateText(result.errorDetail, 28);
        lcd.drawString(errStr, 6, 43);

        lcd.drawFastHLine(6, 63, SCREEN_W - 12, COLOR_DIVIDER);

        lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        lcd.drawString("BT05: unpair/disconnect", 6, 67);
        lcd.drawString("HC05: EN->3V3 (slow LED)", 6, 85);

        drawFooter("[BtnA] Retry  [BtnB] Home", COLOR_FOOTER_BG, TFT_WHITE);
    }
}

}  // namespace ui
