#pragma once

#include <Arduino.h>
#include <HardwareSerial.h>

enum class TargetRole {
    SLAVE = 0,
    MASTER = 1
};

enum class StepState {
    PENDING,
    RUNNING,
    OK,
    FAIL
};

enum class PinElectricalState {
    DRIVEN_HIGH,
    HELD_LOW,
    FLOATING
};

struct LineDiagnostics {
    PinElectricalState rxPinState = PinElectricalState::FLOATING;  // G33 (connected to module TX)
    PinElectricalState txPinState = PinElectricalState::FLOATING;  // G32 (connected to module RX)

    static const char* stateName(PinElectricalState s);
};

struct ConfigResult {
    bool success = false;
    TargetRole targetRole = TargetRole::SLAVE;
    String errorStep;
    String errorDetail;
    String roleReported;
    String pinReported;
    String versionReported;
    String deviceName;
    String localMac;       // 12-char uppercase hex MAC of configured module (if reported)
    String boundMac;       // 12-char uppercase hex MAC bound in Master mode (if bound)
    String appliedPin;
    uint32_t detectedBaud = 0;
    bool isHc06Protocol = false;
    bool isBleV4Protocol = false;
    bool usedQuotedPin = false;
    bool bindAttempted = false;
    bool bindSucceeded = false;
    LineDiagnostics lineDiag;
};

using StepCallback = void (*)(int stepIndex, const char* label, StepState state);

class ZS040Configurator {
public:
    explicit ZS040Configurator(HardwareSerial& serial);

    static LineDiagnostics diagnoseLines(int rxPin, int txPin);
    static String normalizeMac12(const String& raw);
    static String formatHc05Mac(const String& mac12);

    void begin(int rxPin, int txPin, uint32_t baud);
    void setBaud(uint32_t baud);

    ConfigResult configureModule(int rxPin, int txPin, TargetRole role, const char* pin,
                                 const String& targetSlaveMac12 = "", StepCallback onStep = nullptr);

private:
    HardwareSerial& _serial;
    bool _initialized = false;
    int _rxPin = -1;
    int _txPin = -1;
    uint32_t _baud = 0;

    void flushInput();
    String sendCommand(const char* cmd, uint32_t timeoutMs, bool appendCrlf = true);
    static bool hasError(const String& resp);
    static bool hasOk(const String& resp);
    static bool hasRoleValue(const String& resp, TargetRole role);
    static bool hasPinMatch(const String& resp, const char* pin);
    static String extractValueLine(const String& resp);
};
