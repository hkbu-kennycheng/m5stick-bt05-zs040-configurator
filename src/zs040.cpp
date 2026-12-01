#include "zs040.h"
#include "config.h"

namespace {

PinElectricalState probeSinglePin(int pin) {
    pinMode(pin, INPUT_PULLDOWN);
    delayMicroseconds(250);
    const int valDown = digitalRead(pin);

    pinMode(pin, INPUT_PULLUP);
    delayMicroseconds(250);
    const int valUp = digitalRead(pin);

    if (valDown == HIGH && valUp == HIGH) {
        return PinElectricalState::DRIVEN_HIGH;
    }
    if (valDown == LOW && valUp == LOW) {
        return PinElectricalState::HELD_LOW;
    }
    return PinElectricalState::FLOATING;
}

}  // namespace

const char* LineDiagnostics::stateName(PinElectricalState s) {
    switch (s) {
        case PinElectricalState::DRIVEN_HIGH:
            return "DRIVEN_HIGH";
        case PinElectricalState::HELD_LOW:
            return "HELD_LOW";
        case PinElectricalState::FLOATING:
            return "FLOATING";
    }
    return "UNKNOWN";
}

LineDiagnostics ZS040Configurator::diagnoseLines(int rxPin, int txPin) {
    LineDiagnostics diag;
    diag.rxPinState = probeSinglePin(rxPin);
    diag.txPinState = probeSinglePin(txPin);
    pinMode(rxPin, INPUT_PULLUP);
    pinMode(txPin, INPUT_PULLUP);
    return diag;
}

String ZS040Configurator::normalizeMac12(const String& raw) {
    // Strip prefix like "+LADDR=" or "+ADDR:"
    String body = raw;
    int eqIdx = body.indexOf('=');
    int colonIdx = body.indexOf(':');
    int sepIdx = -1;
    if (eqIdx >= 0 && (colonIdx < 0 || eqIdx < colonIdx)) {
        sepIdx = eqIdx;
    } else if (body.startsWith("+") && colonIdx >= 0) {
        sepIdx = colonIdx;
    }
    if (sepIdx >= 0) {
        body = body.substring(sepIdx + 1);
    }
    body.trim();

    // Classic HC-05 +ADDR:NAP:UAP:LAP may omit leading zeros in each segment
    int c1 = body.indexOf(':');
    int c2 = (c1 >= 0) ? body.indexOf(':', c1 + 1) : -1;
    int c3 = (c2 >= 0) ? body.indexOf(':', c2 + 1) : -1;
    if (c1 > 0 && c2 > c1 && c3 < 0) {
        String p1 = body.substring(0, c1);
        String p2 = body.substring(c1 + 1, c2);
        String p3 = body.substring(c2 + 1);
        while (p1.length() < 4) p1 = "0" + p1;
        while (p2.length() < 2) p2 = "0" + p2;
        while (p3.length() < 6) p3 = "0" + p3;
        body = p1 + p2 + p3;
    }

    String hexOnly;
    for (size_t i = 0; i < body.length(); ++i) {
        char c = body[i];
        if (isxdigit(static_cast<unsigned char>(c))) {
            hexOnly += static_cast<char>(toupper(static_cast<unsigned char>(c)));
        }
    }
    if (hexOnly.length() != 12) {
        return "";
    }
    return hexOnly;
}

String ZS040Configurator::formatHc05Mac(const String& mac12) {
    if (mac12.length() != 12) {
        return "";
    }
    return mac12.substring(0, 4) + "," + mac12.substring(4, 6) + "," + mac12.substring(6, 12);
}

ZS040Configurator::ZS040Configurator(HardwareSerial& serial) : _serial(serial) {}

