#include <SoftwareSerial.h>
#include <CytronWiFiShield.h>
#include <CytronWiFiClient.h>
#include <TM1637Display.h>

#define SOUND_PIN  A0
#define BUZZER_PIN 4
#define CLK_PIN    5
#define DIO_PIN    6
#define LED_PIN    7
#define PIR_PIN    8

#define NOISE_THRESHOLD 65

const char* ssid   = "wongwongiphone";
const char* pass   = "7355608wong";
const char* piHost = "172.20.10.2";
const int   piPort = 5000;
// ====================================

const unsigned long sendInterval = 2000;
unsigned long lastSendTime = 0;
bool wifiConnected = false;
uint16_t seqNum = 0;
uint8_t failCount = 0;

-
#define BUF_SIZE 72
struct Reading {
  uint16_t seq;
  uint8_t noise;
  uint8_t pir;
};

Reading buffer[BUF_SIZE];
uint8_t bufHead = 0;
uint8_t bufTail = 0;
uint8_t bufCount = 0;
// -----------------------------------------

TM1637Display display(CLK_PIN, DIO_PIN);
ESP8266Client client;

int readNoiseLevel() {
  unsigned long startMillis = millis();
  int signalMax = 0;
  int signalMin = 1024;

  while (millis() - startMillis < 50) {
    int sample = analogRead(SOUND_PIN);
    if (sample > signalMax) signalMax = sample;
    if (sample < signalMin) signalMin = sample;
  }

  int peakToPeak = signalMax - signalMin;
  return map(constrain(peakToPeak, 0, 600), 0, 600, 30, 100);
}

bool connectWiFi(int maxTries) {
  Serial.print(F("Connecting to Hotspot"));
  wifiConnected = false;

  for (int i = 0; i < maxTries; i++) {
    if (wifi.connectAP(ssid, pass)) {
      wifiConnected = true;
      failCount = 0;
      break;
    }
    Serial.print(F("."));
    delay(500);
  }

  if (wifiConnected) {
    Serial.println(F("\nHotspot Connected!"));
    delay(500);
  } else {
    Serial.println(F("\nHotspot Connect Failed!"));
  }
  return wifiConnected;
}

void enqueueReading(uint8_t noiseLevel, uint8_t pirState) {
  if (bufCount < BUF_SIZE) {
    buffer[bufHead].seq = seqNum++;
    buffer[bufHead].noise = noiseLevel;
    buffer[bufHead].pir = pirState;
    bufHead = (bufHead + 1) % BUF_SIZE;
    bufCount++;
  } else {
    Serial.println(F(" [Buffer Full! Drop]"));
  }
}

bool sendSingleReading(const Reading& r) {
  char payload[64];
  snprintf(payload, sizeof(payload),
           "{\"seq\":%u,\"noise\":%u,\"pir\":%u}",
           (unsigned int)r.seq, (unsigned int)r.noise, (unsigned int)r.pir);

  if (client.connect(piHost, piPort)) {
    client.println(payload);
    delay(100);
    client.stop();
    delay(100);
    Serial.print(F(" -> Sent seq "));
    Serial.println(r.seq);
    return true;
  } else {
    Serial.print(F(" -> TCP Failed (Buffered: "));
    Serial.print(bufCount);
    Serial.println(F(")"));
    return false;
  }
}

void flushBuffer() {
  if (bufCount == 0) return;

  if (!wifiConnected) {
    
    if (!connectWiFi(1)) return;
  }

  
  int sentThisCycle = 0;
  while (bufCount > 0 && sentThisCycle < 5) {
    if (sendSingleReading(buffer[bufTail])) {
      bufTail = (bufTail + 1) % BUF_SIZE;
      bufCount--;
      failCount = 0;
      sentThisCycle++;
    } else {
      failCount++;
      if (failCount >= 2) {
        wifiConnected = false; 
      }
      break;
    }
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(PIR_PIN, INPUT);

  display.setBrightness(0x0f);
  display.showNumberDec(0);

  if (!wifi.begin(2, 3)) {
    Serial.println(F("Wi-Fi Shield not found!"));
  } else {
    connectWiFi(5);
  }
}

void loop() {
  int noise = readNoiseLevel();
  int pir = digitalRead(PIR_PIN);

  display.showNumberDec(noise);

  if (noise >= NOISE_THRESHOLD) {
    digitalWrite(LED_PIN, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    digitalWrite(LED_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
  }

  if (millis() - lastSendTime >= sendInterval) {
    lastSendTime = millis();
    Serial.print(F("Noise: "));
    Serial.print(noise);
    Serial.print(F(" | PIR: "));
    Serial.print(pir);

    
    enqueueReading((uint8_t)noise, (uint8_t)pir);

    
    flushBuffer();
  }

  delay(200);
}
