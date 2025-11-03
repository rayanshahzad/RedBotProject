/*
 * CODE FOR: ESP32-WROOM-32 (The "Boat Brain")
 *
 * *** LIVE TELEMETRY RESTORED ***
 * This code actively listens for IMU data on Serial1
 * and for LoRa commands on Serial2.
 */

// H-Bridge Motor Pins (from your spec)
#define ENA_PIN 27 // Left Motor Speed (PWM)
#define IN1_PIN 25
#define IN2_PIN 26
#define IN3_PIN 12
#define IN4_PIN 14
#define ENB_PIN 13 // Right Motor Speed (PWM)

// PWM Channel Setup for ESP32
#define PWM_FREQ 5000   // 5 kHz
#define PWM_RESOLUTION 8 // 8-bit (0-255)
#define LEFT_MOTOR_CHANNEL 0
#define RIGHT_MOTOR_CHANNEL 1

// Food Drop Motor Pin
#define FOOD_DROP_PIN 32

// HardwareSerial (Serial2) to talk to XIAO-S3 (Comms)
#define WROOM_RX_PIN 5
#define WROOM_TX_PIN 2

// HardwareSerial (Serial1) - IMU - NOW RE-ENABLED
#define IMU_RX_PIN 16
#define IMU_TX_PIN 17

// Global state variables
float current_yaw_rate = 0; // Will be updated by IMU
float current_temp = 0;   // Will be updated by IMU
String current_speed_status = "STOP";
int motor_speed = 250; // Speed (0-255)

// Timers
unsigned long last_telemetry_send = 0;
unsigned long telemetry_interval = 500; // Send data every 500ms

// Function prototypes
void controlMotors(char cmd);
void setMotor(int channel, int speed, bool forward);

void setup() {
  Serial.begin(115200); // USB Debugging
  Serial.println("Boat Brain Initializing... (LIVE IMU TELEMETRY)");

  // --- IMU (Serial1) IS NOW RE-ENABLED ---
  Serial1.begin(115200, SERIAL_8N1, IMU_RX_PIN, IMU_TX_PIN);

  // Setup Serial port to XIAO-S3 Comms using Serial2
  Serial2.begin(9600, SERIAL_8N1, WROOM_RX_PIN, WROOM_TX_PIN);

  // Setup Motor Control Pins
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  pinMode(IN3_PIN, OUTPUT);
  pinMode(IN4_PIN, OUTPUT);
  pinMode(FOOD_DROP_PIN, OUTPUT);
  digitalWrite(FOOD_DROP_PIN, LOW); // Off by default

  // --- Setup PWM using ledcAttach (from your reference) ---
  ledcAttach(ENA_PIN, PWM_FREQ, PWM_RESOLUTION);
  ledcAttach(ENB_PIN, PWM_FREQ, PWM_RESOLUTION);

  Serial.println("Setup complete. Waiting for commands.");
  controlMotors('s'); // Start in stop mode
}

void loop() {
  // 1. Check for commands from LoRa (via XIAO-S3 on Serial2)
  if (Serial2.available()) {
    char cmd = Serial2.read();
    Serial.print("Received command: "); Serial.println(cmd);
    controlMotors(cmd);
  }

  // --- 2. Check for sensor data from IMU (RE-ENABLED) ---
  if (Serial1.available()) {
    String imu_data = Serial1.readStringUntil('\n');
    imu_data.trim();
    
    // Parse the "yaw_rate,temp" string
    int comma_index = imu_data.indexOf(',');
    if (comma_index != -1) {
      current_yaw_rate = imu_data.substring(0, comma_index).toFloat();
      current_temp = imu_data.substring(comma_index + 1).toFloat();
      Serial.print("IMU Data OK: "); Serial.println(imu_data); // Debug line
    }
  }

  // 3. Send telemetry back to XIAO-S3 (on Serial2) on a timer
  if (millis() - last_telemetry_send > telemetry_interval) {
    last_telemetry_send = millis();
    
    // Format: "yaw,temp,S:speed"
    // (We are keeping the "S:" prefix as it makes the 
    // connection to the XIAO more robust)
    char buffer[100];
    snprintf(buffer, sizeof(buffer), "%.2f,%.2f,S:%s", 
             current_yaw_rate, current_temp, current_speed_status.c_str());
             
    Serial2.println(buffer);
    Serial.print("Sending telemetry: "); Serial.println(buffer);
  }
}

// =================== MOTOR FUNCTIONS ===================
void controlMotors(char cmd) {
  switch (cmd) {
    case 'f': current_speed_status = "FWD"; setMotor(LEFT_MOTOR_CHANNEL, motor_speed, true); setMotor(RIGHT_MOTOR_CHANNEL, motor_speed, true); break;
    case 'b': current_speed_status = "REV"; setMotor(LEFT_MOTOR_CHANNEL, motor_speed, false); setMotor(RIGHT_MOTOR_CHANNEL, motor_speed, false); break;
    case 'l': current_speed_status = "LEFT"; setMotor(LEFT_MOTOR_CHANNEL, motor_speed * 0.5, true); setMotor(RIGHT_MOTOR_CHANNEL, motor_speed, true); break;
    case 'r': current_speed_status = "RIGHT"; setMotor(LEFT_MOTOR_CHANNEL, motor_speed, true); setMotor(RIGHT_MOTOR_CHANNEL, motor_speed * 0.5, true); break;
    case 's': current_speed_status = "STOP"; setMotor(LEFT_MOTOR_CHANNEL, 0, true); setMotor(RIGHT_MOTOR_CHANNEL, 0, true); break;
    case 'd': Serial.println("Dropping food!"); digitalWrite(FOOD_DROP_PIN, HIGH); delay(2000); digitalWrite(FOOD_DROP_PIN, LOW); break;
  }
}

void setMotor(int channel, int speed, bool forward) {
  if (channel == LEFT_MOTOR_CHANNEL) {
    digitalWrite(IN1_PIN, forward);
    digitalWrite(IN2_PIN, !forward);
    ledcWrite(ENA_PIN, speed); 
    
  } else if (channel == RIGHT_MOTOR_CHANNEL) {
    digitalWrite(IN3_PIN, forward);
    digitalWrite(IN4_PIN, !forward);
    ledcWrite(ENB_PIN, speed);
  }
}