void ZS040Configurator::begin(int rxPin, int txPin, uint32_t baud) {
    if (_initialized && _rxPin == rxPin && _txPin == txPin) {
        setBaud(baud);
        return;
    }

    if (_initialized) {
        _serial.end();
        _initialized = false;
    }

    pinMode(rxPin, INPUT_PULLUP);
    digitalWrite(txPin, HIGH);
    pinMode(txPin, OUTPUT);
    delay(10);

    _serial.begin(baud, SERIAL_8N1, rxPin, txPin);
    _initialized = true;
    _rxPin = rxPin;
    _txPin = txPin;
    _baud = baud;

    delay(100);
    flushInput();
}

void ZS040Configurator::setBaud(uint32_t baud) {
    if (!_initialized) {
        return;
    }
    if (_baud != baud) {
        _serial.updateBaudRate(baud);
        _baud = baud;
        delay(30);
    }
    flushInput();
}

void ZS040Configurator::flushInput() {
    while (_serial.available() > 0) {
        _serial.read();
    }
}

bool ZS040Configurator::hasError(const String& resp) {
    return resp.length() == 0 || resp.indexOf("ERROR") >= 0 || resp.indexOf("FAIL") >= 0;
}

bool ZS040Configurator::hasOk(const String& resp) {
    if (hasError(resp)) {
        return false;
    }
    if (resp == "OK" || resp.startsWith("OK") || resp.startsWith("+OK")) {
        return true;
    }
    if (resp.indexOf("\nOK") >= 0 || resp.indexOf("\rOK") >= 0) {
        return true;
    }
    return false;
}

bool ZS040Configurator::hasRoleValue(const String& resp, TargetRole role) {
    if (hasError(resp)) {
        return false;
    }
    const char digit = (role == TargetRole::MASTER) ? '1' : '0';
    String colonPat = String(":") + digit;
    String eqPat = String("=") + digit;
    String singleDigit = String(digit);
    return resp.indexOf(colonPat) >= 0 || resp.indexOf(eqPat) >= 0 || resp == singleDigit;
}

bool ZS040Configurator::hasPinMatch(const String& resp, const char* pin) {
    if (hasError(resp)) {
        return false;
    }
    return resp.indexOf(pin) >= 0;
}

String ZS040Configurator::extractValueLine(const String& resp) {
    int start = 0;
    while (start < static_cast<int>(resp.length())) {
        int end = resp.indexOf('\n', start);
        if (end < 0) {
            end = resp.length();
        }
        String line = resp.substring(start, end);
        line.trim();
        if (line.length() > 0 && line != "OK") {
            return line;
        }
        start = end + 1;
    }
    return "";
}

String ZS040Configurator::sendCommand(const char* cmd, uint32_t timeoutMs, bool appendCrlf) {
    flushInput();

    Serial.printf("[BT @%lu%s] >> %s\n",
                  static_cast<unsigned long>(_baud),
                  appendCrlf ? "+CRLF" : "",
                  cmd);
    _serial.print(cmd);
    if (appendCrlf) {
        _serial.print("\r\n");
    }
    _serial.flush();

    String response;
    const uint32_t startMs = millis();
    uint32_t lastByteMs = startMs;

    while (millis() - startMs < timeoutMs) {
        while (_serial.available() > 0) {
            char c = static_cast<char>(_serial.read());
            response += c;
            lastByteMs = millis();
        }

        if (response.length() > 0) {
            if (appendCrlf) {
                const bool endedWithNewline = response.endsWith("\n") || response.endsWith("\r");
                if (endedWithNewline &&
                    (hasOk(response) || response.indexOf("ERROR") >= 0 ||
                     response.indexOf("FAIL") >= 0)) {
                    break;
                }
            }
            if (millis() - lastByteMs >= AT_IDLE_TIMEOUT_MS) {
                break;
            }
        }
        delay(5);
    }

    String cleanLog = response;
    cleanLog.replace("\r", "\\r");
    cleanLog.replace("\n", "\\n");
    Serial.printf("[BT @%lu] << %s\n",
                  static_cast<unsigned long>(_baud),
                  cleanLog.length() > 0 ? cleanLog.c_str() : "(timeout)");

    response.trim();
    return response;
}

