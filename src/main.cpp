/*
 * Firmware Industrial para Sonoff Basic R2 (ESP8266) - PlatformIO Port
 */

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include <WiFiManager.h> // https://github.com/tzapu/WiFiManager
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <LittleFS.h>

// --- Configuración de Hardware ---
#define RELAY_PIN 12
#define LED_PIN 13

// Dirección de LED: ON=LOW, OFF=HIGH en Sonoff Basic
#define LED_ON LOW
#define LED_OFF HIGH

// --- Configuración MQTT por defecto ---
// --- Configuración MQTT por defecto ---
char mqtt_server[40] = "172.19.71.3";
char mqtt_port[6] = "1883";
char mqtt_user[32] = "sistemas";
char mqtt_pass[32] = "kingdom";
char device_name[32] = ""; // Nombre personalizado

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
const long heartbeatInterval = 5000; // 5 segundos (Ping rápido)
unsigned long lastReconnectAttempt = 0;

// Variables de Alarma
bool alarmActive = false;
unsigned long alarmEndTime = 0;

// --- Configuración IP Estática ---
char static_ip[16] = "";
char static_gw[16] = "";
char static_sn[16] = "";

// Flag para guardar configuración
bool shouldSaveConfig = false;

// Callback para notificar que se debe guardar la config
void saveConfigCallback () {
  Serial.println("Should save config");
  shouldSaveConfig = true;
}

// Prototipos
void setup();
void loop();
void mqttCallback(char* topic, byte* payload, unsigned int length);
void setRelay(bool state);
void checkAlarm();
void reconnect();
void sendHeartbeat();

