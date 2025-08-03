
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <FS.h>     // Include the SPIFFS library for Version handling
#include <SPIFFS.h> // Include the SPIFFS library for Version handling
#include <PubSubClient.h>

const char* ssid = "Kis-Szikora";
const char* password = "Kishangya";

bool wifiConnected = false;

const int ledPin = LED_BUILTIN;
unsigned long previousMillis = 0;
const unsigned long interval = 500;
bool ledState = LOW;
const int pwmChannel = 0;
const int pwmFreq = 5000;
const int pwmResolution = 8;
const int brightness = 0.15 * 255;

#define NUM_PCF 2
#define RELAYS_PER_PCF 8
#define NUM_RELAYS (NUM_PCF * RELAYS_PER_PCF)

// PCF8574 címek 0x20-tól 0x27-ig
const uint8_t PCF8574_ADDR[NUM_PCF] = {0x20, 0x21};//, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};

// Relék állapota (HIGH = kikapcsolva, LOW = bekapcsolva)
uint8_t relayState[NUM_RELAYS]; // 0: LOW, 1: HIGH

// PCF8574 aktuális kimeneti bájtjai
uint8_t pcfOutput[NUM_PCF];

int build_number = 0;

char macAddress[18];
char device_name[32];
char device_name_short[5];
char device_identifiers[32];
char device_manufacturer[32];
char device_model[32];
char device_sw_version[32];

WiFiClient espClient;
PubSubClient client(espClient);
bool MQTT_Configured = true;

char global_mqtt_server[64] = "192.168.0.212";
char global_mqtt_user[64] = "mqtt_esp";
char global_mqtt_password[64] = "mqtt_esp";



void initializeBuildInfo()
{
  
  // Get and print the build date and time
  Serial.printf("Build Date: %s, Build Time: %s\n", __DATE__, __TIME__);

  // Update the ui_BuildDateValue with the build date and time
  //lv_label_set_text_fmt(ui_lblBuildDateValue, "%s %s", __DATE__, __TIME__);
  
  // Read the build number from version.txt
  if (!SPIFFS.begin(true)) {
    Serial.println("An Error has occurred while mounting SPIFFS");
    return;
  }

  File versionFile = SPIFFS.open("/version.txt", "r");
  if (!versionFile) {
    Serial.println("Failed to open version file");
    return;
  }

  build_number = versionFile.parseInt();
  Serial.printf("Build_number: %d \n", build_number);
  versionFile.close();

  // Update the ui_VerValue with the code version
  device_sw_version[16];
  sprintf(device_sw_version, "v1.1.%d", build_number);
  //lv_label_set_text(ui_lblBuildVersionValue, device_sw_version);
}

