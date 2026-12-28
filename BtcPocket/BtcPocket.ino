// WARNING: custom layout. Do not click Arduino Upload or use merged.bin.
// Application 0x800000, partition table 0x8000. Retain the original bootloader.
#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_http_server.h>
#include <sys/time.h>
#include "PerpQuote.h"
#ifndef CONFIG_IDF_TARGET_ESP32S3
#error This sketch requires an ESP32-S3
#endif
#include "Pocket.h"

void setup() { pocket::begin(); }
void loop() { pocket::tick(); }
