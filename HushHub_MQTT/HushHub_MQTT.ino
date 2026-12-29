#include <SoftwareSerial.h>
#include <CytronWiFiShield.h>
#include <CytronWiFiClient.h>
#include <TM1637Display.h>
#include <MQTT.h>

// Hardware configuration
#define SOUND_PIN  A0
#define BUZZER_PIN 4
#define CLK_PIN    5
#define DIO_PIN    6
#define LED_PIN    7
#define PIR_PIN    8
#define NOISE_THRESHOLD 65

// Wi-Fi configuration
const char* ssid = "YOUR_24GHZ_WIFI_SSID";
const char* pass = "YOUR_WIFI_PASSWORD";

// MQTT broker configuration
const char* piHost = "192.168.1.100";
const int piPort = 8883;

const char* mqttTopic = "hushhub/studyroom01/node01/telemetry";
const char* mqttClientId = "hushhub-node01";
const char* mqttUsername = "hushhub-node01";
const char* mqttPassword = "YOUR_MQTT_PASSWORD";

// TLS network adapter
class SecureMQTTClient : public ESP8266Client {
public:
  int connect(const char* host, uint16_t port) override {
    return secure_connect(host, port);
  }

  int connect(IPAddress ip, uint16_t port) override {
    char host[16];

    snprintf(host, sizeof(host), "%u.%u.%u.%u",
             ip[0], ip[1], ip[2], ip[3]);

    return secure_connect(host, port);
  }
};

TM1637Display display(CLK_PIN, DIO_PIN);
SecureMQTTClient client;
MQTTClient mqttClient(128);

// Timing configuration
unsigned long lastSendTime = 0;
const unsigned long sendInterval = 5000;

unsigned long lastReconnectAttempt = 0;
const unsigned long reconnectInterval = 5000;

// Network state
bool wifiReady = false;
uint8_t connectionFailures = 0;

// Offline buffer: 72 readings
const uint8_t BUFFER_CAPACITY = 72;

struct SensorReading {
  uint16_t sequence;
  uint8_t noise;
  uint8_t pir;
};

SensorReading offlineBuffer[BUFFER_CAPACITY];

uint8_t offlineHead = 0;
uint8_t offlineTail = 0;
uint8_t offlineCount = 0;

uint16_t nextSequence = 0;

// Read relative noise level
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

  return map(constrain(peakToPeak, 0, 600),
             0, 600, 30, 100);
}

// Store readings in chronological order
bool storeReading(int noiseLevel, int pirState) {
  uint16_t sequence = nextSequence++;

  if (offlineCount >= BUFFER_CAPACITY) {
    Serial.println(F("ERROR: Offline buffer full!"));
    return false;
  }

  offlineBuffer[offlineTail].sequence = sequence;
  offlineBuffer[offlineTail].noise = noiseLevel;
  offlineBuffer[offlineTail].pir = pirState;

  offlineTail = (offlineTail + 1) % BUFFER_CAPACITY;
  offlineCount++;

  return true;
}

// Connect to the Wi-Fi access point
bool connectWiFi() {
  Serial.println(F("Connecting to Wi-Fi..."));

  wifiReady = wifi.connectAP(ssid, pass);

  if (wifiReady) {
    Serial.println(F("Wi-Fi connected!"));
  } else {
    Serial.println(F("Wi-Fi connection failed!"));
  }

  return wifiReady;
}

// Manage Wi-Fi and MQTT reconnection
void connectMQTT() {
  if (mqttClient.connected()) {
    return;
  }

  unsigned long now = millis();

  if (now - lastReconnectAttempt < reconnectInterval) {
    return;
  }

  lastReconnectAttempt = now;

  if (!wifiReady || connectionFailures >= 3) {
    client.stop();

    connectionFailures = 0;

    if (!connectWiFi()) {
      return;
    }
  }

  Serial.println(F("Connecting to MQTT over TLS..."));

  if (mqttClient.connect(mqttClientId,
                         mqttUsername,
                         mqttPassword)) {
    connectionFailures = 0;

    Serial.println(F("MQTT broker connected!"));
  } else {
    connectionFailures++;

    Serial.println(F("MQTT connection failed!"));

    client.stop();
  }
}

// Publish the oldest buffered reading
void flushOfflineBuffer() {
  if (!mqttClient.connected() || offlineCount == 0) {
    return;
  }

  SensorReading& reading = offlineBuffer[offlineHead];

  char body[64];

  snprintf(body, sizeof(body),
           "{\"seq\":%u,\"noise\":%u,\"pir\":%u}",
           (unsigned int)reading.sequence,
           (unsigned int)reading.noise,
           (unsigned int)reading.pir);

  // QoS 1, retain disabled
  if (mqttClient.publish(mqttTopic, body, false, 1)) {
    offlineHead = (offlineHead + 1) % BUFFER_CAPACITY;
    offlineCount--;

    Serial.print(F("Reading delivered. Pending: "));
    Serial.println(offlineCount);
  } else {
    Serial.println(F("Reading retained in buffer."));
  }
}

// Initialise hardware
void setup() {
  Serial.begin(9600);

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(PIR_PIN, INPUT);

  display.setBrightness(0x0f);
  display.showNumberDec(0);

  if (!wifi.begin(2, 3)) {
    Serial.println(F("Wi-Fi Shield not found!"));

    while (true);
  }

  mqttClient.begin(piHost, piPort, client);

  // Keep MQTT network operations reasonably bounded
  mqttClient.setOptions(15, true, 1000);

  Serial.println(F("HushHub started."));
}

// Main application loop
void loop() {
  int noise = readNoiseLevel();
  int pir = digitalRead(PIR_PIN);

  // Display relative noise reading
  display.showNumberDec(noise);

  // Local noise alerts
  if (noise >= NOISE_THRESHOLD) {
    digitalWrite(LED_PIN, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    digitalWrite(LED_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
  }

  // Collect readings regardless of network state
  if (millis() - lastSendTime >= sendInterval) {
    lastSendTime = millis();

    storeReading(noise, pir);

    Serial.print(F("Noise: "));
    Serial.print(noise);
    Serial.print(F(" | PIR: "));
    Serial.print(pir);
    Serial.print(F(" | Buffered: "));
    Serial.println(offlineCount);
  }

  // Maintain network connectivity
  connectMQTT();

  if (mqttClient.connected()) {
    mqttClient.loop();
    flushOfflineBuffer();
  }

  delay(200);
}
