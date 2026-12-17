#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <math.h>
#include "web_ui.h"

// ============================================================================
// Pin Definitions (from .workspace/connection.md)
// ============================================================================
constexpr uint8_t I2C_SDA_PIN = 33;
constexpr uint8_t I2C_SCL_PIN = 32;

constexpr uint8_t M1_STEP_PIN = 19;
constexpr uint8_t M1_DIR_PIN  = 18;

constexpr uint8_t M2_STEP_PIN = 23;
constexpr uint8_t M2_DIR_PIN  = 22;

// ============================================================================
// Hardware & Motor Configuration
// ============================================================================
constexpr uint16_t BASE_STEPS_PER_REV = 200;   // 1.8 deg/step stepper motor
constexpr uint8_t  MICROSTEPPING      = 16;    // MS1/MS2/MS3 connected to 3.3V (HIGH) -> 1/16 step
constexpr uint32_t STEPS_PER_REV      = BASE_STEPS_PER_REV * MICROSTEPPING;

float    maxRpm             = 300.0f; // Current motor speed cap (RPM)
constexpr float    MIN_ACTIVE_RPM     = 0.5f;  // Deadband below which motors hold still
constexpr uint8_t  STEP_PULSE_US      = 5;     // Step pulse width (us) for A4988/DRV8825

// Complementary motor direction:
// M1 forward = HIGH, M2 forward = LOW (complement of M1 due to mirrored mounting/wiring).
// Flip INVERT_DRIVE_DIRECTION if the robot drives away from a lean instead of into it.
constexpr uint8_t  M1_FORWARD_LEVEL       = HIGH;
constexpr uint8_t  M2_FORWARD_LEVEL       = (M1_FORWARD_LEVEL == HIGH) ? LOW : HIGH;
constexpr bool     INVERT_DRIVE_DIRECTION = false;

// ============================================================================
// Wi-Fi AP & Mobile Control Configuration
// ============================================================================
constexpr const char* WIFI_AP_SSID     = "BaBot-AP";
constexpr const char* WIFI_AP_PASS     = "babot1234"; // Min 8 chars for WPA2
constexpr uint32_t    CMD_TIMEOUT_MS   = 450;         // Failsafe stop if no heartbeat
float                 driveLeanDeg     = 2.0f;        // Forward/Backward lean angle offset
float                 turnDiffRpmLimit = 15.0f;       // Differential RPM for Left/Right turn
constexpr uint32_t    WS_TELEMETRY_MS  = 150;         // Web UI telemetry rate (~6.6 Hz)

// ============================================================================
// MPU6500 Configuration (WHO_AM_I = 0x70 @ 0x68)
// ============================================================================
constexpr uint8_t  MPU_ADDR             = 0x68;
constexpr uint32_t I2C_CLOCK_HZ         = 400000;

constexpr uint8_t  MPU_REG_SMPLRT_DIV   = 0x19;
constexpr uint8_t  MPU_REG_CONFIG       = 0x1A;
constexpr uint8_t  MPU_REG_GYRO_CONFIG  = 0x1B;
constexpr uint8_t  MPU_REG_ACCEL_CONFIG = 0x1C;
constexpr uint8_t  MPU_REG_ACCEL_XOUT_H = 0x3B;
constexpr uint8_t  MPU_REG_PWR_MGMT_1   = 0x6B;
constexpr uint8_t  MPU_REG_WHO_AM_I     = 0x75;

constexpr float    ACCEL_SCALE_LSB_PER_G   = 16384.0f;
constexpr float    GYRO_SCALE_LSB_PER_DEGS = 65.5f;

// Accel 1st column (ax) = forward/backward face axis, 3rd column (az) = vertical (gravity)
// Gyro  2nd column (gy) = pitch tilt rate (deg/s)
constexpr int8_t   ACCEL_PITCH_SIGN = 1;
constexpr int8_t   GYRO_PITCH_SIGN  = 1;

// ============================================================================
// Control Loop, Kalman Filter & Cascade PID Configuration
// ============================================================================
constexpr uint32_t LOOP_INTERVAL_US   = 5000;  // 200 Hz control loop
constexpr uint32_t TELEMETRY_MS       = 100;   // 10 Hz Serial telemetry
constexpr float    FALL_ANGLE_DEG     = 45.0f; // Safety cutoff tilt angle
constexpr float    REARM_ANGLE_DEG    = 5.0f;  // Must be within +-5 deg to auto-rearm
constexpr float    MAX_POS_LEAN_DEG   = 3.5f;  // Max lean offset commanded by Cascade outer loop

