/*
 * CODE FOR: XIAO-ESP32S3 (Boat Comms)
 * PURPOSE: Receive LoRa commands and send to WROOM.
 * Receive WROOM telemetry and send over LoRa.
 */

#include <Arduino.h>
#include <RadioLib.h>
#include <ArduinoJson.h>
#include <HardwareSerial.h> // For SoftwareSerial equivalent on S3

// LoRa Pin definitions (from your example)
#define LORA_NSS  41
#define LORA_DIO1 39
#define LORA_NRST 42
#define LORA_BUSY 40

// LoRa Frequency Settings
#define LORA_FREQUENCY    868.1
#define LORA_BANDWIDTH    125.0
#define LORA_SPREADING    7
#define LORA_CODING_RATE  5
#define LORA_TX_POWER     10
#define LORA_PREAMBLE_LEN 8
#define LORA_SYNC_WORD    RADIOLIB_SX126X_SYNC_WORD_PRIVATE
#define LORA_TCXO_VOLT    1.6
#define LORA_USE_LDO      false

SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_NRST, LORA_BUSY);

// Serial port to talk to ESP32-WROOM
// XIAO TX (D7/44) -> WROOM RX (GPIO 5)
// XIAO RX (D6/43) <- WROOM TX (GPIO 2)
#define WROOM_RX_PIN 43 // D6
#define WROOM_TX_PIN 44 // D7
HardwareSerial SSwroom(1); // Use UART1 on S3

// JSON doc for sending
StaticJsonDocument<256> txDoc;
char txPayload[256];

// Flag for LoRa RX
volatile bool rxFlag = false;

IRAM_ATTR void onPacket() {
  rxFlag = true;
}

void setup() {
  Serial.begin(115200); // USB Debugging
  delay(2000);
  Serial.println(F("Boat Comms (XIAO-S3) Initializing..."));

  // Setup Serial port to ESP32-WROOM
  SSwroom.begin(9600, SERIAL_8N1, WROOM_RX_PIN, WROOM_TX_PIN);

  // Initialize LoRa
  radio.setDio2AsRfSwitch(true);
  int16_t state = radio.begin(
    LORA_FREQUENCY, LORA_BANDWIDTH, LORA_SPREADING,
    LORA_CODING_RATE, LORA_SYNC_WORD, LORA_TX_POWER,
    LORA_PREAMBLE_LEN, LORA_TCXO_VOLT, LORA_USE_LDO
  );

  if (state != RADIOLIB_ERR_NONE) {
    Serial.print(F("Radio init failed, code: ")); Serial.println(state);
    while (true) delay(1000);
  }

  radio.setCRC(true);
  radio.setPacketReceivedAction(onPacket);
  radio.startReceive(); // Start listening for commands
  Serial.println(F("Radio ready. Listening for commands..."));
}

void loop() {
  // 1. Check for LoRa commands from Ground Station
  if (rxFlag) {
    rxFlag = false;
    String cmd_str;
    int16_t state = radio.readData(cmd_str);

    if (state == RADIOLIB_ERR_NONE) {
      Serial.print(F("[LoRa RX] Received command: ")); Serial.println(cmd_str);
      
      // We expect a single char command 'f', 'b', 'l', 'r', 's', 'd'
      if (cmd_str.length() == 1) {
        SSwroom.print(cmd_str.charAt(0)); // Send command to Boat Brain
      }
    } else {
      Serial.print(F("[LoRa RX] Read error: ")); Serial.println(state);
    }
    radio.startReceive(); // Go back to listening
  }

  // 2. Check for telemetry data from Boat Brain
  if (SSwroom.available()) {
    String telemetry_str = SSwroom.readStringUntil('\n');
    telemetry_str.trim();
    Serial.print(F("[WROOM RX] Telemetry: ")); Serial.println(telemetry_str);

    // Parse the "yaw,temp,speed_status" string
    float yaw_rate = 0;
    float temp = 0;
    String speed_status = "0";

    int first_comma = telemetry_str.indexOf(',');
    int second_comma = telemetry_str.indexOf(',', first_comma + 1);

    if (first_comma != -1 && second_comma != -1) {
      yaw_rate = telemetry_str.substring(0, first_comma).toFloat();
      temp = telemetry_str.substring(first_comma + 1, second_comma).toFloat();
      speed_status = telemetry_str.substring(second_comma + 1);
    }

    // 3. Build JSON and transmit over LoRa
    txDoc.clear();
    txDoc["id"] = "boat-01";
    txDoc["yaw_rate"] = yaw_rate; // This is Yaw *Rate* (GyroZ)
    txDoc["temp"] = temp;
    txDoc["speed"] = speed_status; // Per, "speed status"
   

    size_t n = serializeJson(txDoc, txPayload, sizeof(txPayload));
    
    // Stop receiving, transmit, then start receiving again
    radio.standby();
    int16_t tx_state = radio.transmit(txPayload, n);
    radio.startReceive();
    
    Serial.print(F("[LoRa TX] ")); Serial.print(txPayload);
    Serial.print(F(" | Result: ")); Serial.println(tx_state);
  }
}