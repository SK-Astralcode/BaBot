#include <Arduino.h>
#include <Wire.h>
#include <math.h>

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
constexpr uint8_t  MICROSTEPPING      = 16;     // MS1/MS2/MS3 powered (HIGH) -> 1/16 Full Step
                                               // Change to 16 if MS1/MS2/MS3 are pulled HIGH
constexpr uint32_t STEPS_PER_REV      = BASE_STEPS_PER_REV * MICROSTEPPING;

constexpr float    MAX_RPM            = 90.0f; // Current motor speed cap (RPM)
constexpr float    MIN_ACTIVE_RPM     = 0.5f;  // Deadband below which motors hold still
constexpr uint8_t  STEP_PULSE_US      = 5;     // Step pulse width (us) for A4988/DRV8825

// Complementary motor direction:
// M1 forward = HIGH, M2 forward = LOW (complement of M1 due to mirrored mounting/wiring).
// Flip INVERT_DRIVE_DIRECTION if the robot drives away from a lean instead of into it.
constexpr uint8_t  M1_FORWARD_LEVEL       = HIGH;
constexpr uint8_t  M2_FORWARD_LEVEL       = (M1_FORWARD_LEVEL == HIGH) ? LOW : HIGH;
constexpr bool     INVERT_DRIVE_DIRECTION = true;

// ============================================================================
// MPU6500 Configuration (WHO_AM_I = 0x70 @ 0x68)
// ============================================================================
constexpr uint8_t  MPU_ADDR             = 0x68;
constexpr uint32_t I2C_CLOCK_HZ         = 400000;

// Registers
constexpr uint8_t  MPU_REG_SMPLRT_DIV   = 0x19;
constexpr uint8_t  MPU_REG_CONFIG       = 0x1A;
constexpr uint8_t  MPU_REG_GYRO_CONFIG  = 0x1B;
constexpr uint8_t  MPU_REG_ACCEL_CONFIG = 0x1C;
constexpr uint8_t  MPU_REG_ACCEL_XOUT_H = 0x3B;
constexpr uint8_t  MPU_REG_PWR_MGMT_1   = 0x6B;
constexpr uint8_t  MPU_REG_WHO_AM_I     = 0x75;

// Scales: Accel +-2g (16384 LSB/g), Gyro +-500 deg/s (65.5 LSB/(deg/s))
constexpr float    ACCEL_SCALE_LSB_PER_G   = 16384.0f;
constexpr float    GYRO_SCALE_LSB_PER_DEGS = 65.5f;

// Axis orientation:
// Accel 1st column (ax) = forward/backward face axis, 3rd column (az) = vertical (gravity)
// Gyro  2nd column (gy) = pitch tilt rate (deg/s)
// Flip ACCEL_PITCH_SIGN or GYRO_PITCH_SIGN (-1) if angle and gyro rate have opposite signs.
constexpr int8_t   ACCEL_PITCH_SIGN = 1;
constexpr int8_t   GYRO_PITCH_SIGN  = 1;

// ============================================================================
// Control Loop, Kalman Filter & PID Configuration
// ============================================================================
constexpr uint32_t LOOP_INTERVAL_US   = 5000;  // 200 Hz control loop
constexpr uint32_t TELEMETRY_MS       = 100;   // 10 Hz Serial telemetry
constexpr float    FALL_ANGLE_DEG     = 45.0f; // Safety cutoff tilt angle
constexpr float    REARM_ANGLE_DEG    = 5.0f;  // Must be within +-5 deg to auto-rearm

