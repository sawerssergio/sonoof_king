/*
 * Firmware Industrial para Sonoff Basic R2 (ESP8266)
 * --------------------------------------------------
 * Requisitos:
 * 1. WiFiManager para configuración de red (Portal Cautivo 'SONOFF_CONFIG').
 * 2. MQTT con IP fija (172.19.71.3), credenciales (sistemas/kingdom) y tópicos dinámicos.
 * 3. OTA protegido (password: kingdom).
 * 4. Lógica de Relé (GPIO 12), LED Activo Bajo (GPIO 13).
 * 5. Heartbeat (30s) y Last Will.
 * 6. Función de Alarma Temporizada.
 * 
 * NOTA IMPORTANTE - CONEXIÓN 24VDC:
 * Este Sonoff controla una electroválvula de 24VDC. El Sonoff entrega 110/220VAC en su salida.
 * NO CONECTAR DIRECTAMENTE los 24VDC a la salida del Sonoff.
 * ESQUEMA RECOMENDADO:
 * [ Salida Sonoff (L_out, N) ] --> [ Bobina de Relé/Contactor 110/220VAC ]
 * [ Contacto Seco del Relé ] --> [ Fuente 24VDC (+) ] --> [ Electroválvula (+) ]
 * 
 * Librerías requeridas (Instalar desde Gestor de Librerías):
 * - WiFiManager by tzapu
 * - PubSubClient by Nick O'Leary
 * - ArduinoJson by Benoit Blanchon
 */

#include <ESP8266WiFi.h>
#include <WiFiManager.h> // https://github.com/tzapu/WiFiManager
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>

// --- Configuración de Hardware ---
#define RELAY_PIN 12
#define LED_PIN 13

// Dirección de LED: ON=LOW, OFF=HIGH en Sonoff Basic
#define LED_ON LOW
#define LED_OFF HIGH

// --- Configuración MQTT ---
const char* mqtt_server = "172.19.71.3";
const int mqtt_port = 1883;
const char* mqtt_user = "sistemas";
const char* mqtt_pass = "kingdom";

// --- Variables Globales ---
WiFiClient espClient;
PubSubClient client(espClient);

// Tópicos (se construirán dinámicamente)
String chipId;
String topic_prefix;
String topic_cmnd_power;
String topic_cmnd_alarm;
String topic_stat_status;
String topic_tele_state;

// Temporizadores
unsigned long lastHeartbeat = 0;
const long heartbeatInterval = 30000; // 30 segundos

// Variables de Alarma
bool alarmActive = false;
unsigned long alarmEndTime = 0;

