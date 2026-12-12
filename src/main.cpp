#include <Arduino.h>

// ============================================================================
// Pin Definitions
// ============================================================================
constexpr uint8_t M1_STEP_PIN = 19;
constexpr uint8_t M1_DIR_PIN  = 18;

constexpr uint8_t M3_STEP_PIN = 23;
constexpr uint8_t M3_DIR_PIN  = 22;

// ============================================================================
// Stepper Configuration
// ============================================================================
constexpr uint16_t BASE_STEPS_PER_REV = 200; // Standard 1.8 deg/step motor
constexpr uint8_t  STEP_PULSE_US      = 5;   // Safe for A4988, DRV8825, TMC, TB6600
constexpr float    MIN_RPM            = 5.0f;
constexpr float    MAX_RPM            = 600.0f;
constexpr float    RPM_STEP_COARSE    = 10.0f;
constexpr float    RPM_STEP_FINE      = 1.0f;

const uint8_t MICROSTEP_MODES[] = {1, 2, 4, 8, 16};
constexpr size_t NUM_MICROSTEP_MODES = sizeof(MICROSTEP_MODES) / sizeof(MICROSTEP_MODES[0]);

// ============================================================================
// Motor State
// ============================================================================
struct StepperMotor {
    const char* name;
    uint8_t stepPin;
    uint8_t dirPin;
    bool enabled;
    bool dirCW;
    float rpm;
    uint32_t stepIntervalUs;
    uint32_t lastStepUs;
    uint32_t stepCount;
};

enum ControlTarget {
    TARGET_M1 = 1,
    TARGET_M3 = 2,
    TARGET_BOTH = 3
};

StepperMotor motor1 = {"M1", M1_STEP_PIN, M1_DIR_PIN, false, true, 60.0f, 0, 0, 0};
StepperMotor motor3 = {"M3", M3_STEP_PIN, M3_DIR_PIN, false, true, 60.0f, 0, 0, 0};

ControlTarget activeTarget = TARGET_BOTH;
size_t microstepIdx = 0; // Starts at 1x (full step)

// ANSI Escape sequence parser state (handles both standalone ESC and Arrow keys)
enum EscState {
    ESC_IDLE,
    ESC_RECEIVED,
    ESC_BRACKET
};
EscState escState = ESC_IDLE;
uint32_t escTimestampMs = 0;
constexpr uint32_t ESC_TIMEOUT_MS = 20;

// ============================================================================
// Helpers
// ============================================================================
uint32_t computeStepIntervalUs(float rpm) {
    uint32_t stepsPerRev = BASE_STEPS_PER_REV * MICROSTEP_MODES[microstepIdx];
    float stepsPerSec = (rpm * static_cast<float>(stepsPerRev)) / 60.0f;
    if (stepsPerSec < 1.0f) {
        stepsPerSec = 1.0f;
    }
    return static_cast<uint32_t>(1000000.0f / stepsPerSec);
}

void updateMotorTiming(StepperMotor& m) {
    m.stepIntervalUs = computeStepIntervalUs(m.rpm);
}

void applyDirection(StepperMotor& m) {
    digitalWrite(m.dirPin, m.dirCW ? HIGH : LOW);
    delayMicroseconds(5); // DIR setup time before next STEP
}

void stopAllMotors() {
    motor1.enabled = false;
    motor3.enabled = false;
    Serial.println("\n[EMERGENCY STOP] Both motors STOPPED.");
}

void adjustRpm(StepperMotor& m, float delta) {
    m.rpm = constrain(m.rpm + delta, MIN_RPM, MAX_RPM);
    updateMotorTiming(m);
}

void applyRpmDelta(float delta) {
    if (activeTarget == TARGET_M1 || activeTarget == TARGET_BOTH) {
        adjustRpm(motor1, delta);
    }
    if (activeTarget == TARGET_M3 || activeTarget == TARGET_BOTH) {
        adjustRpm(motor3, delta);
    }
}

void setDirection(bool cw) {
    if (activeTarget == TARGET_M1 || activeTarget == TARGET_BOTH) {
        motor1.dirCW = cw;
        applyDirection(motor1);
    }
    if (activeTarget == TARGET_M3 || activeTarget == TARGET_BOTH) {
        motor3.dirCW = cw;
        applyDirection(motor3);
    }
}