void publishDiscoveryMessages() {
  if (!client.connected()) return;  // Ne próbáljunk publish-olni, ha nincs kapcsolat

  Serial.println("Publishing discovery...");
  if (!client.connected()) {
    Serial.println("MQTT client is not connected.");
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi is not connected.");
      return;
  }


  char rssi_discovery_topic[128];
  snprintf(rssi_discovery_topic, sizeof(rssi_discovery_topic), "homeassistant/sensor/%s_wifi_rssi/config", macAddress);
  char rssi_discovery_payload[512];
  snprintf(rssi_discovery_payload, sizeof(rssi_discovery_payload),
  "{"
    "\"name\":\"WiFi RSSI\","
    "\"uniq_id\":\"%s_wifi_rssi_%s\","
    "\"state_topic\":\"%s_%s/wifi/rssi\","
    "\"unit_of_measurement\":\"dBm\","
    "\"device_class\":\"signal_strength\","
    "\"device\":{"
      "\"name\":\"%s\","
      "\"identifiers\":[\"%s\"],"
      "\"manufacturer\":\"%s\","
      "\"model\":\"%s\","
      "\"sw_version\":\"%s\""
    "}"
  "}", device_name_short, macAddress, device_name_short, macAddress, device_name, device_identifiers, device_manufacturer, device_model, device_sw_version);
  bool result_rssi = client.publish(rssi_discovery_topic, rssi_discovery_payload, false);
  Serial.print("MQTT: RSSI discovery publish result: ");
  Serial.println(result_rssi ? "OK" : "FAILED");
//  if (!result_rssi) {
//    Serial.print("MQTT client state: ");
//    Serial.println(client.state());
//  }

// Relay discovery for 16 relays
for (int i = 0; i < 16; ++i) {
  char relay_discovery_topic[128];
  snprintf(relay_discovery_topic, sizeof(relay_discovery_topic), "homeassistant/switch/%s_relay_%d/config", macAddress, i + 1);
  char relay_discovery_payload[512];
  /*
  "\"device_class\":\"switch\","
  */
  snprintf(relay_discovery_payload, sizeof(relay_discovery_payload),
    "{"
      "\"name\":\"Relay %d\","
      "\"uniq_id\":\"%s_relay_%d_%s\","
      "\"state_topic\":\"%s_%s/relay/%d/state\","
      "\"command_topic\":\"%s_%s/relay/%d/set\","
      "\"icon\":\"mdi:toggle-switch\","
      "\"device\":{"
        "\"name\":\"%s\","
        "\"identifiers\":[\"%s\"],"
        "\"manufacturer\":\"%s\","
        "\"model\":\"%s\","
        "\"sw_version\":\"%s\""
      "}"
    "}",
    i + 1, device_name_short, i + 1, macAddress,
    device_name_short, macAddress, i + 1,
    device_name_short, macAddress, i + 1,
    device_name, device_identifiers, device_manufacturer, device_model, device_sw_version
  );

  bool result_relay = client.publish(relay_discovery_topic, relay_discovery_payload, true);
  Serial.printf("MQTT: Relay %d discovery publish result: %s\n", i + 1, result_relay ? "OK" : "FAILED");
}

}



void publishMQTTSensoraDatas() {
  static unsigned long lastRSSIPublish = 0;
  if (MQTT_Configured && millis() - lastRSSIPublish > 5000 && client.connected()) { // 5 másodpercenként publikálja az RSSI-t
    lastRSSIPublish = millis();
    long rssi = WiFi.RSSI(); // Lekérdezi az aktuális WiFi jel erősséget
    char rssiStr[10];
    snprintf(rssiStr, sizeof(rssiStr), "%ld", rssi); // Átalakítja szöveggé
    Serial.print("WiFi RSSI: ");
    Serial.println(rssiStr); // Kiírja a soros monitorra
    // MQTT üzenet publikálása
    char topic[64];
    snprintf(topic, sizeof(topic), "%s_%s/wifi/rssi", device_name_short, macAddress);
    client.publish(topic, rssiStr, true); // Publikálja az MQTT szerverre

      // Relé állapotok visszaküldése
    for (uint8_t i = 0; i < NUM_RELAYS; i++) {
      String topic = String(device_name_short) + "_" + String(macAddress) + "/relay/" + String(i + 1) + "/state";
      String payload = relayState[i] ? "ON" : "OFF";
      client.publish(topic.c_str(), payload.c_str(), true);
    }

 }
}


bool MQTT_Connect() {
  if (client.connect("esp32_Irrigation_System", global_mqtt_user, global_mqtt_password)) {
    Serial.println("MQTT: Connected to the MQTT server!");
    //client.subscribe("esp32/water"); Ez a fogadáshoz kell

    char relay_subscribe_topic[64];
    snprintf(relay_subscribe_topic, sizeof(relay_subscribe_topic), "%s_%s/relay/+/set", device_name_short, macAddress);
    client.subscribe(relay_subscribe_topic);

    // Discovery topicok küldése
    publishDiscoveryMessages();
    return true;
  } else {
    Serial.print("MQTT: Not able to connect the MQTT server!, error code: ");
    Serial.println(client.state());
    return false;
  }
}

void MQTT_setup(){
  static ulong last_MQTT_Connect = 0;
  if (millis() - last_MQTT_Connect >= 5000) { // Refresh every 100ms
    last_MQTT_Connect = millis();
    if (MQTT_Configured && wifiConnected) {
      client.setServer(global_mqtt_server, 1883);
      client.setBufferSize(1024);
      //client.setCallback(callback);
      while (!client.connected()) {
        Serial.print("Kapcsolódás az MQTT szerverhez: ");
        Serial.println(global_mqtt_server);
    
        if (MQTT_Connect()) {
          break;
        } else {
          
            //Serial.print("MQTT: Not able to connect the MQTT server!, error code: ");
            //Serial.print(client.state());
            Serial.println(". retry after 5 sec...");
        }
      }
    }
  }
}

