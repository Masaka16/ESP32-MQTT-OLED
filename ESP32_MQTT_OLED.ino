#include <WiFi.h>
#include <PubSubClient.h>
#include <ModbusMaster.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ----- OLED Configuration -----
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
TwoWire customWire(0); // I2C channel 0
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &customWire, OLED_RESET);

// ----- MODBUS & MQTT -----
#define DE_RE_PIN 4
ModbusMaster node;
WiFiClient espClient;
PubSubClient client(espClient);

// ----- Credentials & Parameters -----
const char* ssid = "Vivo V27";
const char* password = "wwwerght";
const char* mqttServer = "broker.hivemq.com";
const int mqttPort = 1883;

unsigned long previousMillis = 0;
const long interval = 5000;

char totalizer1Str[20], totalizer3Str[20], batteryStr[20], flowrateStr[20], velocityStr[20];

// ----- Setup Functions -----
void preTransmission() {
  digitalWrite(DE_RE_PIN, HIGH);
}

void postTransmission() {
  digitalWrite(DE_RE_PIN, LOW);
}

void connectWiFi() {
  Serial.print("Menghubungkan ke WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println(" Terhubung!");
}

void reconnectMQTT() {
  if (!client.connected()) {
    Serial.print("Menghubungkan ke MQTT...");
    if (client.connect("ESP32_Client")) {
      Serial.println(" Terhubung!");
    } else {
      Serial.print("Gagal, kode kesalahan: ");
      Serial.println(client.state());
    }
  }
}

void sendDataToMQTT(const char* topic, uint32_t data) {
  char message[50];
  snprintf(message, sizeof(message), "%u", data);
  client.publish(topic, message);
}

// ----- MODBUS Read & Display -----
void readAndDisplayModbus(uint16_t startAddress, const char* topic, char* buffer, const char* label, int yPosition) {
  uint8_t result;
  uint16_t highWord, lowWord;
  uint32_t longData;

  result = node.readHoldingRegisters(startAddress, 2);
  display.setCursor(0, yPosition);

  if (result == node.ku8MBSuccess) {
    highWord = node.getResponseBuffer(0);
    lowWord = node.getResponseBuffer(1);
    longData = ((uint32_t)highWord << 16) | (uint32_t)lowWord;

    snprintf(buffer, 20, "%lu", longData);
    sendDataToMQTT(topic, longData);

    Serial.printf("%s: %s\n", label, buffer);
    display.printf("%s: %s\n", label, buffer);
  } else {
    snprintf(buffer, 20, "Err: %02X", result);
    Serial.printf("%s - Error: %02X\n", label, result);
    display.printf("%s: ERROR\n", label);
  }
}

// ----- Setup -----
void setup() {
  Serial.begin(115200);
  connectWiFi();

  client.setServer(mqttServer, mqttPort);
  reconnectMQTT();

  // Modbus Serial
  Serial2.begin(19200, SERIAL_8E1, 18, 19);
  pinMode(DE_RE_PIN, OUTPUT);
  digitalWrite(DE_RE_PIN, LOW);

  node.begin(1, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  // OLED Init
  customWire.begin(21, 22); // SDA = 21, SCL = 22
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED gagal diinisialisasi"));
    while (true);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("OLED Terhubung");
  display.display();
  delay(1500);

  Serial.println("Modbus RTU & OLED Ready");
}

// ----- Loop -----
void loop() {
  reconnectMQTT();
  client.loop();

  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;
    display.clearDisplay();

    readAndDisplayModbus(3017, "modbus/totalizer1", totalizer1Str, "Tot1", 5);
    readAndDisplayModbus(3002, "modbus/flowrate", flowrateStr, "Flow", 25);
    readAndDisplayModbus(3000, "modbus/velocity", velocityStr, "Velo", 35);
    readAndDisplayModbus(3025, "modbus/totalizer3", totalizer3Str, "Tot3", 45);
    readAndDisplayModbus(3029, "modbus/battery", batteryStr, "Batt", 55);


    display.display();
  }
}