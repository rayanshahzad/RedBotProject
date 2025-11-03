/*
 * CODE FOR: Adafruit nRF52840 Sense (CORRECTED, AGAIN)
 * PURPOSE: Read onboard IMU (Gyro Z) and the IMU's
 * built-in Temperature sensor.
 * Sends data over the TX pin (Serial1) to the ESP32-WROOM.
 */

#include <Adafruit_LSM6DS.h>

// Use the main, unified class suggested by the compiler
Adafruit_LSM6DS lsm6ds; // <-- THE FIX IS HERE

void setup(void) {
  Serial.begin(115200); // For USB debugging
  // while (!Serial) delay(10);     // Wait for console

  // Start the UART for communication with the ESP32-WROOM
  // TX pin is (D1 / P0.06), RX is (D0 / P0.08)
  Serial1.begin(115200); 
  
  Serial.println("Adafruit nRF52840 IMU Sensor Broadcaster");

  // The library is smart enough to find the LSM6DS33 chip
  // on the board's I2C bus.
  if (!lsm6ds.begin_I2C()) { 
    Serial.println("Failed to find LSM6DS chip");
    while (1) { delay(10); }
  }
  Serial.println("LSM6DS Found!");

  lsm6ds.setGyroRange(LSM6DS_GYRO_RANGE_2000_DPS);
}

void loop(void) {
  // Get new sensor events
  sensors_event_t accel, gyro, temp_event;
  
  // Read all sensors from the LSM6DS chip
  lsm6ds.getEvent(&accel, &gyro, &temp_event);
  
  // Get the specific values
  float temperature = temp_event.temperature; 
  float gyroZ = gyro.gyro.z; // Yaw Rate in radians/sec
  
  // Send data as a "yaw_rate,temperature" string over Serial1
  // The ESP32-WROOM will be listening for this.
  Serial1.printf("%.2f,%.2f\n", gyroZ, temperature);
  
  // Print to USB serial for debugging
  Serial.printf("Sending: %.2f,%.2f\n", gyroZ, temperature);

  delay(100); // Send data 10 times per second
}