void setup() {
  Serial.begin(115200);
  
  // Configurar Pines
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); // Relé Apagado por defecto
  digitalWrite(LED_PIN, LED_OFF);

  Serial.println("\n--- SONOFF BASIC R2 (DomoticaKing) INIT ---");
  
  // Generar ID único por defecto
  char hex_id[20];
  sprintf(hex_id, "%06X", ESP.getChipId());
  chipId = String(hex_id);
  
  // Default name is sonoff_{CHIPID}
  String defaultName = "sonoff_" + chipId;
  
  // --- Botón de Reset (GPIO 0) ---
  pinMode(0, INPUT_PULLUP);

  // --- MODO RESCATE (Mantener presionado al encender) ---
  if (digitalRead(0) == LOW) {
    Serial.println(">>> MODO RESCATE DETECTADO <<<");
    // Parpadear SOS
    for(int i=0; i<3; i++) { digitalWrite(LED_PIN, LED_ON); delay(100); digitalWrite(LED_PIN, LED_OFF); delay(100); }
    delay(500);
    for(int i=0; i<3; i++) { digitalWrite(LED_PIN, LED_ON); delay(300); digitalWrite(LED_PIN, LED_OFF); delay(300); }
    delay(500);
    for(int i=0; i<3; i++) { digitalWrite(LED_PIN, LED_ON); delay(100); digitalWrite(LED_PIN, LED_OFF); delay(100); }
    
    Serial.println("Iniciando Portal de Rescate: DomoticaKing_Rescate");
    WiFiManager wm;
    wm.resetSettings(); // Asegurar limpieza total
    if (!wm.startConfigPortal("DomoticaKing_Rescate")) {
      Serial.println("Fallo al iniciar portal rescate");
      delay(3000);
      ESP.restart();
    }
    Serial.println("Salida de portal rescate - Reiniciando");
    delay(1000);
    ESP.restart();
  }

  // --- Montar Sistema de Archivos para Configuración ---
  Serial.println("Montando FS...");
  if (LittleFS.begin()) {
    if (LittleFS.exists("/config.json")) {
      Serial.println("Leyendo config.json");
      File configFile = LittleFS.open("/config.json", "r");
      if (configFile) {
        size_t size = configFile.size();
        std::unique_ptr<char[]> buf(new char[size]);
        configFile.readBytes(buf.get(), size);
        DynamicJsonDocument json(1024);
        DeserializationError error = deserializeJson(json, buf.get());
        if (!error) {
          // Leer IP Estática
          if(json.containsKey("ip")) strcpy(static_ip, json["ip"]);
          if(json.containsKey("gw")) strcpy(static_gw, json["gw"]);
          if(json.containsKey("sn")) strcpy(static_sn, json["sn"]);
          // Leer MQTT
          if(json.containsKey("mqtt_server")) strcpy(mqtt_server, json["mqtt_server"]);
          if(json.containsKey("mqtt_port")) strcpy(mqtt_port, json["mqtt_port"]);
          if(json.containsKey("mqtt_user")) strcpy(mqtt_user, json["mqtt_user"]);
          if(json.containsKey("mqtt_pass")) strcpy(mqtt_pass, json["mqtt_pass"]);
          // Leer Nombre Dispositivo
          if(json.containsKey("device_name")) strcpy(device_name, json["device_name"]);
          
          Serial.println("Configuración cargada.");
        } else {
          Serial.println("Error parseando JSON config");
        }
      }
    }
  } else {
    Serial.println("Error montando FS");
    LittleFS.format();
  }

  // Si el nombre está vacío, usar default
  if (strlen(device_name) == 0) {
      strcpy(device_name, defaultName.c_str());
  }

  // Construir tópicos con el NOMBRE FINAL
  topic_prefix = "robot/" + String(device_name);
  topic_cmnd_power = topic_prefix + "/cmnd/POWER";
  topic_cmnd_alarm = topic_prefix + "/cmnd/ALARM";
  topic_stat_status = topic_prefix + "/stat/STATUS";
  topic_tele_state = topic_prefix + "/tele/STATE";

  Serial.print("Device Name: "); Serial.println(device_name);

  // --- WiFiManager ---
  WiFiManager wifiManager;
  wifiManager.setSaveConfigCallback(saveConfigCallback);

  // Parámetros Custom
  WiFiManagerParameter custom_device_name("name", "Nombre Dispositivo", device_name, 32);
  WiFiManagerParameter custom_mqtt_server("server", "MQTT Server", mqtt_server, 40);
  WiFiManagerParameter custom_mqtt_port("port", "MQTT Port", mqtt_port, 6);
  WiFiManagerParameter custom_mqtt_user("user", "MQTT User", mqtt_user, 32);
  WiFiManagerParameter custom_mqtt_pass("pass", "MQTT Password", mqtt_pass, 32);

  WiFiManagerParameter custom_ip("ip", "IP Estatica (Opcional)", static_ip, 15);
  WiFiManagerParameter custom_gw("gw", "Gateway", static_gw, 15);
  WiFiManagerParameter custom_sn("sn", "Subnet", static_sn, 15);
  
  wifiManager.addParameter(&custom_device_name);
  wifiManager.addParameter(&custom_mqtt_server);
  wifiManager.addParameter(&custom_mqtt_port);
  wifiManager.addParameter(&custom_mqtt_user);
  wifiManager.addParameter(&custom_mqtt_pass);
  
  wifiManager.addParameter(&custom_ip);
  wifiManager.addParameter(&custom_gw);
  wifiManager.addParameter(&custom_sn);

  // set static ip
  IPAddress _ip, _gw, _sn;
  if (String(static_ip).length() > 0 && _ip.fromString(static_ip)) {
     if (String(static_gw).length() > 0 && _gw.fromString(static_gw)) {
        if (String(static_sn).length() > 0 && _sn.fromString(static_sn)) {
           Serial.println("Forzando IP Estática: " + String(static_ip));
           wifiManager.setSTAStaticIPConfig(_ip, _gw, _sn);
        }
     }
  }

  // Callbacks visuales
  wifiManager.setAPCallback([](WiFiManager *myWiFiManager) {
    Serial.println("Modo AP Activado");
    Serial.println(WiFi.softAPIP());
    // Visual feedback
    for(int i=0; i<10; i++) { digitalWrite(LED_PIN, LED_ON); delay(100); digitalWrite(LED_PIN, LED_OFF); delay(100); }
  });

  wifiManager.setConfigPortalTimeout(180); 

  String portalName = "DomoticaKing_" + String(ESP.getChipId());
  
  if (!wifiManager.autoConnect(portalName.c_str())) {
    Serial.println("Fallo al conectar o timeout. Reiniciando...");
    delay(3000);
    ESP.restart();
  }

  // --- Guardar config si hubo cambios ---
  if (shouldSaveConfig) {
    strcpy(device_name, custom_device_name.getValue());
    strcpy(static_ip, custom_ip.getValue());
    strcpy(static_gw, custom_gw.getValue());
    strcpy(static_sn, custom_sn.getValue());
    
    strcpy(mqtt_server, custom_mqtt_server.getValue());
    strcpy(mqtt_port, custom_mqtt_port.getValue());
    strcpy(mqtt_user, custom_mqtt_user.getValue());
    strcpy(mqtt_pass, custom_mqtt_pass.getValue());

    Serial.println("Guardando config a FS...");
    DynamicJsonDocument json(1024);
    json["device_name"] = device_name;
    json["ip"] = static_ip;
    json["gw"] = static_gw;
    json["sn"] = static_sn;
    json["mqtt_server"] = mqtt_server;
    json["mqtt_port"] = mqtt_port;
    json["mqtt_user"] = mqtt_user;
    json["mqtt_pass"] = mqtt_pass;

    File configFile = LittleFS.open("/config.json", "w");
    if (!configFile) {
      Serial.println("Error abriendo config.json para escritura");
    } else {
      serializeJson(json, configFile);
      configFile.close();
      Serial.println("Configuración guardada. Reiniciando para aplicar cambios...");
      delay(1000);
      ESP.restart();
    }
  }

  Serial.println("Conectado a WiFi :)");
  Serial.print("IP Actual: "); Serial.println(WiFi.localIP());
  digitalWrite(LED_PIN, LED_OFF); 

  // --- ArduinoOTA ---
  ArduinoOTA.setHostname(device_name); // Hostname OTA = Device Name
  ArduinoOTA.setPassword("kingdom");
  ArduinoOTA.onStart([]() { Serial.println("OTA Start"); });
  ArduinoOTA.onEnd([]() { Serial.println("\nOTA End"); });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) { Serial.printf("Progress: %u%%\r", (progress / (total / 100))); });
  ArduinoOTA.onError([](ota_error_t error) { Serial.printf("Error[%u]\n", error); });
  ArduinoOTA.begin();

  // --- MQTT Setup ---
  int port = atoi(mqtt_port);
  client.setServer(mqtt_server, port);
  client.setCallback(mqttCallback);
  client.setBufferSize(512); 
}