ConfigResult ZS040Configurator::configureModule(int rxPin, int txPin, TargetRole role,
                                                const char* pin, const String& targetSlaveMac12,
                                                StepCallback onStep) {
    ConfigResult res;
    res.targetRole = role;
    res.appliedPin = pin;

    const int roleVal = (role == TargetRole::MASTER) ? 1 : 0;
    const char* roleStepLabel = (role == TargetRole::MASTER) ? "2. Set Master" : "2. Set Slave";

    auto notify = [&](int idx, const char* label, StepState state) {
        if (onStep) {
            onStep(idx, label, state);
        }
    };

    if (_initialized) {
        _serial.end();
        _initialized = false;
    }
    res.lineDiag = diagnoseLines(rxPin, txPin);
    Serial.printf("[DIAG] G%d(RX/BT-TX)=%s | G%d(TX/BT-RX)=%s\n",
                  rxPin, LineDiagnostics::stateName(res.lineDiag.rxPinState),
                  txPin, LineDiagnostics::stateName(res.lineDiag.txPinState));

    begin(rxPin, txPin, ZS040_AT_BAUD);

    // ------------------------------------------------------------------------
    // Step 0: Probe AT communication (38400 CRLF -> 9600 CRLF -> other bauds -> 9600 raw)
    // ------------------------------------------------------------------------
    notify(0, "1. Check AT", StepState::RUNNING);

    bool atOk = false;
    String lastAtResp;

    for (int attempt = 0; attempt < AT_HANDSHAKE_RETRIES; ++attempt) {
        lastAtResp = sendCommand("AT", attempt == 0 ? AT_PROBE_TIMEOUT_MS : AT_CMD_TIMEOUT_MS, true);
        if (hasOk(lastAtResp)) {
            atOk = true;
            res.detectedBaud = 38400;
            res.isHc06Protocol = false;
            break;
        }
        delay(100);
    }

    if (!atOk) {
        for (size_t i = 1; i < ZS040_PROBE_BAUD_COUNT; ++i) {
            const uint32_t baud = ZS040_PROBE_BAUDS[i];
            setBaud(baud);
            const int tries = (baud == 9600) ? 2 : 1;
            for (int t = 0; t < tries; ++t) {
                lastAtResp = sendCommand("AT", AT_PROBE_TIMEOUT_MS, true);
                if (hasOk(lastAtResp)) {
                    atOk = true;
                    res.detectedBaud = baud;
                    res.isHc06Protocol = false;
                    break;
                }
                delay(80);
            }
            if (atOk) {
                break;
            }
        }
    }

    if (!atOk) {
        setBaud(9600);
        for (int t = 0; t < 2; ++t) {
            lastAtResp = sendCommand("AT", AT_CMD_TIMEOUT_MS, false);
            if (hasOk(lastAtResp)) {
                atOk = true;
                res.detectedBaud = 9600;
                res.isHc06Protocol = true;
                break;
            }
            delay(100);
        }
    }

    if (!atOk) {
        notify(0, "1. Check AT", StepState::FAIL);
        res.success = false;
        res.errorStep = "AT Handshake";
        if (lastAtResp.length() > 0) {
            res.errorDetail = "Reply: " + extractValueLine(lastAtResp);
        } else if (res.lineDiag.rxPinState == PinElectricalState::FLOATING &&
                   res.lineDiag.txPinState == PinElectricalState::DRIVEN_HIGH) {
            res.errorDetail = "TX/RX swapped? G32=HI";
        } else if (res.lineDiag.rxPinState == PinElectricalState::FLOATING) {
            res.errorDetail = "G33 floating (check wire)";
        } else if (res.lineDiag.rxPinState == PinElectricalState::HELD_LOW) {
            res.errorDetail = "G33 LOW (check 5V/GND)";
        } else {
            res.errorDetail = "No AT reply (unpair/AT mode)";
        }
        return res;
    }

    char step0OkLabel[32];
    snprintf(step0OkLabel, sizeof(step0OkLabel), "1. AT OK @%lu",
             static_cast<unsigned long>(res.detectedBaud));
    notify(0, step0OkLabel, StepState::OK);
    delay(AT_INTER_CMD_DELAY_MS);

    // Read firmware version (non-fatal)
    String verResp = sendCommand(res.isHc06Protocol ? "AT+VERSION" : "AT+VERSION?",
                                 AT_CMD_TIMEOUT_MS, !res.isHc06Protocol);
    if (!hasError(verResp)) {
        String verLine = extractValueLine(verResp);
        int eqIdx = verLine.indexOf('=');
        int colonIdx = verLine.indexOf(':');
        int sepIdx = (eqIdx >= 0) ? eqIdx : colonIdx;
        res.versionReported = (sepIdx >= 0) ? verLine.substring(sepIdx + 1) : verLine;
        res.versionReported.trim();
        if (res.versionReported.indexOf("V4.0 LE") >= 0 ||
            res.versionReported.indexOf("Bluetooth V4") >= 0 ||
            res.versionReported.indexOf("BT05") >= 0 ||
            res.versionReported.indexOf("HMSoft") >= 0) {
            res.isBleV4Protocol = true;
        }
    }
    delay(AT_INTER_CMD_DELAY_MS);

    // ------------------------------------------------------------------------
    // Step 1: Set Role (Slave=0 or Master=1)
    // ------------------------------------------------------------------------
    if (res.isHc06Protocol) {
        if (role == TargetRole::MASTER) {
            notify(1, roleStepLabel, StepState::FAIL);
            res.success = false;
            res.errorStep = "Set Master Mode";
            res.errorDetail = "HC-06 is Slave-only";
            return res;
        }
        notify(1, "2. Slave (HC-06 fixed)", StepState::OK);
        res.roleReported = "Slave (HC-06)";
    } else {
        notify(1, roleStepLabel, StepState::RUNNING);

        bool roleSetOk = false;
        String roleResp;

        if (res.isBleV4Protocol) {
            // Keep BT05 waiting for AT commands while configuring
            sendCommand("AT+IMME1", AT_PROBE_TIMEOUT_MS, true);
            delay(AT_INTER_CMD_DELAY_MS);

            roleResp = sendCommand("AT+ROLE", AT_CMD_TIMEOUT_MS, true);
            if (hasRoleValue(roleResp, role)) {
                roleSetOk = true;
                res.roleReported = extractValueLine(roleResp);
            } else {
                delay(AT_INTER_CMD_DELAY_MS);
                char roleCmdNoEq[24];
                snprintf(roleCmdNoEq, sizeof(roleCmdNoEq), "AT+ROLE%d", roleVal);
                roleResp = sendCommand(roleCmdNoEq, AT_CMD_TIMEOUT_MS, true);
                if (hasOk(roleResp) || hasRoleValue(roleResp, role)) {
                    roleSetOk = true;
                } else {
                    delay(AT_INTER_CMD_DELAY_MS);
                    char roleCmdEq[24];
                    snprintf(roleCmdEq, sizeof(roleCmdEq), "AT+ROLE=%d", roleVal);
                    roleResp = sendCommand(roleCmdEq, AT_CMD_TIMEOUT_MS, true);
                    if (hasOk(roleResp) || hasRoleValue(roleResp, role)) {
                        roleSetOk = true;
                    }
                }

                if (!roleSetOk && roleResp.length() == 0) {
                    // Some BT05 builds reboot when role changes; wait and re-query
                    delay(800);
                    sendCommand("AT", AT_PROBE_TIMEOUT_MS, true);
                    delay(AT_INTER_CMD_DELAY_MS);
                    roleResp = sendCommand("AT+ROLE", AT_CMD_TIMEOUT_MS, true);
                    if (hasRoleValue(roleResp, role)) {
                        roleSetOk = true;
                        res.roleReported = extractValueLine(roleResp);
                    }
                }
            }
        } else {
            // Classic HC-05 syntax: AT+ROLE=0 / AT+ROLE=1
            char roleCmdEq[24];
            snprintf(roleCmdEq, sizeof(roleCmdEq), "AT+ROLE=%d", roleVal);
            roleResp = sendCommand(roleCmdEq, AT_CMD_TIMEOUT_MS, true);
            roleSetOk = hasOk(roleResp) || hasRoleValue(roleResp, role);

            if (!roleSetOk) {
                delay(AT_INTER_CMD_DELAY_MS);
                roleResp = sendCommand("AT+ROLE", AT_CMD_TIMEOUT_MS, true);
                if (hasRoleValue(roleResp, role)) {
                    roleSetOk = true;
                    res.isBleV4Protocol = true;
                    res.roleReported = extractValueLine(roleResp);
                } else {
                    delay(AT_INTER_CMD_DELAY_MS);
                    char roleCmdNoEq[24];
                    snprintf(roleCmdNoEq, sizeof(roleCmdNoEq), "AT+ROLE%d", roleVal);
                    roleResp = sendCommand(roleCmdNoEq, AT_CMD_TIMEOUT_MS, true);
                    if (hasOk(roleResp) || hasRoleValue(roleResp, role)) {
                        roleSetOk = true;
                        res.isBleV4Protocol = true;
                    }
                }
            }
        }

        if (!roleSetOk) {
            notify(1, roleStepLabel, StepState::FAIL);
            res.success = false;
            res.errorStep = (role == TargetRole::MASTER) ? "Set Master Mode" : "Set Slave Mode";
            if (roleResp.indexOf("ERROR=103") >= 0 && role == TargetRole::MASTER) {
                res.errorDetail = "Master unsupported (ERR103)";
            } else {
                res.errorDetail = roleResp.length() == 0
                                      ? "AT+ROLE timeout"
                                      : extractValueLine(roleResp);
            }
            return res;
        }

        notify(1, roleStepLabel, StepState::OK);
        delay(AT_INTER_CMD_DELAY_MS);
    }

    // ------------------------------------------------------------------------
    // Step 2: Set PIN & (for Master) Bind Target Slave MAC
    // ------------------------------------------------------------------------
    const char* step2Label = (role == TargetRole::MASTER) ? "3. PIN & Bind" : "3. Set PIN";
    notify(2, step2Label, StepState::RUNNING);

    if (res.isHc06Protocol) {
        char hc06PinCmd[24];
        snprintf(hc06PinCmd, sizeof(hc06PinCmd), "AT+PIN%s", pin);
        String pinResp = sendCommand(hc06PinCmd, AT_CMD_TIMEOUT_MS, false);
        if (!hasOk(pinResp)) {
            notify(2, step2Label, StepState::FAIL);
            res.success = false;
            res.errorStep = "Set PIN (HC-06)";
            res.errorDetail = pinResp.length() == 0
                                  ? "AT+PIN timeout"
                                  : extractValueLine(pinResp);
            return res;
        }
        res.pinReported = pinResp;
        notify(2, step2Label, StepState::OK);
        notify(3, "4. Verified (OKsetPIN)", StepState::OK);
        res.success = true;
        return res;
    }

    bool pinSetOk = false;
    String pinResp;

    auto tryPinCmd = [&](const char* cmd, const char* expectedPin, bool quoted = false) -> bool {
        pinResp = sendCommand(cmd, AT_CMD_TIMEOUT_MS, true);
        if (hasOk(pinResp) || hasPinMatch(pinResp, expectedPin)) {
            res.appliedPin = expectedPin;
            res.usedQuotedPin = quoted;
            return true;
        }
        delay(AT_INTER_CMD_DELAY_MS);
        return false;
    };

    if (!res.isBleV4Protocol) {
        char cmdUnquoted[32];
        char cmdQuoted[32];
        snprintf(cmdUnquoted, sizeof(cmdUnquoted), "AT+PSWD=%s", pin);
        snprintf(cmdQuoted, sizeof(cmdQuoted), "AT+PSWD=\"%s\"", pin);
        pinSetOk = tryPinCmd(cmdUnquoted, pin, false) || tryPinCmd(cmdQuoted, pin, true);
    }

    if (!pinSetOk) {
        String pin6 = String(pin);
        while (pin6.length() < 6) {
            pin6 += '0';
        }
        char cmdPin4[24], cmdPinEq4[24], cmdPass4[24], cmdPin6[24], cmdPass6[24];
        snprintf(cmdPin4, sizeof(cmdPin4), "AT+PIN%s", pin);
        snprintf(cmdPinEq4, sizeof(cmdPinEq4), "AT+PIN=%s", pin);
        snprintf(cmdPass4, sizeof(cmdPass4), "AT+PASS%s", pin);
        snprintf(cmdPin6, sizeof(cmdPin6), "AT+PIN%s", pin6.c_str());
        snprintf(cmdPass6, sizeof(cmdPass6), "AT+PASS%s", pin6.c_str());

        pinSetOk = tryPinCmd(cmdPin4, pin) ||
                   tryPinCmd(cmdPinEq4, pin) ||
                   tryPinCmd(cmdPass4, pin) ||
                   tryPinCmd(cmdPin6, pin6.c_str()) ||
                   tryPinCmd(cmdPass6, pin6.c_str());
    }

    if (!pinSetOk) {
        notify(2, step2Label, StepState::FAIL);
        res.success = false;
        res.errorStep = "Set PIN";
        res.errorDetail = pinResp.length() == 0
                              ? "AT+PSWD/PIN timeout"
                              : extractValueLine(pinResp);
        return res;
    }

    // Bind target Slave MAC if configuring Master
    if (role == TargetRole::MASTER) {
        delay(AT_INTER_CMD_DELAY_MS);
        String cleanMac = normalizeMac12(targetSlaveMac12);
        if (cleanMac.length() == 12) {
            res.bindAttempted = true;
            if (res.isBleV4Protocol) {
                char bandCmd[32];
                snprintf(bandCmd, sizeof(bandCmd), "AT+BAND%s", cleanMac.c_str());
                String bandResp = sendCommand(bandCmd, AT_CMD_TIMEOUT_MS, true);
                if (!hasError(bandResp)) {
                    res.bindSucceeded = true;
                    res.boundMac = cleanMac;
                } else {
                    delay(AT_INTER_CMD_DELAY_MS);
                    char bandEqCmd[32];
                    snprintf(bandEqCmd, sizeof(bandEqCmd), "AT+BAND=%s", cleanMac.c_str());
                    bandResp = sendCommand(bandEqCmd, AT_CMD_TIMEOUT_MS, true);
                    if (!hasError(bandResp)) {
                        res.bindSucceeded = true;
                        res.boundMac = cleanMac;
                    }
                }
            } else {
                // Classic HC-05: CMODE=0 (fixed address) + BIND=NAP,UAP,LAP
                String hcMac = formatHc05Mac(cleanMac);
                String cmodeResp = sendCommand("AT+CMODE=0", AT_CMD_TIMEOUT_MS, true);
                delay(AT_INTER_CMD_DELAY_MS);
                char bindCmd[36];
                snprintf(bindCmd, sizeof(bindCmd), "AT+BIND=%s", hcMac.c_str());
                String bindResp = sendCommand(bindCmd, AT_CMD_TIMEOUT_MS, true);
                if (hasOk(cmodeResp) && hasOk(bindResp)) {
                    res.bindSucceeded = true;
                    res.boundMac = cleanMac;
                }
            }
        } else if (!res.isBleV4Protocol) {
            // Classic HC-05 without saved MAC: allow connecting to any Slave
            sendCommand("AT+CMODE=1", AT_CMD_TIMEOUT_MS, true);
        }
    }

    notify(2, step2Label, StepState::OK);
    delay(AT_INTER_CMD_DELAY_MS);

    // ------------------------------------------------------------------------
    // Step 3: Verify ROLE, PIN, read local MAC, enable auto-work & reset
    // ------------------------------------------------------------------------
    notify(3, "4. Verify & Reset", StepState::RUNNING);

    String roleCheck = sendCommand(res.isBleV4Protocol ? "AT+ROLE" : "AT+ROLE?",
                                   AT_CMD_TIMEOUT_MS, true);
    if (hasError(roleCheck)) {
        delay(AT_INTER_CMD_DELAY_MS);
        roleCheck = sendCommand(res.isBleV4Protocol ? "AT+ROLE?" : "AT+ROLE",
                                AT_CMD_TIMEOUT_MS, true);
    }
    String roleLine = extractValueLine(roleCheck);
    if (roleLine.length() > 0) {
        res.roleReported = roleLine;
    }

    delay(AT_INTER_CMD_DELAY_MS);

    String pinCheck = sendCommand(res.isBleV4Protocol ? "AT+PIN" : "AT+PSWD?",
                                  AT_CMD_TIMEOUT_MS, true);
    if (hasError(pinCheck) && res.isBleV4Protocol) {
        delay(AT_INTER_CMD_DELAY_MS);
        pinCheck = sendCommand("AT+PASS", AT_CMD_TIMEOUT_MS, true);
    }
    if (hasError(pinCheck)) {
        delay(AT_INTER_CMD_DELAY_MS);
        pinCheck = sendCommand(res.isBleV4Protocol ? "AT+PIN?" : "AT+PSWD",
                               AT_CMD_TIMEOUT_MS, true);
    }
    String pinLine = extractValueLine(pinCheck);
    res.pinReported = pinLine;

    const bool roleMatches = hasRoleValue(roleCheck, role);
    const bool pinMatches = hasPinMatch(pinCheck, res.appliedPin.c_str());

    if (!roleMatches || !pinMatches) {
        notify(3, "4. Verify & Reset", StepState::FAIL);
        res.success = false;
        res.errorStep = "Verification";
        if (!roleMatches) {
            res.errorDetail = "Role mismatch: " + (roleLine.length() ? roleLine : String("none"));
        } else {
            res.errorDetail = "PIN mismatch: " + (pinLine.length() ? pinLine : String("none"));
        }
        return res;
    }

    // Read local MAC address & device name
    delay(AT_INTER_CMD_DELAY_MS);
    String addrResp = sendCommand(res.isBleV4Protocol ? "AT+LADDR" : "AT+ADDR?",
                                  AT_CMD_TIMEOUT_MS, true);
    if (hasError(addrResp) && res.isBleV4Protocol) {
        delay(AT_INTER_CMD_DELAY_MS);
        addrResp = sendCommand("AT+ADDR", AT_CMD_TIMEOUT_MS, true);
    }
    if (!hasError(addrResp)) {
        res.localMac = normalizeMac12(extractValueLine(addrResp));
    }

    if (res.isBleV4Protocol) {
        delay(AT_INTER_CMD_DELAY_MS);
        String nameCheck = sendCommand("AT+NAME", AT_CMD_TIMEOUT_MS, true);
        if (!hasError(nameCheck)) {
            String nameLine = extractValueLine(nameCheck);
            int eqIdx = nameLine.indexOf('=');
            res.deviceName = (eqIdx >= 0) ? nameLine.substring(eqIdx + 1) : nameLine;
            res.deviceName.trim();
        }
        // Enable auto-start/connect on power-on, then reboot
        delay(AT_INTER_CMD_DELAY_MS);
        sendCommand("AT+IMME0", AT_PROBE_TIMEOUT_MS, true);
    }

    delay(AT_INTER_CMD_DELAY_MS);
    sendCommand("AT+RESET", AT_PROBE_TIMEOUT_MS, true);

    notify(3, "4. Verify & Reset", StepState::OK);
    res.success = true;
    return res;
}