void setup() {
  Serial.begin(115200);
  
  // Configurar Pines
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); // Relé Apagado por defecto
  digitalWrite(LED_PIN, LED_OFF);

  // Generar ID único
  char hex_id[20];
  sprintf(hex_id, "%06X", ESP.getChipId());
  chipId = String(hex_id);
  topic_prefix = "robot/sonoff_" + chipId;
  
  // Construir tópicos
  topic_cmnd_power = topic_prefix + "/cmnd/POWER";
  topic_cmnd_alarm = topic_prefix + "/cmnd/ALARM";
  topic_stat_status = topic_prefix + "/stat/STATUS";
  topic_tele_state = topic_prefix + "/tele/STATE";

  Serial.println("\n--- SONOFF BASIC R2 INIT ---");
  Serial.print("Device ID: "); Serial.println(chipId);

  // --- WiFiManager ---
  WiFiManager wifiManager;
  
  // Añadir parámetros personalizados para IP Estática si es necesario en el futuro
  // WiFiManager intenta conectar. Si falla, inicia AP.
  wifiManager.setAPCallback([](WiFiManager *myWiFiManager) {
    Serial.println("Modo AP Activado");
    Serial.println(WiFi.softAPIP());
    // Parpadeo rápido para indicar modo configuración
    for(int i=0; i<10; i++) {
        digitalWrite(LED_PIN, LED_ON); delay(100);
        digitalWrite(LED_PIN, LED_OFF); delay(100);
    }
  });

  // Configurar IP estática, Gateway & Subnet (Opcional, manejado por WiFiManager si se configuran campos custom)
  // Para simplificar, usamos la gestión nativa de WiFiManager que permite poner IP fija en el portal.
  
  // Nombre del Portal
  if (!wifiManager.autoConnect("SONOFF_CONFIG")) {
    Serial.println("Fallo al conectar y timeout alcanzado");
    ESP.restart();
    delay(1000);
  }

  Serial.println("Conectado a WiFi :)");
  digitalWrite(LED_PIN, LED_OFF); // Apagar LED al conectar

  // --- ArduinoOTA ---
  ArduinoOTA.setHostname(("Sonoff-" + chipId).c_str());
  ArduinoOTA.setPassword("kingdom");

  ArduinoOTA.onStart([]() {
    String type = (ArduinoOTA.getCommand() == U_FLASH) ? "sketch" : "filesystem";
    Serial.println("Start updating " + type);
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
    else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
    else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
    else if (error == OTA_END_ERROR) Serial.println("End Failed");
  });
  ArduinoOTA.begin();

  // --- MQTT Setup ---
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback);
  
  // Memoria optimizada (opcional, asegurar no usar buffers gigantes)
  client.setBufferSize(512); 
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();
  ArduinoOTA.handle();

  // Heartbeat
  unsigned long now = millis();
  if (now - lastHeartbeat > heartbeatInterval) {
    lastHeartbeat = now;
    sendHeartbeat();
  }

  // Alarma (Timer)
  checkAlarm();
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  Serial.print("Mensaje recibido ["); Serial.print(topic); Serial.print("]: "); Serial.println(msg);

  // Control POWER
  if (String(topic) == topic_cmnd_power) {
    if (msg == "ON") {
      setRelay(true);
      client.publish(topic_stat_status.c_str(), "ON");
    } else if (msg == "OFF") {
      setRelay(false);
      client.publish(topic_stat_status.c_str(), "OFF");
    }
  }
  // Control ALARM (Timer en segundos)
  else if (String(topic) == topic_cmnd_alarm) {
    long seconds = msg.toInt();
    if (seconds > 0) {
      Serial.printf("Activando alarma por %ld segundos\n", seconds);
      setRelay(true); // Activa Relé
      alarmActive = true;
      alarmEndTime = millis() + (seconds * 1000);
      client.publish(topic_stat_status.c_str(), "ALARM_ACTIVE");
    }
  }
}

void setRelay(bool state) {
  digitalWrite(RELAY_PIN, state ? HIGH : LOW);
  digitalWrite(LED_PIN, state ? LED_ON : LED_OFF); // LED invertido
}

void checkAlarm() {
  if (alarmActive && millis() > alarmEndTime) {
    Serial.println("Tiempo de alarma finalizado. Apagando.");
    setRelay(false);
    alarmActive = false;
    client.publish(topic_stat_status.c_str(), "ALARM_FINISHED");
  }
}

void reconnect() {
  // Loop hasta conectar
  while (!client.connected()) {
    Serial.print("Conectando MQTT...");
    // Last Will: topic status, msg "Offline", qos 1, retain true
    String lwt_topic = topic_prefix + "/LWT";
    if (client.connect(("Sonoff_" + chipId).c_str(), mqtt_user, mqtt_pass, lwt_topic.c_str(), 1, true, "Offline")) {
      Serial.println("Conectado");
      // Publicar Online
      client.publish(lwt_topic.c_str(), "Online", true);
      
      // Suscribirse
      client.subscribe(topic_cmnd_power.c_str());
      client.subscribe(topic_cmnd_alarm.c_str());
      Serial.println("Suscrito a: " + topic_cmnd_power);
    } else {
      Serial.print("falló, rc=");
      Serial.print(client.state());
      Serial.println(" reintentando en 5s");
      delay(5000);
    }
  }
}

void sendHeartbeat() {
  StaticJsonDocument<200> doc;
  doc["id"] = chipId;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["uptime"] = millis() / 1000;
  doc["state"] = digitalRead(RELAY_PIN) ? "ON" : "OFF";

  char buffer[256];
  serializeJson(doc, buffer);
  
  if(client.publish(topic_tele_state.c_str(), buffer)) {
      Serial.println("Heartbeat enviado");
  } else {
      Serial.println("Fallo enviando Heartbeat");
  }
}
