//char ssid[] = "karan-2.4G-118A38";          // Change this to your WiFi name
// char pass[] = "karan@321";      // Change this to your WiFi password
#define BLYNK_TEMPLATE_ID "TMPL3SpZoupsR"
#define BLYNK_TEMPLATE_NAME "Room environment monitor"
#define BLYNK_AUTH_TOKEN "rLZv-L9dD85oNrxL09HWHYYlZ3JHOdSJ"

#define BLYNK_PRINT Serial
#include <BlynkSimpleEsp32.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ============ WIFI CREDENTIALS ============
char ssid[] = "karan-2.4G-118A38";      // change
char pass[] = "karan@321";  // change

// ============ PINS ============
#define DHTPIN 4           // D4
#define DHTTYPE DHT11
#define MQ7_PIN 32         // D32 (AO)
#define LDR_PIN 34         // D34
#define BUZZER_PIN 12      // D12
#define LED_INDICATOR_PIN 13  // D13

// OLED I2C on GPIO 21 (SDA) & 22 (SCL) by default
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

DHT dht(DHTPIN, DHTTYPE);

// ============ VARIABLES ============
float temperature = 0;
float humidity = 0;
int coValue = 0;
int lightLevel = 0;
unsigned long lastReadTime = 0;
const unsigned long READ_INTERVAL = 2000; // 2 s

// DHT error flag (to avoid spam)
bool dhtError = false;

// MQ7
const int ADC_MAX = 4095;
const int MQ7_RATIO_CLEAN_AIR = 98;

// Alert thresholds
const int CO_ALERT_THRESHOLD = 800;     // ppm
const float TEMP_ALERT_THRESHOLD = 35;  // °C

bool buzzerActive = false;

void setup() {
  Serial.begin(115200);
  delay(100);

  Serial.println("\nRoom Environment Monitor starting...");

  dht.begin();

  pinMode(MQ7_PIN, INPUT);
  pinMode(LDR_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_INDICATOR_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_INDICATOR_PIN, LOW);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("SSD1306 OLED allocation failed");
    for (;;);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Connecting WiFi...");
  display.display();

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass, "blynk.cloud", 80);

  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Connected!");
  display.display();
  delay(1000);
}

void loop() {
  if (Blynk.connected()) Blynk.run();

  if (millis() - lastReadTime >= READ_INTERVAL) {
    lastReadTime = millis();
    readSensors();
    checkAlerts();
    sendToBlynk();
    displayOnOLED();
  }
}

void readSensors() {
  // ---- DHT11 ----
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(h) || isnan(t)) {
    if (!dhtError) {
      Serial.println("❌ DHT11 read failed");
      dhtError = true;
    }
    return; // skip rest if DHT failed
  }
  dhtError = false;

  temperature = t;
  humidity = h;

  // ---- MQ7 ----
  int rawMQ7 = analogRead(MQ7_PIN);
  float coResistance = (ADC_MAX - rawMQ7) * 10.0 / rawMQ7;
  coValue = (int)(coResistance / MQ7_RATIO_CLEAN_AIR * 100);
  if (coValue < 0) coValue = 0;
  if (coValue > 2000) coValue = 2000;

  // ---- LDR ----
  int rawLDR = analogRead(LDR_PIN);
  lightLevel = 100 - (rawLDR * 100 / ADC_MAX);

  // Debug print once per cycle
  Serial.println("--- SENSOR READINGS ---");
  Serial.print("Temp: "); Serial.print(temperature); Serial.println(" C");
  Serial.print("Hum : "); Serial.print(humidity);    Serial.println(" %");
  Serial.print("CO  : "); Serial.print(coValue);     Serial.println(" ppm");
  Serial.print("Light: "); Serial.print(lightLevel); Serial.println(" %");
}

void checkAlerts() {
  buzzerActive = false;

  if (coValue > CO_ALERT_THRESHOLD) buzzerActive = true;
  if (temperature > TEMP_ALERT_THRESHOLD) buzzerActive = true;

  if (buzzerActive) {
    digitalWrite(BUZZER_PIN, HIGH);
    digitalWrite(LED_INDICATOR_PIN, HIGH);
    delay(100);
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_INDICATOR_PIN, LOW);
    delay(100);
  } else {
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_INDICATOR_PIN, LOW);
  }
}

void sendToBlynk() {
  // only send if last DHT read was OK
  if (!dhtError) {
    Blynk.virtualWrite(V0, temperature);
    Blynk.virtualWrite(V1, humidity);
  }
  Blynk.virtualWrite(V2, coValue);
  Blynk.virtualWrite(V3, lightLevel);
  Blynk.virtualWrite(V4, 1); // status
}

void displayOnOLED() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);

  if (dhtError) {
    display.println("DHT11 ERROR");
  } else {
    display.print("TEMP: ");
    display.print(temperature, 1);
    display.println("C");
    display.print("HUM : ");
    display.print(humidity, 0);
    display.println("%");
  }

  display.print("CO  : ");
  display.print(coValue);
  display.println("ppm");
  display.print("LIGHT: ");
  display.print(lightLevel);
  display.println("%");

  display.println("-------------");
  if (Blynk.connected()) display.println("Blynk: OK");
  else                   display.println("Blynk: OFF");

  if (buzzerActive) {
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.println(" ALERT! ");
  }

  display.display();
}