// Inner Loop (Balance PID)
float kp          = 3.0f;
float ki          = 0.0f;
float kd          = 0.12f;
float targetAngle = 0.0f; // Optimal upright setpoint (deg)

// Outer Loop (Cascade Position-Hold PID using ISR step counts)
bool  positionHoldEnabled = true;    // Enabled by default; toggle with 'k' or Web UI
float posKp               = 0.0025f; // deg per step error (3200 steps = 1 wheel rev)
float posKd               = 0.0015f; // deg per (steps/sec)

// ============================================================================
// 1D Kalman Filter (Angle + Gyro Bias)
// ============================================================================
struct KalmanFilter {
    float qAngle   = 0.001f;
    float qBias    = 0.003f;
    float rMeasure = 0.03f;

    float angle = 0.0f;
    float bias  = 0.0f;
    float rate  = 0.0f;
    float P[2][2] = {{0.0f, 0.0f}, {0.0f, 0.0f}};

    void reset(float initialAngle) {
        angle = initialAngle;
        bias  = 0.0f;
        rate  = 0.0f;
        P[0][0] = P[0][1] = P[1][0] = P[1][1] = 0.0f;
    }

    float update(float newAngle, float newRate, float dt) {
        rate = newRate - bias;
        angle += dt * rate;

        P[0][0] += dt * (dt * P[1][1] - P[0][1] - P[1][0] + qAngle);
        P[0][1] -= dt * P[1][1];
        P[1][0] -= dt * P[1][1];
        P[1][1] += qBias * dt;

        const float S  = P[0][0] + rMeasure;
        const float K0 = P[0][0] / S;
        const float K1 = P[1][0] / S;
        const float y  = newAngle - angle;

        angle += K0 * y;
        bias  += K1 * y;

        const float p00Temp = P[0][0];
        const float p01Temp = P[0][1];
        P[0][0] -= K0 * p00Temp;
        P[0][1] -= K0 * p01Temp;
        P[1][0] -= K1 * p00Temp;
        P[1][1] -= K1 * p01Temp;

        return angle;
    }
};

// ============================================================================
// Enums & Global State
// ============================================================================
enum TelemetryMode : uint8_t {
    LOG_OFF     = 0,
    LOG_INPLACE = 1,
    LOG_SCROLL  = 2
};

enum DriveCommand : uint8_t {
    CMD_STOP = 0,
    CMD_FWD,
    CMD_BACK,
    CMD_LEFT,
    CMD_RIGHT
};

const char* telemetryModeName(TelemetryMode mode) {
    switch (mode) {
        case LOG_INPLACE: return "IN-PLACE";
        case LOG_SCROLL:  return "SCROLL";
        default:          return "OFF";
    }
}

KalmanFilter kalman;
float gyroYOffsetDegS = 0.0f;
float pidIntegral     = 0.0f;
float currentRpm      = 0.0f;

// Cascade position-hold & remote drive state
float targetSteps      = 0.0f;
float posSteps         = 0.0f;
float velStepsPerSec   = 0.0f;
float prevPosSteps     = 0.0f;
float driveAngleOffset = 0.0f;
float turnDiffRpm      = 0.0f;
DriveCommand driveCmd  = CMD_STOP;
uint32_t lastDriveMs   = 0;

bool motorsArmed            = true;
bool robotFallen            = false;
bool mpuReady               = false;
TelemetryMode telemetryMode = LOG_OFF;

// Independent Dual-Stepper ISR State (20 kHz hardware timer)
volatile bool     isrM1Active      = false;
volatile uint8_t  isrM1Dir         = M1_FORWARD_LEVEL;
volatile int8_t   isrM1StepSign    = 1;
volatile uint32_t isrM1PeriodTicks = 0;
volatile uint32_t isrM1TickCounter = 0;
volatile int32_t  isrM1StepPos     = 0;

volatile bool     isrM2Active      = false;
volatile uint8_t  isrM2Dir         = M2_FORWARD_LEVEL;
volatile int8_t   isrM2StepSign    = 1;
volatile uint32_t isrM2PeriodTicks = 0;
volatile uint32_t isrM2TickCounter = 0;
volatile int32_t  isrM2StepPos     = 0;

hw_timer_t* stepTimer = nullptr;
portMUX_TYPE timerMux = portMUX_INITIALIZER_UNLOCKED;

constexpr uint32_t STEP_ISR_FREQ_HZ = 20000; // 50 us tick resolution

