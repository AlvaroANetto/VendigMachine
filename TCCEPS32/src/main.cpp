#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>

// Wi-Fi, token e IP fixo ficam em include/secrets.h (copie de secrets.example.h)
#include "secrets.h"

#define HOSTNAME "vending-esp32"   // acessivel tambem como http://vending-esp32.local

// Limite de passos por chamada (evita valores absurdos e a API estourar o timeout)
const int MAX_PASSOS = 2000;

WebServer server(80);

// ==========================================
// CONFIGURACAO DOS PINOS (A4988)
// ==========================================
// ATENCAO: GPIO 12 e um pino de "strapping" do ESP32. Se estiver em nivel alto
// durante o boot, a placa pode nao iniciar. Se isso acontecer, mude M1_STEP
// para outro pino livre (ex.: 13) e refaca a ligacao.
const int M1_STEP = 13;
const int M1_DIR  = 14;
const int M2_STEP = 27;
const int M2_DIR  = 26;
const int M3_STEP = 25;
const int M3_DIR  = 33;

void handleGirarMotor();
void handleStatus();
void handleTeste(); 
void girarNema(int pinoStep, int pinoDir, int passos);
bool autorizado();

void conectarWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);

#ifdef USAR_IP_FIXO
  IPAddress ip(IP_FIXO), gateway(IP_GATEWAY), mascara(IP_MASCARA), dns(IP_DNS);
  WiFi.config(ip, gateway, mascara, dns);
#endif

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Conectando ao Wi-Fi");

  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (millis() - inicio > 30000) {
      Serial.println("\nNao conectou em 30s, reiniciando...");
      ESP.restart();
    }
  }
  Serial.println("\nWi-Fi conectado!");
  Serial.print("IP do ESP32: ");
  Serial.println(WiFi.localIP());  // use este IP em ESP32_URL no Python
}
void handleNaoEncontrado() {
  const char* metodo = (server.method() == HTTP_GET)  ? "GET"  :
                       (server.method() == HTTP_POST) ? "POST" : "OUTRO";
  Serial.printf("404: %s %s\n", metodo, server.uri().c_str());
  server.send(404, "text/plain", "Rota nao encontrada");
}

void setup() {
  Serial.begin(115200);

  pinMode(M1_STEP, OUTPUT); pinMode(M1_DIR, OUTPUT);
  pinMode(M2_STEP, OUTPUT); pinMode(M2_DIR, OUTPUT);
  pinMode(M3_STEP, OUTPUT); pinMode(M3_DIR, OUTPUT);

  conectarWifi();

  if (MDNS.begin(HOSTNAME)) {
    Serial.println("mDNS ativo: http://" HOSTNAME ".local");
  }

  // Precisamos ler o cabecalho X-Token
  const char* cabecalhos[] = {"X-Token"};
  server.collectHeaders(cabecalhos, 1);

  server.on("/teste", HTTP_GET, handleTeste);
  server.on("/girar_motor", HTTP_POST, handleGirarMotor);
  server.on("/status", HTTP_GET, handleStatus);
  server.onNotFound(handleNaoEncontrado);
  server.begin();
  Serial.println("Servidor HTTP ativo.");
}

void loop() {
  server.handleClient();

  // Se o Wi-Fi cair, tenta reconectar a cada 10 s
  static unsigned long ultimaChecagem = 0;
  if (millis() - ultimaChecagem > 10000) {
    ultimaChecagem = millis();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("Wi-Fi caiu, reconectando...");
      WiFi.reconnect();
    }
  }
}



// ==========================================
// CONTROLE DO A4988
// ==========================================
void girarNema(int pinoStep, int pinoDir, int passos) {
  digitalWrite(pinoDir, HIGH);  // sentido do giro

  for (int i = 0; i < passos; i++) {
    digitalWrite(pinoStep, HIGH);
    delayMicroseconds(1000);    // menor = mais rapido
    digitalWrite(pinoStep, LOW);
    delayMicroseconds(1000);
  }
}

// Se API_TOKEN estiver vazio, nao exige token
bool autorizado() {
  if (strlen(API_TOKEN) == 0) return true;
  return server.header("X-Token") == API_TOKEN;
}

// GET /status  -> teste rapido pelo navegador
void handleStatus() {
  JsonDocument doc;
  doc["status"] = "online";
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  String resposta;
  serializeJson(doc, resposta);
  server.send(200, "application/json", resposta);
}

void handleTeste() {
  
  if (strlen(API_TOKEN) > 0 && server.arg("token") != API_TOKEN) {
    server.send(401, "text/plain", "Nao autorizado");
    return;
  }
  int motor = server.arg("motor").toInt();
  int passos = server.arg("passos").toInt();
  if (passos < 1 || passos > MAX_PASSOS) {
    server.send(400, "text/plain", "Passos fora do limite");
    return;
  }
  Serial.printf("Teste: motor %d, %d passos\n", motor, passos);
  if (motor == 1)      girarNema(M1_STEP, M1_DIR, passos);
  else if (motor == 2) girarNema(M2_STEP, M2_DIR, passos);
  else if (motor == 3) girarNema(M3_STEP, M3_DIR, passos);
  else { server.send(400, "text/plain", "Motor invalido"); return; }
  server.send(200, "text/plain", "ok");
}

// POST /girar_motor   corpo: {"motor": 1, "passos": 200}
void handleGirarMotor() {
  if (!autorizado()) {
    server.send(401, "application/json", "{\"status\":\"erro\",\"msg\":\"Nao autorizado\"}");
    return;
  }

  if (!server.hasArg("plain")) {
    server.send(400, "application/json", "{\"status\":\"erro\",\"msg\":\"Dados vazios\"}");
    return;
  }

  JsonDocument doc;
  DeserializationError erro = deserializeJson(doc, server.arg("plain"));
  if (erro || !doc["motor"].is<int>() || !doc["passos"].is<int>()) {
    server.send(400, "application/json", "{\"status\":\"erro\",\"msg\":\"JSON invalido\"}");
    return;
  }

  int motor = doc["motor"];
  int passos = doc["passos"];

  if (passos < 1 || passos > MAX_PASSOS) {
    server.send(400, "application/json", "{\"status\":\"erro\",\"msg\":\"Passos fora do limite\"}");
    return;
  }

  Serial.println("Acionando motor " + String(motor) + " por " + String(passos) + " passos.");

  if (motor == 1)      girarNema(M1_STEP, M1_DIR, passos);
  else if (motor == 2) girarNema(M2_STEP, M2_DIR, passos);
  else if (motor == 3) girarNema(M3_STEP, M3_DIR, passos);
  else {
    server.send(400, "application/json", "{\"status\":\"erro\",\"msg\":\"Motor invalido\"}");
    return;
  }

  server.send(200, "application/json", "{\"status\":\"sucesso\"}");
}