void toggleDirection() {
    if (activeTarget == TARGET_M1 || activeTarget == TARGET_BOTH) {
        motor1.dirCW = !motor1.dirCW;
        applyDirection(motor1);
    }
    if (activeTarget == TARGET_M3 || activeTarget == TARGET_BOTH) {
        motor3.dirCW = !motor3.dirCW;
        applyDirection(motor3);
    }
}

void printStatus() {
    const char* targetStr = (activeTarget == TARGET_M1)   ? "M1 ONLY" :
                            (activeTarget == TARGET_M3)   ? "M3 ONLY" : "BOTH (M1+M3)";
    Serial.println("------------------------------------------------------------");
    Serial.printf("Target: %-12s | Microstep: 1/%u (%u steps/rev)\n",
                  targetStr,
                  MICROSTEP_MODES[microstepIdx],
                  BASE_STEPS_PER_REV * MICROSTEP_MODES[microstepIdx]);
    Serial.printf("M1 (STEP 18, DIR 19): %-4s | Dir: %-3s | RPM: %5.1f | Steps: %lu\n",
                  motor1.enabled ? "RUN" : "STOP",
                  motor1.dirCW ? "CW" : "CCW",
                  motor1.rpm,
                  static_cast<unsigned long>(motor1.stepCount));
    Serial.printf("M3 (STEP 22, DIR 23): %-4s | Dir: %-3s | RPM: %5.1f | Steps: %lu\n",
                  motor3.enabled ? "RUN" : "STOP",
                  motor3.dirCW ? "CW" : "CCW",
                  motor3.rpm,
                  static_cast<unsigned long>(motor3.stepCount));
    Serial.println("------------------------------------------------------------");
}

void printHelp() {
    Serial.println("\n=== Dual Stepper Real-World Test Controller ===");
    Serial.println("Motor Selection (Single & Doubly):");
    Serial.println("  1         : Run/Select Motor 1 ONLY (STEP=18, DIR=19)");
    Serial.println("  2 or 3    : Run/Select Motor 3 ONLY (STEP=22, DIR=23)");
    Serial.println("  b         : Run/Select BOTH Motors (Doubly)");
    Serial.println("  SPACE     : Start / Pause active target motor(s)");
    Serial.println("  ESC / s   : EMERGENCY STOP both motors");
    Serial.println("Speed (RPM):");
    Serial.println("  + or UP   : Increase RPM (+10)");
    Serial.println("  - or DOWN : Decrease RPM (-10)");
    Serial.println("  ] / [     : Fine RPM +1 / -1");
    Serial.println("Direction & Config:");
    Serial.println("  d / RIGHT : Toggle direction (CW <-> CCW) on active target");
    Serial.println("  f / r     : Set Forward (CW) / Reverse (CCW) on active target");
    Serial.println("  i         : Invert M3 direction relative to M1 (differential mode)");
    Serial.println("  m         : Cycle microstepping (1x, 2x, 4x, 8x, 16x)");
    Serial.println("  h or ?    : Show this help & status");
    printStatus();
}