WebServer httpServer(80);
WebSocketsServer wsServer(81);

// ============================================================================
// Stepper Timer ISR (20 kHz, Independent M1 & M2)
// ============================================================================
void IRAM_ATTR onStepTimer() {
    bool pulseM1 = false;
    bool pulseM2 = false;

    if (isrM1Active && isrM1PeriodTicks > 0) {
        uint32_t t1 = isrM1TickCounter + 1;
        if (t1 >= isrM1PeriodTicks) {
            isrM1TickCounter = 0;
            pulseM1 = true;
        } else {
            isrM1TickCounter = t1;
        }
    } else {
        isrM1TickCounter = 0;
    }

    if (isrM2Active && isrM2PeriodTicks > 0) {
        uint32_t t2 = isrM2TickCounter + 1;
        if (t2 >= isrM2PeriodTicks) {
            isrM2TickCounter = 0;
            pulseM2 = true;
        } else {
            isrM2TickCounter = t2;
        }
    } else {
        isrM2TickCounter = 0;
    }

    if (pulseM1) {
        digitalWrite(M1_DIR_PIN, isrM1Dir);
        digitalWrite(M1_STEP_PIN, HIGH);
        isrM1StepPos = isrM1StepPos + isrM1StepSign;
    }
    if (pulseM2) {
        digitalWrite(M2_DIR_PIN, isrM2Dir);
        digitalWrite(M2_STEP_PIN, HIGH);
        isrM2StepPos = isrM2StepPos + isrM2StepSign;
    }
    if (pulseM1 || pulseM2) {
        delayMicroseconds(STEP_PULSE_US);
        if (pulseM1) digitalWrite(M1_STEP_PIN, LOW);
        if (pulseM2) digitalWrite(M2_STEP_PIN, LOW);
    }
}

uint32_t rpmToTicks(float absRpm) {
    const float stepsPerSec = (absRpm * static_cast<float>(STEPS_PER_REV)) / 60.0f;
    uint32_t ticks = static_cast<uint32_t>(static_cast<float>(STEP_ISR_FREQ_HZ) / stepsPerSec + 0.5f);
    return (ticks < 2) ? 2 : ticks;
}

void setMotorsDifferentialRpm(float m1SignedRpm, float m2SignedRpm) {
    const float m1Clamped = constrain(m1SignedRpm, -maxRpm, maxRpm);
    const float m2Clamped = constrain(m2SignedRpm, -maxRpm, maxRpm);
    currentRpm = (m1Clamped + m2Clamped) * 0.5f;

    if (!motorsArmed || robotFallen) {
        portENTER_CRITICAL(&timerMux);
        isrM1Active = false;
        isrM2Active = false;
        isrM1PeriodTicks = 0;
        isrM2PeriodTicks = 0;
        portEXIT_CRITICAL(&timerMux);
        currentRpm = 0.0f;
        return;
    }

    const bool m1Active = fabsf(m1Clamped) >= MIN_ACTIVE_RPM;
    const bool m2Active = fabsf(m2Clamped) >= MIN_ACTIVE_RPM;

    bool m1Fwd = (m1Clamped >= 0.0f);
    bool m2Fwd = (m2Clamped >= 0.0f);
    if (INVERT_DRIVE_DIRECTION) {
        m1Fwd = !m1Fwd;
        m2Fwd = !m2Fwd;
    }

    const uint8_t  m1Dir   = m1Fwd ? M1_FORWARD_LEVEL : !M1_FORWARD_LEVEL;
    const uint8_t  m2Dir   = m2Fwd ? M2_FORWARD_LEVEL : !M2_FORWARD_LEVEL;
    const int8_t   m1Sign  = (m1Clamped >= 0.0f) ? 1 : -1;
    const int8_t   m2Sign  = (m2Clamped >= 0.0f) ? 1 : -1;
    const uint32_t m1Ticks = m1Active ? rpmToTicks(fabsf(m1Clamped)) : 0;
    const uint32_t m2Ticks = m2Active ? rpmToTicks(fabsf(m2Clamped)) : 0;

    portENTER_CRITICAL(&timerMux);
    isrM1Dir         = m1Dir;
    isrM1StepSign    = m1Sign;
    isrM1PeriodTicks = m1Ticks;
    isrM1Active      = m1Active;

    isrM2Dir         = m2Dir;
    isrM2StepSign    = m2Sign;
    isrM2PeriodTicks = m2Ticks;
    isrM2Active      = m2Active;
    portEXIT_CRITICAL(&timerMux);
}

