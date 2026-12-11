#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

/* ================= CONFIGURATION ================= */
const char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASS     = "YOUR_WIFI_PASS";

const char* MQTT_SERVER   = "app.coreiot.io";
const int   MQTT_PORT     = 1883;
const char* COREIOT_TOKEN = "skuwpqaql5z5mywkic3c";

/* Core IoT (ThingsBoard) MQTT topics */
const char* TOPIC_TELEMETRY   = "v1/devices/me/telemetry";
const char* TOPIC_RPC_SUB     = "v1/devices/me/rpc/request/+";

/* Onboard GPIOs on BKIT ARM4 ESP8266 */
#define LED_PIN   2   /* Blue LED on ESP-12F (active-LOW) */
#define BUSY_PIN  5   /* Connected to LED4 & STM32 PF9 (HIGH = busy) */

WiFiClient espClient;
PubSubClient mqttClient(espClient);

static String uartRxBuffer = "";
static unsigned long lastLedToggle = 0;
static unsigned long lastMqttRetry = 0;
static unsigned long muteSwitchUntil = 0;
static bool ledState = HIGH;

/* Track last published actuator states (-1 = force initial sync) */
static int lastFan   = -1;
static int lastLed   = -1;
static int lastDoor  = -1;
static int lastAlarm = -1;

/**
 * @brief  Handle incoming RPC commands from CoreIoT without switch bounce-back
 */
void mqttCallback(char* topic, byte* payload, unsigned int length) {
    JsonDocument doc;
    if (deserializeJson(doc, payload, length)) {
        return;
    }

    const char* method = doc["method"];
    if (!method) {
        return;
    }

    int val = doc["params"].as<bool>() ? 1 : 0;
    const char* key = nullptr;

    if (strcmp(method, "setFan") == 0) {
        Serial.printf("!CMD:FAN:%d#", val);
        lastFan = val;
        key = "fan";
    } else if (strcmp(method, "setLed") == 0) {
        Serial.printf("!CMD:LED:%d#", val);
        lastLed = val;
        key = "led";
    } else if (strcmp(method, "setDoor") == 0) {
        Serial.printf("!CMD:DOOR:%d#", val);
        lastDoor = val;
        key = "door";
    } else if (strcmp(method, "setAlarm") == 0) {
        Serial.printf("!CMD:ALARM:%d#", val);
        lastAlarm = val;
        key = "alarm";
    }

    if (key != nullptr) {
        /* Ignore STM32 switch updates for 2.5s while STM32 processes the command */
        muteSwitchUntil = millis() + 2500;

        /* 1. Reply to RPC immediately */
        String topicStr(topic);
        int lastSlash = topicStr.lastIndexOf('/');
        if (lastSlash != -1) {
            String respTopic = "v1/devices/me/rpc/response/" + topicStr.substring(lastSlash + 1);
            mqttClient.publish(respTopic.c_str(), val ? "true" : "false");
        }

        /* 2. Publish only the changed switch key immediately */
        char ackJson[32];
        snprintf(ackJson, sizeof(ackJson), "{\"%s\":%d}", key, val);
        mqttClient.publish(TOPIC_TELEMETRY, ackJson);
    }
}

/**
 * @brief  Connect to Wi-Fi network
 */
void setupWifi() {
    digitalWrite(BUSY_PIN, HIGH);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }
}

/**
 * @brief  Non-blocking MQTT reconnect to Core IoT
 */
void ensureMqttConnected() {
    if (mqttClient.connected()) {
        return;
    }

    unsigned long now = millis();
    if (now - lastMqttRetry < 3000) {
        return;
    }
    lastMqttRetry = now;

    digitalWrite(BUSY_PIN, HIGH);
    String clientId = "BKIT_ARM4_" + String(ESP.getChipId(), HEX);

    /* Core IoT authenticates using Access Token as MQTT username */
    if (mqttClient.connect(clientId.c_str(), COREIOT_TOKEN, NULL)) {
        mqttClient.subscribe(TOPIC_RPC_SUB);
        digitalWrite(BUSY_PIN, LOW); /* Ready */
    }
}

/**
 * @brief  Parse STM32 JSON: always publish sensors, only publish switches on change
 */
void processStm32Uart() {
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') {
            uartRxBuffer.trim();
            if (uartRxBuffer.startsWith("{") && uartRxBuffer.endsWith("}") && mqttClient.connected()) {
                JsonDocument rxDoc;
                if (!deserializeJson(rxDoc, uartRxBuffer)) {
                    JsonDocument txDoc;

                    /* Always forward sensor readings */
                    txDoc["temp"]  = rxDoc["temp"];
                    txDoc["hum"]   = rxDoc["hum"];
                    txDoc["light"] = rxDoc["light"];
                    txDoc["pir"]   = rxDoc["pir"];

                    /* Only forward switch states when changed and outside post-RPC mute window */
                    if ((long)(millis() - muteSwitchUntil) >= 0) {
                        int fan   = rxDoc["fan"]   | 0;
                        int led   = rxDoc["led"]   | 0;
                        int door  = rxDoc["door"]  | 0;
                        int alarm = rxDoc["alarm"] | 0;

                        if (fan != lastFan)     { txDoc["fan"]   = fan;   lastFan   = fan; }
                        if (led != lastLed)     { txDoc["led"]   = led;   lastLed   = led; }
                        if (door != lastDoor)   { txDoc["door"]  = door;  lastDoor  = door; }
                        if (alarm != lastAlarm) { txDoc["alarm"] = alarm; lastAlarm = alarm; }
                    }

                    char outBuf[160];
                    serializeJson(txDoc, outBuf, sizeof(outBuf));
                    mqttClient.publish(TOPIC_TELEMETRY, outBuf);
                }
            }
            uartRxBuffer = "";
        } else if (c != '\r') {
            if (uartRxBuffer.length() < 256) {
                uartRxBuffer += c;
            }
        }
    }
}

void setup() {
    pinMode(LED_PIN, OUTPUT);
    pinMode(BUSY_PIN, OUTPUT);
    digitalWrite(LED_PIN, HIGH);  /* LED off (active-LOW) */
    digitalWrite(BUSY_PIN, HIGH); /* Busy during init */

    /* Must match STM32 USART2 baud rate (115200 bps) */
    Serial.begin(115200);

    setupWifi();

    mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
    mqttClient.setBufferSize(512);
    mqttClient.setCallback(mqttCallback);

    ensureMqttConnected();
}

void loop() {
    /* Reconnect Wi-Fi if dropped */
    if (WiFi.status() != WL_CONNECTED) {
        setupWifi();
    }

    ensureMqttConnected();
    mqttClient.loop();

    /* Forward telemetry JSON from STM32 to Core IoT */
    processStm32Uart();

    /* Blink onboard blue LED every 1s to indicate healthy operation */
    if (millis() - lastLedToggle >= 1000) {
        lastLedToggle = millis();
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState);
    }
}