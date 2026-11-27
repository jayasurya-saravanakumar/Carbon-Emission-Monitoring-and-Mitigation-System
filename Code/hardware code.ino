#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// ----------------- Wi-Fi & Supabase -----------------
const char* ssid = "B4";
const char* password = "Beyond@123";

const char* supabaseUrl = "https://rjdtfaejboczvlbenpyk.supabase.co/rest/v1/emissions";
const char* supabaseKey = "YOUR_SUPABASE_KEY_HERE";   // <-- paste key in single line

// ----------------- OLED -----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ----------------- Pins -----------------
#define RELAY_PIN 26
#define BUZZER_PIN 25
#define LED_PIN 27

// ----------------- SIM800L (UART1) -----------------
#define SIM_RX 4
#define SIM_TX 5
HardwareSerial sim800(1);

// ----------------- MH-Z19B CO2 (UART2) -----------------
#define CO2_RX 16
#define CO2_TX 17
HardwareSerial co2Serial(2);

byte cmd[9] = {0xFF,0x01,0x86,0,0,0,0,0,0x79};

// ----------------- Timers -----------------
unsigned long pumpTimer = 0;
bool pumpState = false;

unsigned long alertTimer = 0;
unsigned long lastUploadTime = 0;

const unsigned long ALERT_INTERVAL = 60000;
const unsigned long UPLOAD_INTERVAL = 60000;

// ----------------- Alert State -----------------
enum AlertState { NONE, SMS_SENT, CALL_DONE };
AlertState alertState = NONE;

// ----------------- CO2 Constants -----------------
const float CO2_AMBIENT = 720;
const float Q = 1.33e-5;
const float MW = 44.01;
const float P = 101325;
const float R = 8.314;
const float T = 303;

// ----------------- Supabase Upload -----------------
void sendDataToSupabase(int co2Value) {
  if (WiFi.status() == WL_CONNECTED) {

    HTTPClient http;
    http.begin(supabaseUrl);

    http.addHeader("apikey", supabaseKey);
    http.addHeader("Authorization", "Bearer " + String(supabaseKey));
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Prefer", "return=minimal");

    StaticJsonDocument<200> doc;
    doc["device_id"] = "SSN_SENSOR_01";
    doc["co2_level"] = co2Value;

    String body;
    serializeJson(doc, body);

    int response = http.POST(body);

    Serial.print("Supabase Response: ");
    Serial.println(response);   // 201 = success

    http.end();
  }
}

// ----------------- CO2 Read -----------------
int readCO2() {
  byte response[9];

  co2Serial.write(cmd, 9);
  delay(10);

  if (co2Serial.available() >= 9) {
    co2Serial.readBytes(response, 9);

    if (response[0] == 0xFF && response[1] == 0x86) {
      return response[2] * 256 + response[3];
    }
  }
  return -1;
}

// ----------------- SMS -----------------
void sendSMS(String number, String message) {
  sim800.println("AT+CMGF=1");
  delay(500);

  sim800.print("AT+CMGS=\"");
  sim800.print(number);
  sim800.println("\"");
  delay(500);

  sim800.print(message);
  sim800.write(26);
  delay(5000);

  Serial.println("SMS Sent");
}

// ----------------- Call -----------------
void makeCall(String number) {
  sim800.print("ATD");
  sim800.print(number);
  sim800.println(";");

  delay(20000);

  sim800.println("ATH");
  Serial.println("Call Ended");
}

// ----------------- Setup -----------------
void setup() {

  Serial.begin(115200);

  // WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected!");

  // OLED
  Wire.begin(21,22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);

  // Pins
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(RELAY_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);

  // UART
  sim800.begin(9600, SERIAL_8N1, SIM_RX, SIM_TX);
  co2Serial.begin(9600, SERIAL_8N1, CO2_RX, CO2_TX);

  delay(5000); // SIM network settle
}

// ----------------- Loop -----------------
void loop() {

  unsigned long currentTime = millis();

  // Pump ON 5s OFF 5s
  if (!pumpState && currentTime - pumpTimer >= 5000) {
    pumpState = true;
    digitalWrite(RELAY_PIN, HIGH);
    pumpTimer = currentTime;
  }

  if (pumpState && currentTime - pumpTimer >= 5000) {
    pumpState = false;
    digitalWrite(RELAY_PIN, LOW);
    pumpTimer = currentTime;
  }

  int co2 = readCO2();

  if (co2 > 0) {

    float co2_net = co2 - CO2_AMBIENT;
    float C_mass = (co2_net * MW * P) / (R * T * 1e6);
    float emission_rate = C_mass * Q;
    float emission_gph = emission_rate * 3600;

    Serial.print("CO2: ");
    Serial.println(co2);

    // Buzzer Alert
    if (co2 > 3500) {
      digitalWrite(BUZZER_PIN, HIGH);
      digitalWrite(LED_PIN, HIGH);
    } else {
      digitalWrite(BUZZER_PIN, LOW);
      digitalWrite(LED_PIN, LOW);
    }

    // SMS + Call
    if (co2 > 4500) {

      if (alertState == NONE && currentTime - alertTimer >= ALERT_INTERVAL) {
        sendSMS("+919566447479", "ALERT! CO2 > 4500 ppm");
        alertState = SMS_SENT;
        alertTimer = currentTime;
      }

      else if (alertState == SMS_SENT && currentTime - alertTimer >= 5000) {
        makeCall("+919566447479");
        alertState = CALL_DONE;
      }
    } 
    else {
      alertState = NONE;
      alertTimer = currentTime;
    }

    // Supabase Upload
    if (currentTime - lastUploadTime >= UPLOAD_INTERVAL) {
      sendDataToSupabase(co2);
      lastUploadTime = currentTime;
    }

    // OLED
    display.clearDisplay();
    display.setCursor(0,0);
    display.print("CO2: ");
    display.print(co2);
    display.println(" ppm");

    display.setCursor(0,10);
    display.print("Emission: ");
    display.print(emission_gph,3);
    display.println(" g/hr");

    display.setCursor(0,20);
    display.print("Pump: ");
    display.println(pumpState ? "ON" : "OFF");

    display.display();
  }

  delay(50);
}