void latchCurrentPosition() {
    portENTER_CRITICAL(&timerMux);
    const int32_t m1 = isrM1StepPos;
    const int32_t m2 = isrM2StepPos;
    portEXIT_CRITICAL(&timerMux);

    posSteps     = (static_cast<float>(m1) + static_cast<float>(m2)) * 0.5f;
    targetSteps  = posSteps;
    prevPosSteps = posSteps;
}

// ============================================================================
// Raw Wire I2C Helpers for MPU6500 (WHO_AM_I = 0x70)
// ============================================================================
bool mpuWriteByte(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission(true) == 0;
}

bool mpuReadBytes(uint8_t reg, uint8_t count, uint8_t* buf) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    const uint8_t received = Wire.requestFrom(MPU_ADDR, count, static_cast<uint8_t>(true));
    if (received != count) {
        return false;
    }
    for (uint8_t i = 0; i < count; i++) {
        buf[i] = Wire.read();
    }
    return true;
}

bool initMPU6500() {
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.setClock(I2C_CLOCK_HZ);
    Wire.setTimeOut(20);

    uint8_t whoAmI = 0;
    if (!mpuReadBytes(MPU_REG_WHO_AM_I, 1, &whoAmI)) {
        Serial.println("[MPU6500] ERROR: I2C read WHO_AM_I failed on SDA=33, SCL=32 @ 0x68.");
        return false;
    }
    Serial.printf("[MPU6500] WHO_AM_I = 0x%02X ", whoAmI);
    if (whoAmI == 0x70) {
        Serial.println("(MPU6500 detected)");
    } else if (whoAmI == 0x68) {
        Serial.println("(MPU6050 detected)");
    } else {
        Serial.println("(Unexpected ID, continuing with register init)");
    }

    if (!mpuWriteByte(MPU_REG_PWR_MGMT_1, 0x01)) {
        Serial.println("[MPU6500] ERROR: Failed to wake sensor (PWR_MGMT_1).");
        return false;
    }
    delay(50);

    mpuWriteByte(MPU_REG_CONFIG, 0x03);       // ~44 Hz accel / ~42 Hz gyro DLPF
    mpuWriteByte(MPU_REG_SMPLRT_DIV, 0x04);   // 200 Hz sample rate
    mpuWriteByte(MPU_REG_GYRO_CONFIG, 0x08);  // +-500 deg/s
    mpuWriteByte(MPU_REG_ACCEL_CONFIG, 0x00); // +-2g

    delay(20);
    return true;
}

bool readMPU6500(float& accelPitchDeg, float& gyroPitchDegS) {
    uint8_t buf[14];
    if (!mpuReadBytes(MPU_REG_ACCEL_XOUT_H, 14, buf)) {
        return false;
    }

    const int16_t axRaw = static_cast<int16_t>((buf[0] << 8) | buf[1]);
    const int16_t azRaw = static_cast<int16_t>((buf[4] << 8) | buf[5]);
    const int16_t gyRaw = static_cast<int16_t>((buf[10] << 8) | buf[11]);

    const float ax = static_cast<float>(axRaw) / ACCEL_SCALE_LSB_PER_G;
    const float az = static_cast<float>(azRaw) / ACCEL_SCALE_LSB_PER_G;

    accelPitchDeg = static_cast<float>(ACCEL_PITCH_SIGN) * atan2f(-ax, az) * RAD_TO_DEG;

    const float gy = static_cast<float>(gyRaw) / GYRO_SCALE_LSB_PER_DEGS;
    gyroPitchDegS = static_cast<float>(GYRO_PITCH_SIGN) * (gy - gyroYOffsetDegS);

    return true;
}

