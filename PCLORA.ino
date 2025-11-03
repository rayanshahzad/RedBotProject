/*
 * CODE FOR: XIAO-ESP32S3 (Ground Station)
 *
 * *** UPDATED WITH 'wasd' KEY MAPPING ***
 * - Translates 'wasd' keys to 'fbrl' commands
 * - 'q' is Stop, 'e' is Drop
 */

#include <Arduino.h>
#include <RadioLib.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <PubSubClient.h>

// ---------------------- LoRa Setup ----------------------
#define LORA_FREQUENCY    868.1
#define LORA_BANDWIDTH    125.0
#define LORA_SPREADING    7
#define LORA_CODING_RATE  5
#define Lora_TX_POWER     10
#define LORA_PREAMBLE_LEN 8
#define LORA_SYNC_WORD    RADIOLIB_SX126X_SYNC_WORD_PRIVATE
#define LORA_TCXO_VOLT    1.6
#define LORA_USE_LDO      false

#define LORA_NSS  41
#define LORA_DIO1 39
#define LORA_NRST 42
#define LORA_BUSY 40

SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_NRST, LORA_BUSY);

// ---------------------- Wi-Fi & ThingsBoard (TIE 203) ----------------------
const char* ssid         = "TieLab";
const char* password     = "tielab2024";
const char* tb_server    = "demo.thingsboard.io"; // Using demo server
const int   tb_port      = 1883;
const char* access_token = "TxrHtMPC6rrOXIA3GAfF";

WiFiClient espClient;
PubSubClient client(espClient);

// ---------------------- JSON Document ----------------------
StaticJsonDocument<256> doc;

volatile bool rxFlag = false;

// ---------------------- ISR ----------------------
IRAM_ATTR void onPacket() { rxFlag = true; }

// ---------------------- Wi-Fi Functions ----------------------
void setup_wifi() {
  Serial.print("[WiFi] Connecting to "); Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.print("\n[WiFi] Connected, IP: "); Serial.println(WiFi.localIP());
}

void reconnect_tb() {
  while (!client.connected()) {
    Serial.print("[MQTT] Connecting to ThingsBoard... ");
    if (client.connect("ESP32_GroundStation", access_token, NULL)) {
      Serial.println("Connected");
    } else {
      Serial.print("Failed, rc="); Serial.println(client.state());
      delay(2000);
    }
  }
}

// ---------------------- Setup ----------------------
void setup() {
  Serial.begin(115200);
  while (!Serial);
  delay(1000);

  Serial.println("\n[SETUP] Ground Station: LoRa + ThingsBoard");
  Serial.println("Using 'wasd' keys for navigation.");
  Serial.println("'q' = STOP | 'e' = DROP FOOD");

  // Wi-Fi + MQTT
  setup_wifi();
  client.setServer(tb_server, tb_port);

  // LoRa
  radio.setDio2AsRfSwitch(true);
  int16_t state = radio.begin(
    LORA_FREQUENCY, LORA_BANDWIDTH, LORA_SPREADING,
    LORA_CODING_RATE, LORA_SYNC_WORD, Lora_TX_POWER,
    LORA_PREAMBLE_LEN, LORA_TCXO_VOLT, LORA_USE_LDO
  );

  if (state != RADIOLIB_ERR_NONE) {
    Serial.print(F("Radio init failed: ")); Serial.println(state);
    while (true) delay(1000);
  }

  radio.setCRC(true);
  radio.setPacketReceivedAction(onPacket);
  radio.startReceive();
  Serial.println(F("[LoRa] Receiver ready, waiting for telemetry..."));
}

// ---------------------- Main Loop ----------------------
void loop() {
  if (!client.connected()) reconnect_tb();
  client.loop();

  // =================== KEY MAPPING IS HERE ===================
  // 1. Check for commands from Laptop Serial Monitor
  if (Serial.available()) {
    char cmd = Serial.read();
    cmd = tolower(cmd);
    
    char command_to_send = 0; // 0 means no valid command

    // Translate 'wasd' to 'flrb'
    switch (cmd) {
      case 'w':
        command_to_send = 'f'; // Forward
        break;
      case 'a':
        command_to_send = 'l'; // Left
        break;
      case 's':
        command_to_send = 'b'; // Reverse
        break;
      case 'd':
        command_to_send = 'r'; // Right
        break;
      case 'q':
        command_to_send = 's'; // Stop
        break;
      case 'e':
        command_to_send = 'd'; // Drop
        break;
    }

    // Only send if the key was valid
    if (command_to_send != 0) {
      Serial.print(F("[Serial] Key '")); Serial.print(cmd);
      Serial.print(F("' pressed, sending command: '")); Serial.print(command_to_send); Serial.println("'");
      
      radio.standby(); 
      String cmd_str = String(command_to_send); 
      int16_t tx_state = radio.transmit(cmd_str); 
      radio.startReceive();
      
      Serial.print(F("[LoRa TX] Sent. Result: ")); Serial.println(tx_state);
    }
  }
  // ==========================================================

  // 2. Check for telemetry packets from Boat
  if (rxFlag) {
    rxFlag = false;
    String msg;
    int16_t st = radio.readData(msg);

    if (st == RADIOLIB_ERR_NONE) {
      float rssi = radio.getRSSI();
      float snr  = radio.getSNR();
      Serial.println(F("------------------------------------"));
      Serial.print(F("[LoRa RX] Telemetry: ")); Serial.println(msg);
      Serial.printf("RSSI: %.1f dBm | SNR: %.1f dB\n", rssi, snr);

      doc.clear();
      DeserializationError err = deserializeJson(doc, msg);

      if (err) {
        Serial.print(F("[RX] JSON parse error: ")); Serial.println(err.f_str());
      } else {
        float yaw_rate = doc["yaw_rate"];
        float temp     = doc["temp"];
        const char* speed = doc["speed"];

        char payload[128];
        snprintf(payload, sizeof(payload),
                 "{\"yaw_rate\":%.2f, \"temperature\":%.2f, \"speed\":\"%s\"}",
                 yaw_rate, temp, speed);
                 
        Serial.print("[MQTT Publish] "); Serial.println(payload);
        client.publish("v1/devices/me/telemetry", payload);
      }
      
    } else {
      Serial.print(F("[LoRa readData error] ")); Serial.println(st);
    }
    
    radio.startReceive(); // Always restart receiver
  }
}