// Default PID gains (tune via Serial: p<val>, i<val>, d<val>, t<val>)
float kp          = 3.0f;
float kd          = 0.01f;
float ki          = 0.0f;
float targetAngle = 0.0f; // Upright setpoint (deg); press 'z' while holding upright to zero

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
        // Predict
        rate = newRate - bias;
        angle += dt * rate;

        P[0][0] += dt * (dt * P[1][1] - P[0][1] - P[1][0] + qAngle);
        P[0][1] -= dt * P[1][1];
        P[1][0] -= dt * P[1][1];
        P[1][1] += qBias * dt;

        // Innovation
        const float S = P[0][0] + rMeasure;
        const float K0 = P[0][0] / S;
        const float K1 = P[1][0] / S;
        const float y = newAngle - angle;

        // Update state
        angle += K0 * y;
        bias  += K1 * y;

        // Update covariance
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
// Global State
// ============================================================================
KalmanFilter kalman;
float gyroYOffsetDegS = 0.0f;
float pidIntegral     = 0.0f;
float currentRpm      = 0.0f;

enum TelemetryMode : uint8_t {
    LOG_OFF     = 0,
    LOG_INPLACE = 1,
    LOG_SCROLL  = 2
};

const char* telemetryModeName(TelemetryMode mode) {
    switch (mode) {
        case LOG_INPLACE: return "IN-PLACE";
        case LOG_SCROLL:  return "SCROLL";
        default:          return "OFF";
    }
}

bool motorsArmed          = true;
bool robotFallen          = false;
bool mpuReady             = false;
TelemetryMode telemetryMode = LOG_OFF; // Default OFF; press 'v' to cycle OFF -> IN-PLACE -> SCROLL

// Stepper ISR state (shared with 20 kHz hardware timer)
volatile bool     isrMotorActive   = false;
volatile uint8_t  isrM1Dir         = M1_FORWARD_LEVEL;
volatile uint8_t  isrM2Dir         = M2_FORWARD_LEVEL;
volatile uint32_t isrStepPeriodTicks = 0; // In 50 us ticks (20 kHz ISR)
volatile uint32_t isrTickCounter   = 0;

hw_timer_t* stepTimer = nullptr;
portMUX_TYPE timerMux = portMUX_INITIALIZER_UNLOCKED;

constexpr uint32_t STEP_ISR_FREQ_HZ = 20000; // 50 us tick resolution

// ============================================================================
// Stepper Timer ISR (20 kHz)
// ============================================================================
void IRAM_ATTR onStepTimer() {
    if (!isrMotorActive || isrStepPeriodTicks == 0) {
        isrTickCounter = 0;
        return;
    }

    uint32_t ticks = isrTickCounter + 1;
    if (ticks >= isrStepPeriodTicks) {
        isrTickCounter = 0;

        digitalWrite(M1_DIR_PIN, isrM1Dir);
        digitalWrite(M2_DIR_PIN, isrM2Dir);

        digitalWrite(M1_STEP_PIN, HIGH);
        digitalWrite(M2_STEP_PIN, HIGH);
        delayMicroseconds(STEP_PULSE_US);
        digitalWrite(M1_STEP_PIN, LOW);
        digitalWrite(M2_STEP_PIN, LOW);
    } else {
        isrTickCounter = ticks;
    }
}