void calibrateGyroY() {
    Serial.println("[CAL] Calibrating Gyro Y bias (keep robot still)...");
    constexpr int SAMPLES = 200;
    float sumGy = 0.0f;
    float sumAccelAngle = 0.0f;
    int valid = 0;

    gyroYOffsetDegS = 0.0f;
    for (int i = 0; i < SAMPLES; i++) {
        uint8_t buf[14];
        if (mpuReadBytes(MPU_REG_ACCEL_XOUT_H, 14, buf)) {
            const int16_t axRaw = static_cast<int16_t>((buf[0] << 8) | buf[1]);
            const int16_t azRaw = static_cast<int16_t>((buf[4] << 8) | buf[5]);
            const int16_t gyRaw = static_cast<int16_t>((buf[10] << 8) | buf[11]);

            const float ax = static_cast<float>(axRaw) / ACCEL_SCALE_LSB_PER_G;
            const float az = static_cast<float>(azRaw) / ACCEL_SCALE_LSB_PER_G;
            const float gy = static_cast<float>(gyRaw) / GYRO_SCALE_LSB_PER_DEGS;

            sumAccelAngle += static_cast<float>(ACCEL_PITCH_SIGN) * atan2f(-ax, az) * RAD_TO_DEG;
            sumGy += gy;
            valid++;
        }
        delay(5);
    }

    if (valid > 0) {
        gyroYOffsetDegS = sumGy / static_cast<float>(valid);
        const float initAngle = sumAccelAngle / static_cast<float>(valid);
        kalman.reset(initAngle);
        Serial.printf("[CAL] Done. GyroY offset = %.3f deg/s | Init angle = %.2f deg\n",
                      gyroYOffsetDegS, initAngle);
    } else {
        Serial.println("[CAL] WARNING: No valid samples during calibration.");
    }
}

// ============================================================================
// Movement & WebSocket Handlers
// ============================================================================
void applyDriveStop() {
    if (driveCmd != CMD_STOP) {
        driveCmd         = CMD_STOP;
        driveAngleOffset = 0.0f;
        turnDiffRpm      = 0.0f;
        latchCurrentPosition();
    } else {
        driveAngleOffset = 0.0f;
        turnDiffRpm      = 0.0f;
    }
}

void handleRemoteCommand(const String& cmd) {
    lastDriveMs = millis();

    if (cmd == "F") {
        driveCmd         = CMD_FWD;
        driveAngleOffset = driveLeanDeg;
        turnDiffRpm      = 0.0f;
    } else if (cmd == "B") {
        driveCmd         = CMD_BACK;
        driveAngleOffset = -driveLeanDeg;
        turnDiffRpm      = 0.0f;
    } else if (cmd == "L") {
        driveCmd         = CMD_LEFT;
        driveAngleOffset = 0.0f;
        turnDiffRpm      = -turnDiffRpmLimit;
    } else if (cmd == "R") {
        driveCmd         = CMD_RIGHT;
        driveAngleOffset = 0.0f;
        turnDiffRpm      = turnDiffRpmLimit;
    } else if (cmd == "S") {
        applyDriveStop();
    } else if (cmd == "HOLD_ON") {
        positionHoldEnabled = true;
        latchCurrentPosition();
    } else if (cmd == "HOLD_OFF") {
        positionHoldEnabled = false;
    } else if (cmd == "ARM") {
        motorsArmed = true;
        latchCurrentPosition();
    } else if (cmd == "DISARM") {
        motorsArmed = false;
        pidIntegral = 0.0f;
        setMotorsDifferentialRpm(0.0f, 0.0f);
    } else if (cmd == "ZERO") {
        targetAngle = kalman.angle;
        pidIntegral = 0.0f;
        latchCurrentPosition();
    } else if (cmd.startsWith("CFG:")) {
        float v[9];
        int start = 4;
        int idx = 0;
        while (idx < 9 && start <= static_cast<int>(cmd.length())) {
            int comma = cmd.indexOf(',', start);
            String tok = (comma < 0) ? cmd.substring(start) : cmd.substring(start, comma);
            v[idx++] = tok.toFloat();
            if (comma < 0) break;
            start = comma + 1;
        }
        if (idx == 9) {
            kp               = v[0];
            ki               = v[1];
            kd               = v[2];
            targetAngle      = v[3];
            posKp            = v[4];
            posKd            = v[5];
            maxRpm           = constrain(v[6], 5.0f, 200.0f);
            driveLeanDeg     = constrain(v[7], 0.2f, 10.0f);
            turnDiffRpmLimit = constrain(v[8], 1.0f, 60.0f);
            pidIntegral      = 0.0f;
            Serial.printf("[WS-CFG] Kp=%.3f Ki=%.3f Kd=%.3f Tgt=%.2f PosKp=%.4f PosKd=%.4f MaxRPM=%.1f\n",
                          kp, ki, kd, targetAngle, posKp, posKd, maxRpm);
        }
    } else if (cmd.startsWith("PID:")) {
        const int c1 = cmd.indexOf(',', 4);
        const int c2 = (c1 > 0) ? cmd.indexOf(',', c1 + 1) : -1;
        if (c1 > 0 && c2 > c1) {
            kp = cmd.substring(4, c1).toFloat();
            ki = cmd.substring(c1 + 1, c2).toFloat();
            kd = cmd.substring(c2 + 1).toFloat();
            pidIntegral = 0.0f;
            Serial.printf("[WS-PID] Kp=%.3f Ki=%.3f Kd=%.3f\n", kp, ki, kd);
        }
    }
}