void writePCF8574(uint8_t pcfIdx) {
  Serial.printf("PCF8574_ADDR[pcfIdx]: 0x%02X\n", PCF8574_ADDR[pcfIdx]);
  Serial.printf("pcfOutput[pcfIdx]: 0b");
  for (int b = 7; b >= 0; b--) {
    Serial.print((pcfOutput[pcfIdx] >> b) & 1);
  }
  Serial.println();
  Wire.beginTransmission(PCF8574_ADDR[pcfIdx]);
  Wire.write(pcfOutput[pcfIdx]);
  Wire.endTransmission();
}

// reléIdx: 0..63, state: true=bekapcsolva (LOW), false=kikapcsolva (HIGH)
void setRelay(uint8_t relayIdx, bool state) {
  if (relayIdx >= NUM_RELAYS) return;
  relayState[relayIdx] = state; // LOW: bekapcsolva, HIGH: kikapcsolva
  Serial.printf("relayState[relayIdx]: %d\n", relayState[relayIdx]);
  uint8_t pcfIdx = relayIdx / RELAYS_PER_PCF;
  uint8_t bitIdx = relayIdx % RELAYS_PER_PCF;
  if (state) {
    pcfOutput[pcfIdx] &= ~(1 << bitIdx); // LOW
  } else {
    pcfOutput[pcfIdx] |= (1 << bitIdx);  // HIGH
  }
  writePCF8574(pcfIdx);

  // MQTT visszajelzés Home Assistantnak
  String topic = String(device_name_short) + "_" + String(macAddress) + "/relay/" + String(relayIdx + 1) + "/state";
  String payload = state ? "ON" : "OFF";
  client.publish(topic.c_str(), payload.c_str(), true); // true = retained
}

// reléIdx: 0..63, toggle: átbillenti a relé állapotát
void toggleRelay(uint8_t relayIdx) {
  if (relayIdx >= NUM_RELAYS) return;
  bool newState = !relayState[relayIdx];
  Serial.printf("relayIdx: %d\n", relayIdx);
  Serial.printf("newState: %d\n", newState);
  setRelay(relayIdx, newState);
}

void initVariables(){

  snprintf(macAddress, sizeof(macAddress), "%02X%02X%02X%02X%02X%02X", 
           WiFi.macAddress()[0], WiFi.macAddress()[1], WiFi.macAddress()[2], 
           WiFi.macAddress()[3], WiFi.macAddress()[4], WiFi.macAddress()[5]);

  //Device információk inicializálása
  snprintf(device_name, sizeof(device_name), "Irrigation Switch System");
  snprintf(device_name_short, sizeof(device_name_short), "ISS");
  snprintf(device_identifiers, sizeof(device_identifiers), "irrigation_switch_system_%s", macAddress);
  snprintf(device_manufacturer, sizeof(device_manufacturer), "Kislac Workshop");
  snprintf(device_model, sizeof(device_model), "esp32-NodeMCU_ESP-WROOM-32S");
  //snprintf(device_sw_version, sizeof(device_sw_version), "v1.0.%d", build_number);

  Serial.printf("Device Name: %s\n", device_name);
  Serial.printf("Device Name Short: %s\n", device_name_short);
  Serial.printf("Device Identifiers: %s\n", device_identifiers);
  Serial.printf("Device Manufacturer: %s\n", device_manufacturer);
  Serial.printf("Device Model: %s\n", device_model);
  Serial.printf("Device SW Version: %s\n", device_sw_version);
  Serial.printf("Device MAC Address: %s\n", macAddress);

}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String topicStr = String(topic);
  String payloadStr;
  for (unsigned int i = 0; i < length; i++) payloadStr += (char)payload[i];
  Serial.printf("Received MQTT message. Topic: %s, Payload: %s\n", topic, payloadStr.c_str());

  // Ellenőrizd, hogy a topic megfelel-e a mintának
  String prefix = String(device_name_short) + "_" + String(macAddress) + "/relay/";
  String suffix = "/set";
  if (topicStr.startsWith(prefix) && topicStr.endsWith(suffix)) {
    int start = prefix.length();
    int end = topicStr.length() - suffix.length();
    String relayNumStr = topicStr.substring(start, end);
    int relayIdx = relayNumStr.toInt() - 1; // 1..64 -> 0..63

    if (relayIdx >= 0 && relayIdx < NUM_RELAYS) {
      bool state = (payloadStr == "ON");
      setRelay(relayIdx, state);
      Serial.printf("MQTT: Relé %d állapota: %s\n", relayIdx + 1, state ? "BE (LOW)" : "KI (HIGH)");
    }
  }
}

