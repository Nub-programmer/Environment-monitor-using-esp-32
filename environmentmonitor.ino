// Blynk config stuff (don’t touch unless you know what you’re doing)
#define BLYNK_TEMPLATE_ID "template here"
#define BLYNK_TEMPLATE_NAME "Room environment monitor"
#define BLYNK_AUTH_TOKEN "auth token here"

#define BLYNK_PRINT Serial

#include <BlynkSimpleEsp32.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// WiFi credentials
// change these to your own network
char ssid[] = "ssid or network name here";
char pass[] = "network pass here";

// ---------------- PIN CONFIG ----------------
#define DHTPIN 4              // DHT11 data pin
#define DHTTYPE DHT11
#define MQ7_PIN 32            // gas sensor analog output
#define LDR_PIN 34            // light sensor
#define BUZZER_PIN 12         // alert buzzer
#define LED_INDICATOR_PIN 13  // alert LED

// OLED uses default I2C pins (SDA 21, SCL 22)
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DHT dht(DHTPIN, DHTTYPE);

// ---------------- VARIABLES ----------------
float temperature = 0;
float humidity = 0;
int coValue = 0;
int lightLevel = 0;

unsigned long lastReadTime = 0;
const unsigned long READ_INTERVAL = 2000; // read sensors every 2 seconds

bool dhtError = false;   // stops error spam

// MQ7 calibration-ish values
const int ADC_MAX = 4095;
const int MQ7_RATIO_CLEAN_AIR = 98;

// alert limits
const int CO_ALERT_THRESHOLD = 800;
const float TEMP_ALERT_THRESHOLD = 35;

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

  // make sure alerts are off at boot
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_INDICATOR_PIN, LOW);

  // OLED startup
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED init failed");
    for (;;); // no point continuing
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Connecting WiFi...");
  display.display();

  // connect to Blynk
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass, "blynk.cloud", 80);

  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Connected!");
  display.display();
  delay(1000);
}

void loop() {
  // keep Blynk alive
  if (Blynk.connected()) Blynk.run();

  // sensor reading timer
  if (millis() - lastReadTime >= READ_INTERVAL) {
    lastReadTime = millis();
    readSensors();
    checkAlerts();
    sendToBlynk();
    displayOnOLED();
  }
}

void readSensors() {
  // ----- DHT11 -----
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  // DHT sometimes acts up, so handle it
  if (isnan(h) || isnan(t)) {
    if (!dhtError) {
      Serial.println("DHT11 read failed");
      dhtError = true;
    }
    return;
  }
  dhtError = false;

  temperature = t;
  humidity = h;

  // ----- MQ7 gas sensor -----
  int rawMQ7 = analogRead(MQ7_PIN);
  float coResistance = (ADC_MAX - rawMQ7) * 10.0 / rawMQ7;
  coValue = (int)(coResistance / MQ7_RATIO_CLEAN_AIR * 100);

  // clamp values so it doesn’t go wild
  coValue = constrain(coValue, 0, 2000);

  // ----- LDR -----
  int rawLDR = analogRead(LDR_PIN);
  lightLevel = 100 - (rawLDR * 100 / ADC_MAX);

  // quick serial log for debugging
  Serial.println("--- SENSOR READINGS ---");
  Serial.print("Temp: "); Serial.print(temperature); Serial.println(" C");
  Serial.print("Hum : "); Serial.print(humidity);    Serial.println(" %");
  Serial.print("CO  : "); Serial.print(coValue);     Serial.println(" ppm");
  Serial.print("Light: "); Serial.print(lightLevel); Serial.println(" %");
}

void checkAlerts() {
  buzzerActive = false;

  // basic safety checks
  if (coValue > CO_ALERT_THRESHOLD) buzzerActive = true;
  if (temperature > TEMP_ALERT_THRESHOLD) buzzerActive = true;

  if (buzzerActive) {
    // blink + beep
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
  // only push temp & humidity if DHT is fine
  if (!dhtError) {
    Blynk.virtualWrite(V0, temperature);
    Blynk.virtualWrite(V1, humidity);
  }

  Blynk.virtualWrite(V2, coValue);
  Blynk.virtualWrite(V3, lightLevel);
  Blynk.virtualWrite(V4, 1); // system alive flag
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
  display.println(Blynk.connected() ? "Blynk: OK" : "Blynk: OFF");

  if (buzzerActive) {
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.println(" ALERT! ");
  }

  display.display();
}