void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
    if (type == WStype_TEXT) {
        String msg;
        msg.reserve(length + 1);
        for (size_t i = 0; i < length; i++) {
            msg += static_cast<char>(payload[i]);
        }
        msg.trim();
        handleRemoteCommand(msg);
    } else if (type == WStype_DISCONNECTED) {
        applyDriveStop();
    }
}

void setupWiFiAndWeb() {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    IPAddress ip = WiFi.softAPIP();

    httpServer.on("/", HTTP_GET, []() {
        httpServer.send_P(200, "text/html", INDEX_HTML);
    });
    httpServer.begin();

    wsServer.begin();
    wsServer.onEvent(onWebSocketEvent);

    Serial.printf("[WIFI] AP '%s' (pass: %s) -> http://%s/\n",
                  WIFI_AP_SSID, WIFI_AP_PASS, ip.toString().c_str());
}

// ============================================================================
// Serial Live-Tuning & Commands
// ============================================================================
void printHelp() {
    Serial.println("\n--- Self-Balancing Robot Commands ---");
    Serial.println("  p<val> : Set Balance Kp   (e.g. p3.5)");
    Serial.println("  i<val> : Set Balance Ki   (e.g. i0.4)");
    Serial.println("  d<val> : Set Balance Kd   (e.g. d0.15)");
    Serial.println("  t<val> : Set Target Angle (e.g. t0.5)");
    Serial.println("  o<val> : Set Cascade Pos Kp (e.g. o0.0025)");
    Serial.println("  q<val> : Set Cascade Pos Kd (e.g. q0.0015)");
    Serial.println("  k      : Toggle Cascade Position-Hold ON/OFF");
    Serial.println("  z      : Zero target angle & position to current state");
    Serial.println("  c      : Re-calibrate gyro bias (hold still)");
    Serial.println("  s      : Toggle motor arm/stop");
    Serial.println("  v      : Cycle telemetry logging (OFF -> IN-PLACE -> SCROLL), or v0/v1/v2");
    Serial.println("  h      : Print this help");
    Serial.printf("Current: Kp=%.3f Ki=%.3f Kd=%.3f Target=%.2f deg | PosHold=%s (o=%.4f q=%.4f) | Armed=%s Log=%s\n\n",
                  kp, ki, kd, targetAngle,
                  positionHoldEnabled ? "ON" : "OFF", posKp, posKd,
                  motorsArmed ? "YES" : "NO", telemetryModeName(telemetryMode));
}

void handleSerial() {
    static String cmdBuf;
    while (Serial.available() > 0) {
        char ch = static_cast<char>(Serial.read());
        if (ch == '\n' || ch == '\r') {
            cmdBuf.trim();
            if (cmdBuf.length() > 0) {
                if (telemetryMode == LOG_INPLACE) {
                    Serial.println();
                }
                const char key = tolower(cmdBuf.charAt(0));
                const String arg = cmdBuf.substring(1);
                const float val = arg.toFloat();
                switch (key) {
                    case 'p':
                        kp = val;
                        Serial.printf("[PID] Kp = %.3f\n", kp);
                        break;
                    case 'i':
                        ki = val;
                        pidIntegral = 0.0f;
                        Serial.printf("[PID] Ki = %.3f (integral reset)\n", ki);
                        break;
                    case 'd':
                        kd = val;
                        Serial.printf("[PID] Kd = %.3f\n", kd);
                        break;
                    case 't':
                        targetAngle = val;
                        Serial.printf("[PID] Target Angle = %.2f deg\n", targetAngle);
                        break;
                    case 'o':
                        posKp = val;
                        Serial.printf("[CASCADE] Pos Kp = %.5f\n", posKp);
                        break;
                    case 'q':
                        posKd = val;
                        Serial.printf("[CASCADE] Pos Kd = %.5f\n", posKd);
                        break;
                    case 'k':
                        positionHoldEnabled = !positionHoldEnabled;
                        if (positionHoldEnabled) {
                            latchCurrentPosition();
                        }
                        Serial.printf("[CASCADE] Position-Hold %s\n", positionHoldEnabled ? "ON" : "OFF");
                        break;
                    case 'z':
                        targetAngle = kalman.angle;
                        pidIntegral = 0.0f;
                        latchCurrentPosition();
                        Serial.printf("[PID] Zeroed Target Angle = %.2f deg & Position\n", targetAngle);
                        break;
                    case 'c':
                        setMotorsDifferentialRpm(0.0f, 0.0f);
                        calibrateGyroY();
                        pidIntegral = 0.0f;
                        latchCurrentPosition();
                        break;
                    case 's':
                        motorsArmed = !motorsArmed;
                        if (!motorsArmed) {
                            setMotorsDifferentialRpm(0.0f, 0.0f);
                            pidIntegral = 0.0f;
                        } else {
                            latchCurrentPosition();
                        }
                        Serial.printf("[SAFETY] Motors %s\n", motorsArmed ? "ARMED" : "STOPPED");
                        break;
                    case 'v':
                        if (arg.length() > 0 && arg.charAt(0) >= '0' && arg.charAt(0) <= '2') {
                            telemetryMode = static_cast<TelemetryMode>(arg.charAt(0) - '0');
                        } else {
                            telemetryMode = static_cast<TelemetryMode>((static_cast<uint8_t>(telemetryMode) + 1) % 3);
                        }
                        Serial.printf("[LOG] Mode = %s\n", telemetryModeName(telemetryMode));
                        break;
                    case 'h':
                        printHelp();
                        break;
                    default:
                        Serial.printf("[CMD] Unknown '%s'. Type 'h' for help.\n", cmdBuf.c_str());
                        break;
                }
            }
            cmdBuf = "";
        } else {
            cmdBuf += ch;
        }
    }
}