void setMotorsRpm(float signedRpm) {
    float clamped = constrain(signedRpm, -MAX_RPM, MAX_RPM);
    currentRpm = clamped;

    if (!motorsArmed || robotFallen || fabsf(clamped) < MIN_ACTIVE_RPM) {
        portENTER_CRITICAL(&timerMux);
        isrMotorActive = false;
        isrStepPeriodTicks = 0;
        portEXIT_CRITICAL(&timerMux);
        currentRpm = 0.0f;
        return;
    }

    bool forward = (clamped >= 0.0f);
    if (INVERT_DRIVE_DIRECTION) {
        forward = !forward;
    }

    // M2 direction is the complement of M1 direction
    const uint8_t m1Dir = forward ? M1_FORWARD_LEVEL : !M1_FORWARD_LEVEL;
    const uint8_t m2Dir = forward ? M2_FORWARD_LEVEL : !M2_FORWARD_LEVEL;

    const float stepsPerSec = (fabsf(clamped) * static_cast<float>(STEPS_PER_REV)) / 60.0f;
    uint32_t ticks = static_cast<uint32_t>(static_cast<float>(STEP_ISR_FREQ_HZ) / stepsPerSec + 0.5f);
    if (ticks < 2) {
        ticks = 2; // Cap at 10 kHz max step rate
    }

    portENTER_CRITICAL(&timerMux);
    isrM1Dir = m1Dir;
    isrM2Dir = m2Dir;
    isrStepPeriodTicks = ticks;
    isrMotorActive = true;
    portEXIT_CRITICAL(&timerMux);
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

    // Wake up and use PLL with X-axis gyro reference
    if (!mpuWriteByte(MPU_REG_PWR_MGMT_1, 0x01)) {
        Serial.println("[MPU6500] ERROR: Failed to wake sensor (PWR_MGMT_1).");
        return false;
    }
    delay(50);

    // DLPF_CFG = 3 (~44 Hz accel, ~42 Hz gyro) to reject stepper vibration
    mpuWriteByte(MPU_REG_CONFIG, 0x03);
    // Sample rate = 1000 / (1 + 4) = 200 Hz
    mpuWriteByte(MPU_REG_SMPLRT_DIV, 0x04);
    // Gyro full scale = +-500 deg/s (FS_SEL = 1 -> 0x08)
    mpuWriteByte(MPU_REG_GYRO_CONFIG, 0x08);
    // Accel full scale = +-2g (AFS_SEL = 0 -> 0x00)
    mpuWriteByte(MPU_REG_ACCEL_CONFIG, 0x00);

    delay(20);
    return true;
}