void handleCommand(char c) {
    switch (c) {
        case '1':
            activeTarget = TARGET_M1;
            motor1.enabled = true;
            motor3.enabled = false;
            printStatus();
            break;

        case '2':
        case '3':
            activeTarget = TARGET_M3;
            motor1.enabled = false;
            motor3.enabled = true;
            printStatus();
            break;

        case 'b':
        case 'B':
            activeTarget = TARGET_BOTH;
            motor1.enabled = true;
            motor3.enabled = true;
            printStatus();
            break;

        case ' ': {
            bool anyRunning = (activeTarget == TARGET_M1 && motor1.enabled) ||
                              (activeTarget == TARGET_M3 && motor3.enabled) ||
                              (activeTarget == TARGET_BOTH && (motor1.enabled || motor3.enabled));
            bool nextState = !anyRunning;
            if (activeTarget == TARGET_M1 || activeTarget == TARGET_BOTH) {
                motor1.enabled = nextState;
            }
            if (activeTarget == TARGET_M3 || activeTarget == TARGET_BOTH) {
                motor3.enabled = nextState;
            }
            printStatus();
            break;
        }

        case 's':
        case 'S':
            stopAllMotors();
            printStatus();
            break;

        case '+':
        case '=':
            applyRpmDelta(RPM_STEP_COARSE);
            printStatus();
            break;

        case '-':
        case '_':
            applyRpmDelta(-RPM_STEP_COARSE);
            printStatus();
            break;

        case ']':
            applyRpmDelta(RPM_STEP_FINE);
            printStatus();
            break;

        case '[':
            applyRpmDelta(-RPM_STEP_FINE);
            printStatus();
            break;

        case 'd':
        case 'D':
            toggleDirection();
            printStatus();
            break;

        case 'f':
        case 'F':
            setDirection(true);
            printStatus();
            break;

        case 'r':
        case 'R':
            setDirection(false);
            printStatus();
            break;

        case 'i':
        case 'I':
            motor3.dirCW = !motor1.dirCW;
            applyDirection(motor3);
            Serial.println("[INFO] M3 direction inverted relative to M1.");
            printStatus();
            break;

        case 'm':
        case 'M':
            microstepIdx = (microstepIdx + 1) % NUM_MICROSTEP_MODES;
            updateMotorTiming(motor1);
            updateMotorTiming(motor3);
            printStatus();
            break;

        case 'h':
        case 'H':
        case '?':
            printHelp();
            break;

        case '\r':
        case '\n':
            break;

        default:
            break;
    }
}

void processSerialInput() {
    // If standalone ESC was pressed and no '[' followed within timeout, trigger Emergency Stop
    if (escState == ESC_RECEIVED && (millis() - escTimestampMs) >= ESC_TIMEOUT_MS) {
        escState = ESC_IDLE;
        stopAllMotors();
        printStatus();
    }

    while (Serial.available() > 0) {
        uint8_t byteIn = static_cast<uint8_t>(Serial.read());

        if (escState == ESC_IDLE) {
            if (byteIn == 0x1B) { // ESC
                escState = ESC_RECEIVED;
                escTimestampMs = millis();
            } else {
                handleCommand(static_cast<char>(byteIn));
            }
        } else if (escState == ESC_RECEIVED) {
            if (byteIn == '[') {
                escState = ESC_BRACKET;
            } else {
                // Standalone ESC followed by another key
                escState = ESC_IDLE;
                stopAllMotors();
                printStatus();
                handleCommand(static_cast<char>(byteIn));
            }
        } else if (escState == ESC_BRACKET) {
            escState = ESC_IDLE;
            switch (byteIn) {
                case 'A': // Up Arrow -> Increase RPM
                    applyRpmDelta(RPM_STEP_COARSE);
                    printStatus();
                    break;
                case 'B': // Down Arrow -> Decrease RPM
                    applyRpmDelta(-RPM_STEP_COARSE);
                    printStatus();
                    break;
                case 'C': // Right Arrow -> Toggle Direction
                    toggleDirection();
                    printStatus();
                    break;
                case 'D': // Left Arrow -> Toggle Direction
                    toggleDirection();
                    printStatus();
                    break;
                default:
                    break;
            }
        }
    }
}

void stepMotorIfDue(StepperMotor& m, uint32_t nowUs) {
    if (!m.enabled) {
        return;
    }
    if (static_cast<uint32_t>(nowUs - m.lastStepUs) >= m.stepIntervalUs) {
        m.lastStepUs = nowUs;
        digitalWrite(m.stepPin, HIGH);
        delayMicroseconds(STEP_PULSE_US);
        digitalWrite(m.stepPin, LOW);
        m.stepCount++;
    }
}

// ============================================================================
// Arduino Entry Points
// ============================================================================
void setup() {
    Serial.begin(115200);

    pinMode(M1_STEP_PIN, OUTPUT);
    pinMode(M1_DIR_PIN, OUTPUT);
    pinMode(M3_STEP_PIN, OUTPUT);
    pinMode(M3_DIR_PIN, OUTPUT);

    digitalWrite(M1_STEP_PIN, LOW);
    digitalWrite(M3_STEP_PIN, LOW);

    applyDirection(motor1);
    applyDirection(motor3);
    updateMotorTiming(motor1);
    updateMotorTiming(motor3);

    delay(500);
    printHelp();
}

void loop() {
    processSerialInput();

    uint32_t nowUs = micros();
    stepMotorIfDue(motor1, nowUs);
    stepMotorIfDue(motor3, nowUs);
}