// ============================================================================
// Setup & Main Control Loop
// ============================================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n==========================================");
    Serial.println("  BaBot Self-Balancing Robot (ESP32)");
    Serial.println("==========================================");

    pinMode(M1_STEP_PIN, OUTPUT);
    pinMode(M1_DIR_PIN, OUTPUT);
    pinMode(M2_STEP_PIN, OUTPUT);
    pinMode(M2_DIR_PIN, OUTPUT);
    digitalWrite(M1_STEP_PIN, LOW);
    digitalWrite(M2_STEP_PIN, LOW);
    digitalWrite(M1_DIR_PIN, M1_FORWARD_LEVEL);
    digitalWrite(M2_DIR_PIN, M2_FORWARD_LEVEL);

    mpuReady = initMPU6500();
    if (mpuReady) {
        calibrateGyroY();
    } else {
        motorsArmed = false;
        Serial.println("[SAFETY] MPU6500 not ready; motors disarmed.");
    }

    setupWiFiAndWeb();

    // Configure ESP32 Hardware Timer (1 MHz base clock, alarm every 50 us = 20 kHz)
    stepTimer = timerBegin(1000000);
    timerAttachInterrupt(stepTimer, &onStepTimer);
    timerAlarm(stepTimer, 1000000UL / STEP_ISR_FREQ_HZ, true, 0);

    latchCurrentPosition();
    printHelp();
}