void loop() {
  // Manejo de Botón para Reset WiFi (GPIO 0)
  static unsigned long pressStartTime = 0;
  static bool pressing = false;

  // Botón presionado (LOW)
  if (digitalRead(0) == LOW) {
    if (!pressing) {
      pressing = true;
      pressStartTime = millis();
      Serial.println(">>> Boton presionado... mantenlo 5s para reset <<<");
    }
    
    unsigned long duration = millis() - pressStartTime;
    // Feedback visual cada segundo
    if (duration > 1000 && (duration / 500) % 2 == 0) digitalWrite(LED_PIN, LED_ON);
    else digitalWrite(LED_PIN, LED_OFF);

    if (duration > 5000) {
      Serial.println("!!! RESET WIFI DETECTADO !!!");
      
      // Indicar éxito con parpadeo rápido
      for(int i=0; i<20; i++) { digitalWrite(LED_PIN, !digitalRead(LED_PIN)); delay(50); }
      
      WiFiManager wm;
      wm.resetSettings();
      WiFi.disconnect(true); // Borrar credenciales SDK
      
      // También borrar config.json para eliminar IP Estática
      LittleFS.begin();
      if(LittleFS.exists("/config.json")) {
        LittleFS.remove("/config.json");
        Serial.println("IP Estática borrada");
      }

      delay(500);
      Serial.println("Configuración borrada. Reiniciando...");
      delay(1000);
      ESP.restart();
    }
  } else {
    // Botón soltado
    if (pressing) {
      pressing = false;
      Serial.println("Boton soltado antes de tiempo.");
      digitalWrite(LED_PIN, LED_OFF);
    }
  }

  if (!client.connected()) {
    reconnect();
  } else {
    client.loop();
  }
  ArduinoOTA.handle();

  unsigned long now = millis();
  if (now - lastHeartbeat > heartbeatInterval) {
    lastHeartbeat = now;
    sendHeartbeat();
  }

  checkAlarm();
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  Serial.print("Mensaje recibido ["); Serial.print(topic); Serial.print("]: "); Serial.println(msg);

  if (String(topic) == topic_cmnd_power) {
    if (msg == "ON") {
      setRelay(true);
      client.publish(topic_stat_status.c_str(), "ON");
    } else if (msg == "OFF") {
      setRelay(false);
      client.publish(topic_stat_status.c_str(), "OFF");
    }
  }
  else if (String(topic) == topic_cmnd_alarm) {
    long seconds = msg.toInt();
    if (seconds > 0) {
      Serial.printf("Activando alarma por %ld segundos\n", seconds);
      setRelay(true);
      alarmActive = true;
      alarmEndTime = millis() + (seconds * 1000);
      client.publish(topic_stat_status.c_str(), "ALARM_ACTIVE");
    }
  }
}

void setRelay(bool state) {
  digitalWrite(RELAY_PIN, state ? HIGH : LOW);
  digitalWrite(LED_PIN, state ? LED_ON : LED_OFF);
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
  // Loop hasta que estemos conectados
  // Variable global lastReconnectAttempt usada para no bloquear
  unsigned long now = millis();

  if (now - lastReconnectAttempt > 5000) {
    lastReconnectAttempt = now;
    Serial.print("Intentando conexión MQTT...");
    
    // Crear un ID de cliente aleatorio o estático
    String clientId = "Sonoff-" + chipId;
    
    // Intentar conectar
    // LWT: Tópico, Payload, Retain, QoS (0)
    String lwt_topic = topic_prefix + "/LWT";
    
    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass, lwt_topic.c_str(), 1, true, "Offline")) {
      Serial.println("Conectado");
      // Publicar anuncio de nacimiento...
      client.publish(lwt_topic.c_str(), "Online", true);
      
      // Suscribirse de nuevo
      client.subscribe(topic_cmnd_power.c_str());
      client.subscribe(topic_cmnd_alarm.c_str());
      Serial.println("Suscrito a: " + topic_cmnd_power);
    } else {
      Serial.print("falló, rc=");
      Serial.print(client.state());
      Serial.println(" reintentando en 5 segundos");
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
  }
}