void setup() {
  ledcSetup(pwmChannel, pwmFreq, pwmResolution);
  ledcAttachPin(ledPin, pwmChannel);
  Wire.begin(21, 22); // SDA: GPIO21, SCL: GPIO22


  Serial.begin(115200);

  initializeBuildInfo();


  WiFi.begin(ssid, password);
  Serial.print("Csatlakozás a WiFi hálózathoz...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi csatlakozva!");
  Serial.print("IP cím: ");
  Serial.println(WiFi.localIP());
  wifiConnected = true;

  // Minden relé HIGH (kikapcsolva)
  for (uint8_t i = 0; i < NUM_PCF; i++) {
    pcfOutput[i] = 0xFF;
    writePCF8574(i);
  }
  for (uint8_t i = 0; i < NUM_RELAYS; i++) {
    relayState[i] = 0; // Kikapcsolva
  }
  // Kiolvassuk az összes PCF8574 aktuális állapotát és kiírjuk
  Serial.println("PCF8574 állapotok:");
  for (uint8_t i = 0; i < NUM_PCF; i++) {
    Wire.requestFrom(PCF8574_ADDR[i], (uint8_t)1);
    if (Wire.available()) {
      uint8_t state = Wire.read();
      Serial.printf("PCF[%d] (0x%02X): 0b", i, PCF8574_ADDR[i]);
      for (int b = 7; b >= 0; b--) {
        Serial.print((state >> b) & 1);
      }
      Serial.println();
    } else {
      Serial.printf("PCF[%d] (0x%02X): Nem olvasható!\n", i, PCF8574_ADDR[i]);
    }

  }


  initVariables();
  client.setCallback(onMqttMessage);
  Serial.println("Relévezérlés indítva. Írj be relé számot (1..64), majd 1s-on belül Enter!");
}

void loop() {
  static String input = "";
  static unsigned long lastInputTime = 0;

  unsigned long currentMillis = millis();

  if (!client.connected()) MQTT_setup();
      client.loop();

  publishMQTTSensoraDatas();




  // LED villogtatás
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;
    ledState = !ledState;
    if (ledState) {
      ledcWrite(pwmChannel, brightness);
    } else {
      ledcWrite(pwmChannel, 0);
    }
    //Serial.print("LED állapot: ");
    //Serial.println(ledState ? "BE (15%)" : "KI");
  }
  // Soros beolvasás 1s időablakban (nem blokkoló)
  if (Serial.available()) {
    char c = Serial.read();
    if (c >= '0' && c <= '9') {
      input += c;
      lastInputTime = millis();
    } else if (c == '\n' || c == '\r') {
      // Enter leütés
      lastInputTime = millis(); // Frissítjük, hogy feldolgozásra kerüljön
    }
  }

  // Ha van input és eltelt 1s az utolsó karakter óta, dolgozzuk fel
  if (input.length() > 0 && millis() - lastInputTime > 1000) {
    int relayIdx = input.toInt() - 1; // 1..64 -> 0..63
    if (relayIdx >= 0 && relayIdx < NUM_RELAYS) {
      toggleRelay(relayIdx);
      Serial.printf("Relé %d átbillentve. Új állapot: %s\n", relayIdx + 1, relayState[relayIdx] ? "BEKAPCSOLVA (LOW)" : "KIKAPCSOLVA (HIGH)");
    } else {
      Serial.println("Érvénytelen relé szám!");
    }
    input = "";
    lastInputTime = 0;
  }
}