void loop() {
    handleSerial();
    httpServer.handleClient();
    wsServer.loop();

    // Failsafe watchdog: stop movement if mobile app stops sending heartbeats
    if (driveCmd != CMD_STOP && (millis() - lastDriveMs > CMD_TIMEOUT_MS)) {
        applyDriveStop();
    }

    static uint32_t lastLoopUs    = micros();
    static uint32_t lastTelemetryMs = millis();
    static uint32_t lastWsMs      = millis();

    const uint32_t nowUs = micros();
    if (nowUs - lastLoopUs < LOOP_INTERVAL_US) {
        return;
    }

    const float dt = static_cast<float>(nowUs - lastLoopUs) * 1e-6f;
    lastLoopUs = nowUs;

    if (!mpuReady) {
        setMotorsDifferentialRpm(0.0f, 0.0f);
        return;
    }

    float accelAngleDeg = 0.0f;
    float gyroRateDegS  = 0.0f;
    if (!readMPU6500(accelAngleDeg, gyroRateDegS)) {
        setMotorsDifferentialRpm(0.0f, 0.0f);
        return;
    }

    const float filteredAngle = kalman.update(accelAngleDeg, gyroRateDegS, dt);

    // Read current wheel step position atomically
    portENTER_CRITICAL(&timerMux);
    const int32_t m1Steps = isrM1StepPos;
    const int32_t m2Steps = isrM2StepPos;
    portEXIT_CRITICAL(&timerMux);

    posSteps = (static_cast<float>(m1Steps) + static_cast<float>(m2Steps)) * 0.5f;
    const float instantVel = (posSteps - prevPosSteps) / dt;
    velStepsPerSec = 0.85f * velStepsPerSec + 0.15f * instantVel;
    prevPosSteps = posSteps;

    // Outer Cascade Loop: active only when enabled AND no movement command is active
    float posAngleOffset = 0.0f;
    const bool cascadeActive = positionHoldEnabled && (driveCmd == CMD_STOP) && motorsArmed && !robotFallen;
    if (cascadeActive) {
        const float posError = posSteps - targetSteps;
        posAngleOffset = constrain(-((posKp * posError) + (posKd * velStepsPerSec)),
                                   -MAX_POS_LEAN_DEG, MAX_POS_LEAN_DEG);
    }

    const float effectiveTarget = targetAngle + driveAngleOffset + posAngleOffset;
    const float error           = effectiveTarget - filteredAngle;

    // Fall detection & auto-rearm safety (checked against upright balance angle)
    if (fabsf(targetAngle - filteredAngle) > FALL_ANGLE_DEG) {
        if (!robotFallen) {
            robotFallen = true;
            pidIntegral = 0.0f;
            applyDriveStop();
            setMotorsDifferentialRpm(0.0f, 0.0f);
            Serial.println("\n[SAFETY] Fall detected (>45 deg)! Motors stopped.");
        }
    } else if (robotFallen && fabsf(targetAngle - filteredAngle) < REARM_ANGLE_DEG) {
        robotFallen = false;
        pidIntegral = 0.0f;
        latchCurrentPosition();
        Serial.println("\n[SAFETY] Robot upright; re-armed.");
    }

    if (motorsArmed && !robotFallen) {
        pidIntegral += error * dt;
        if (ki > 0.0f) {
            const float maxIntegral = maxRpm / ki;
            pidIntegral = constrain(pidIntegral, -maxIntegral, maxIntegral);
        } else {
            pidIntegral = 0.0f;
        }

        const float balanceRpm = (kp * error) + (ki * pidIntegral) - (kd * kalman.rate);
        setMotorsDifferentialRpm(balanceRpm + turnDiffRpm, balanceRpm - turnDiffRpm);
    } else {
        setMotorsDifferentialRpm(0.0f, 0.0f);
    }

    const uint32_t nowMs = millis();
    const char* stateStr = robotFallen ? "FALLEN"
                         : (!motorsArmed ? "STOPPED"
                         : (driveCmd != CMD_STOP ? "MOVE"
                         : (positionHoldEnabled ? "HOLD" : "FREE")));

    if (telemetryMode != LOG_OFF && (nowMs - lastTelemetryMs >= TELEMETRY_MS)) {
        lastTelemetryMs = nowMs;
        if (telemetryMode == LOG_INPLACE) {
            Serial.printf("\r\033[Kt=%7.2fs | Ang:%6.2f | Pos:%6.0f | Err:%6.2f | RPM:%6.2f | %s",
                          nowMs / 1000.0f, filteredAngle, posSteps - targetSteps, error, currentRpm, stateStr);
        } else {
            Serial.printf("t=%7.2fs | Ang:%6.2f | Pos:%6.0f | Err:%6.2f | RPM:%6.2f | %s\n",
                          nowMs / 1000.0f, filteredAngle, posSteps - targetSteps, error, currentRpm, stateStr);
        }
    }

    if (nowMs - lastWsMs >= WS_TELEMETRY_MS) {
        lastWsMs = nowMs;
        if (wsServer.connectedClients() > 0) {
            char json[256];
            snprintf(json, sizeof(json),
                     "{\"a\":%.2f,\"r\":%.1f,\"p\":%.0f,\"h\":%d,\"m\":%d,\"s\":\"%s\","
                     "\"kp\":%.3f,\"ki\":%.3f,\"kd\":%.3f,\"ta\":%.2f,\"pk\":%.4f,\"pd\":%.4f,"
                     "\"mr\":%.1f,\"dl\":%.1f,\"tr\":%.1f}",
                     filteredAngle, currentRpm, posSteps - targetSteps,
                     positionHoldEnabled ? 1 : 0, motorsArmed ? 1 : 0, stateStr,
                     kp, ki, kd, targetAngle, posKp, posKd,
                     maxRpm, driveLeanDeg, turnDiffRpmLimit);
            wsServer.broadcastTXT(json);
        }
    }
}