bool readMPU6500(float& accelPitchDeg, float& gyroPitchDegS) {
    uint8_t buf[14];
    if (!mpuReadBytes(MPU_REG_ACCEL_XOUT_H, 14, buf)) {
        return false;
    }

    const int16_t axRaw = static_cast<int16_t>((buf[0] << 8) | buf[1]);
    // buf[2..3] = ayRaw (unused for pitch)
    const int16_t azRaw = static_cast<int16_t>((buf[4] << 8) | buf[5]);
    // buf[6..7] = tempRaw
    // buf[8..9] = gxRaw
    const int16_t gyRaw = static_cast<int16_t>((buf[10] << 8) | buf[11]);
    // buf[12..13] = gzRaw

    const float ax = static_cast<float>(axRaw) / ACCEL_SCALE_LSB_PER_G;
    const float az = static_cast<float>(azRaw) / ACCEL_SCALE_LSB_PER_G;

    // 1st accel column (ax) is forward face axis; az is vertical
    accelPitchDeg = static_cast<float>(ACCEL_PITCH_SIGN) * atan2f(-ax, az) * RAD_TO_DEG;

    // 2nd gyro column (gy) is pitch rate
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
// Serial Live-Tuning & Commands
// ============================================================================
void printHelp() {
    Serial.println("\n--- Self-Balancing Robot Commands ---");
    Serial.println("  p<val> : Set Kp   (e.g. p3.5)");
    Serial.println("  i<val> : Set Ki   (e.g. i0.4)");
    Serial.println("  d<val> : Set Kd   (e.g. d0.15)");
    Serial.println("  t<val> : Set Target Angle in deg (e.g. t0.5)");
    Serial.println("  z      : Zero target angle to current Kalman angle");
    Serial.println("  c      : Re-calibrate gyro bias (hold still)");
    Serial.println("  s      : Toggle motor arm/stop");
    Serial.println("  v      : Cycle telemetry logging (OFF -> IN-PLACE -> SCROLL), or v0/v1/v2");
    Serial.println("  h      : Print this help");
    Serial.printf("Current: Kp=%.3f Ki=%.3f Kd=%.3f Target=%.2f deg Angle=%.2f deg Armed=%s Log=%s\n\n",
                  kp, ki, kd, targetAngle, kalman.angle,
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
                    Serial.println(); // Keep command output on a fresh line below in-place status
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
                    case 'z':
                        targetAngle = kalman.angle;
                        pidIntegral = 0.0f;
                        Serial.printf("[PID] Zeroed Target Angle = %.2f deg\n", targetAngle);
                        break;
                    case 'c':
                        setMotorsRpm(0.0f);
                        calibrateGyroY();
                        pidIntegral = 0.0f;
                        break;
                    case 's':
                        motorsArmed = !motorsArmed;
                        if (!motorsArmed) {
                            setMotorsRpm(0.0f);
                            pidIntegral = 0.0f;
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

    // Configure ESP32 Hardware Timer (1 MHz base clock, alarm every 50 us = 20 kHz)
    stepTimer = timerBegin(1000000);
    timerAttachInterrupt(stepTimer, &onStepTimer);
    timerAlarm(stepTimer, 1000000UL / STEP_ISR_FREQ_HZ, true, 0);

    printHelp();
}

void loop() {
    handleSerial();

    static uint32_t lastLoopUs = micros();
    static uint32_t lastTelemetryMs = millis();

    const uint32_t nowUs = micros();
    if (nowUs - lastLoopUs < LOOP_INTERVAL_US) {
        return;
    }

    const float dt = static_cast<float>(nowUs - lastLoopUs) * 1e-6f;
    lastLoopUs = nowUs;

    if (!mpuReady) {
        setMotorsRpm(0.0f);
        return;
    }

    float accelAngleDeg = 0.0f;
    float gyroRateDegS  = 0.0f;
    if (!readMPU6500(accelAngleDeg, gyroRateDegS)) {
        setMotorsRpm(0.0f);
        return;
    }

    const float filteredAngle = kalman.update(accelAngleDeg, gyroRateDegS, dt);
    const float error = targetAngle - filteredAngle;

    // Fall detection & auto-rearm safety
    if (fabsf(error) > FALL_ANGLE_DEG) {
        if (!robotFallen) {
            robotFallen = true;
            pidIntegral = 0.0f;
            setMotorsRpm(0.0f);
            Serial.println("[SAFETY] Fall detected (>45 deg)! Motors stopped.");
        }
    } else if (robotFallen && fabsf(error) < REARM_ANGLE_DEG) {
        robotFallen = false;
        pidIntegral = 0.0f;
        Serial.println("[SAFETY] Robot upright; re-armed.");
    }

    if (motorsArmed && !robotFallen) {
        // PID with anti-windup and derivative on gyro rate (avoids setpoint kick)
        pidIntegral += error * dt;
        if (ki > 0.0f) {
            const float maxIntegral = MAX_RPM / ki;
            pidIntegral = constrain(pidIntegral, -maxIntegral, maxIntegral);
        } else {
            pidIntegral = 0.0f;
        }

        const float outputRpm = (kp * error) + (ki * pidIntegral) - (kd * kalman.rate);
        setMotorsRpm(outputRpm);
    } else {
        setMotorsRpm(0.0f);
    }

    const uint32_t nowMs = millis();
    if (telemetryMode != LOG_OFF && (nowMs - lastTelemetryMs >= TELEMETRY_MS)) {
        lastTelemetryMs = nowMs;
        const char* stateStr = robotFallen ? "FALLEN" : (motorsArmed ? "RUN" : "STOP");
        if (telemetryMode == LOG_INPLACE) {
            Serial.printf("\r\033[Kt=%7.2fs | Ang:%6.2f | Acc:%6.2f | GyroY:%6.2f | Err:%6.2f | RPM:%6.2f | %s",
                          nowMs / 1000.0f, filteredAngle, accelAngleDeg, kalman.rate, error, currentRpm, stateStr);
        } else {
            Serial.printf("t=%7.2fs | Ang:%6.2f | Acc:%6.2f | GyroY:%6.2f | Err:%6.2f | RPM:%6.2f | %s\n",
                          nowMs / 1000.0f, filteredAngle, accelAngleDeg, kalman.rate, error, currentRpm, stateStr);
        }
    }
}
