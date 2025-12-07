#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_HMC5883_U.h>
#include "grid_locator.h"

// Definição do LED interno para ESP32
#define LED_BUILTIN 2

// ========== PINOS DO L298N ==========
#define MOTOR_IN1 25    // Pino IN1 do L298N
#define MOTOR_IN2 26    // Pino IN2 do L298N  
#define MOTOR_IN3 27    // Pino IN3 do L298N (se usar 2 motores)
#define MOTOR_IN4 14    // Pino IN4 do L298N (se usar 2 motores)
#define MOTOR_ENA 32    // Pino ENA (controle PWM velocidade)
#define MOTOR_ENB 33    // Pino ENB (controle PWM velocidade)

// ========== PINOS I2C DO MAGNETÔMETRO ==========
#define I2C_SDA 21      // Pino SDA do I2C
#define I2C_SCL 22      // Pino SCL do I2C

// Servidor web na porta 80
WebServer server(80);

// ========== COORDENADAS DA ESTAÇÃO ==========
// IMPORTANTE: Ajuste estas coordenadas para sua localização real!
//-26.725342, -48.687973
const double MINHA_LATITUDE = -26.725342;   // Latitude da estação GG59pg
const double MINHA_LONGITUDE = -48.687973;  // Longitude da estação GG59pg 
const String MEU_GRID = "GG59pg";         // Seu Grid Locator atual

// ========== VARIÁVEIS DE ESTADO ==========
bool ledState = false;
unsigned long startTime = 0;

// Variáveis do motor
enum MotorState {
    MOTOR_PARADO,
    MOTOR_HORARIO,
    MOTOR_ANTI_HORARIO
};
MotorState motorState = MOTOR_PARADO;
int motorSpeed = 200; // Velocidade PWM (0-255)

// Variáveis para movimento automático
bool modoAutomatico = false;
double azimutAlvo = 0.0;
unsigned long tempoInicioMovimento = 0;
const unsigned long TIMEOUT_MOVIMENTO = 30000; // 30 segundos máximo de movimento
const double TOLERANCIA_AZIMUTE = 5.0; // Tolerância de ±5 graus

// Variáveis para ajuste fino (+1/-1)
unsigned long tempoAjusteFino = 0;
const unsigned long DURACAO_AJUSTE_FINO = 1000; // 1 segundo

// Array para grids favoritos (máximo 10)
String gridsFavoritos[10];
int numGridsFavoritos = 0;

// Variáveis do magnetômetro
Adafruit_HMC5883_Unified compass = Adafruit_HMC5883_Unified(12345);
float azimuth = 0.0;        // Azimute em graus (0-360)
String direction = "N/A";   // Direção cardeal (N, S, E, W, NE, etc)
bool compassReady = false;

// Configurações do WiFi - ALTERE AQUI SUAS CREDENCIAIS
const char* ssid = "MEUWIFI";         // Nome da sua rede WiFi
const char* password = "12345678";    // Senha da sua rede WiFi

// Função para conectar ao WiFi
void conectarWiFi() {
    Serial.println("Conectando ao WiFi...");
    WiFi.begin(ssid, password);
    
    // Aguarda conexão
    int tentativas = 0;
    while (WiFi.status() != WL_CONNECTED && tentativas < 20) {
        delay(500);
        Serial.print(".");
        tentativas++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("");
        Serial.println("WiFi conectado com sucesso!");
        Serial.print("Endereço IP: ");
        Serial.println(WiFi.localIP());
        Serial.print("Nome da rede: ");
        Serial.println(WiFi.SSID());
        Serial.print("Força do sinal: ");
        Serial.print(WiFi.RSSI());
        Serial.println(" dBm");
    } else {
        Serial.println("");
        Serial.println("Falha na conexão WiFi!");
        Serial.println("Verifique suas credenciais e tente novamente.");
    }
}

// Função para verificar status da conexão
void verificarConexao() {
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("✅ WiFi ainda conectado");
        Serial.print("IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("❌ WiFi desconectado! Tentando reconectar...");
        conectarWiFi();
    }
}

// ========== FUNÇÕES DO MOTOR L298N ==========

// Parar motor
void pararMotor() {
    digitalWrite(MOTOR_IN1, LOW);
    digitalWrite(MOTOR_IN2, LOW);
    digitalWrite(MOTOR_IN3, LOW);
    digitalWrite(MOTOR_IN4, LOW);
    analogWrite(MOTOR_ENA, 0);
    analogWrite(MOTOR_ENB, 0);
    
    motorState = MOTOR_PARADO;
    Serial.println("🛑 Motor PARADO");
}

// Inicializar pinos do motor
void initMotor() {
    pinMode(MOTOR_IN1, OUTPUT);
    pinMode(MOTOR_IN2, OUTPUT);
    pinMode(MOTOR_IN3, OUTPUT);
    pinMode(MOTOR_IN4, OUTPUT);
    pinMode(MOTOR_ENA, OUTPUT);
    pinMode(MOTOR_ENB, OUTPUT);
    
    // Parar motor no início
    pararMotor();
    
    Serial.println("Motor L298N inicializado");
}

// Girar motor sentido horário
void girarHorario() {
    digitalWrite(MOTOR_IN1, HIGH);
    digitalWrite(MOTOR_IN2, LOW);
    digitalWrite(MOTOR_IN3, HIGH);
    digitalWrite(MOTOR_IN4, LOW);
    analogWrite(MOTOR_ENA, motorSpeed);
    analogWrite(MOTOR_ENB, motorSpeed);
    
    motorState = MOTOR_HORARIO;
    Serial.println("🔄 Motor girando HORÁRIO - Velocidade: " + String(motorSpeed));
}

// Girar motor sentido anti-horário
void girarAntiHorario() {
    digitalWrite(MOTOR_IN1, LOW);
    digitalWrite(MOTOR_IN2, HIGH);
    digitalWrite(MOTOR_IN3, LOW);
    digitalWrite(MOTOR_IN4, HIGH);
    analogWrite(MOTOR_ENA, motorSpeed);
    analogWrite(MOTOR_ENB, motorSpeed);
    
    motorState = MOTOR_ANTI_HORARIO;
    Serial.println("🔄 Motor girando ANTI-HORÁRIO - Velocidade: " + String(motorSpeed));
}

// Ajustar velocidade do motor (0-255)
void setMotorSpeed(int speed) {
    motorSpeed = constrain(speed, 0, 255);
    if (motorState != MOTOR_PARADO) {
        analogWrite(MOTOR_ENA, motorSpeed);
        analogWrite(MOTOR_ENB, motorSpeed);
    }
    Serial.println("⚡ Velocidade do motor: " + String(motorSpeed));
}

// Ajuste fino - movimento de 1 segundo
void ajusteFinoHorario() {
    Serial.println("🔧 Ajuste fino horário iniciado");
    girarHorario();
    tempoAjusteFino = millis();
}

void ajusteFinoAntiHorario() {
    Serial.println("🔧 Ajuste fino anti-horário iniciado");
    girarAntiHorario();
    tempoAjusteFino = millis();
}

// Mover automaticamente para um azimute específico
void moverParaAzimute(double azimute) {
    azimutAlvo = azimute;
    modoAutomatico = true;
    tempoInicioMovimento = millis();
    
    Serial.println("🎯 Movimento automático iniciado para azimute: " + String(azimute, 1) + "°");
    
    // Calcular direção de movimento baseado na diferença
    double diferencaAzimute = azimute - azimuth;
    
    // Normalizar diferença para -180 a +180
    while (diferencaAzimute > 180) diferencaAzimute -= 360;
    while (diferencaAzimute < -180) diferencaAzimute += 360;
    
    Serial.println("📐 Diferença de azimute: " + String(diferencaAzimute, 1) + "°");
    
    if (abs(diferencaAzimute) <= TOLERANCIA_AZIMUTE) {
        Serial.println("✅ Antena já está na posição correta!");
        modoAutomatico = false;
        pararMotor();
        return;
    }
    
    // Determinar direção de rotação
    if (diferencaAzimute > 0) {
        Serial.println("➡️ Girando no sentido horário");
        girarHorario();
    } else {
        Serial.println("⬅️ Girando no sentido anti-horário");
        girarAntiHorario();
    }
}

// ========== FUNÇÕES DE GRIDS FAVORITOS ==========

// Adicionar grid aos favoritos
bool adicionarGridFavorito(String grid) {
    if (numGridsFavoritos >= 10) {
        Serial.println("❌ Lista de favoritos está cheia (máximo 10)");
        return false;
    }
    
    // Verificar se já existe
    for (int i = 0; i < numGridsFavoritos; i++) {
        if (gridsFavoritos[i] == grid) {
            Serial.println("ℹ️ Grid " + grid + " já está nos favoritos");
            return false;
        }
    }
    
    gridsFavoritos[numGridsFavoritos] = grid;
    numGridsFavoritos++;
    Serial.println("⭐ Grid " + grid + " adicionado aos favoritos (" + String(numGridsFavoritos) + "/10)");
    return true;
}

// Remover grid dos favoritos
bool removerGridFavorito(String grid) {
    for (int i = 0; i < numGridsFavoritos; i++) {
        if (gridsFavoritos[i] == grid) {
            // Deslocar elementos
            for (int j = i; j < numGridsFavoritos - 1; j++) {
                gridsFavoritos[j] = gridsFavoritos[j + 1];
            }
            numGridsFavoritos--;
            Serial.println("🗑️ Grid " + grid + " removido dos favoritos");
            return true;
        }
    }
    return false;
}

// Obter lista de grids favoritos em JSON
String getGridsFavoritosJSON() {
    String json = "[";
    for (int i = 0; i < numGridsFavoritos; i++) {
        if (i > 0) json += ",";
        json += "\"" + gridsFavoritos[i] + "\"";
    }
    json += "]";
    return json;
}

// ========== FUNÇÕES DO MAGNETÔMETRO ==========

// Inicializar magnetômetro
void initCompass() {
    Wire.begin(I2C_SDA, I2C_SCL);
    
    if (compass.begin()) {
        compassReady = true;
        Serial.println("🧭 Magnetômetro inicializado com sucesso");
        
        // Exibir informações do sensor
        sensor_t sensor;
        compass.getSensor(&sensor);
        Serial.println("------------------------------------");
        Serial.print("Sensor:       "); Serial.println(sensor.name);
        Serial.print("Driver Ver:   "); Serial.println(sensor.version);
        Serial.print("Unique ID:    "); Serial.println(sensor.sensor_id);
        Serial.print("Max Value:    "); Serial.print(sensor.max_value); Serial.println(" uT");
        Serial.print("Min Value:    "); Serial.print(sensor.min_value); Serial.println(" uT");
        Serial.print("Resolution:   "); Serial.print(sensor.resolution); Serial.println(" uT");
        Serial.println("------------------------------------");
    } else {
        compassReady = false;
        Serial.println("❌ Erro ao inicializar magnetômetro HMC5883");
        Serial.println("Verifique a conexão I2C (SDA=21, SCL=22)");
    }
}

// Ler dados do magnetômetro
void readCompass() {
    if (!compassReady) return;
    
    sensors_event_t event;
    compass.getEvent(&event);
    
    // Calcular o azimute em graus
    azimuth = atan2(event.magnetic.y, event.magnetic.x) * 180.0 / PI;
    
    // Normalizar para 0-360 graus
    if (azimuth < 0) {
        azimuth += 360;
    }
    
    // Determinar direção cardeal
    if (azimuth >= 337.5 || azimuth < 22.5) direction = "Norte";
    else if (azimuth >= 22.5 && azimuth < 67.5) direction = "Nordeste";
    else if (azimuth >= 67.5 && azimuth < 112.5) direction = "Leste";
    else if (azimuth >= 112.5 && azimuth < 157.5) direction = "Sudeste";
    else if (azimuth >= 157.5 && azimuth < 202.5) direction = "Sul";
    else if (azimuth >= 202.5 && azimuth < 247.5) direction = "Sudoeste";
    else if (azimuth >= 247.5 && azimuth < 292.5) direction = "Oeste";
    else if (azimuth >= 292.5 && azimuth < 337.5) direction = "Noroeste";
}

// ========== SERVIDOR WEB ==========

// Página principal HTML
void handleRoot() {
    String html = R"(
<!DOCTYPE html>
<html>
<head>
    <meta charset='UTF-8'>
    <meta name='viewport' content='width=device-width, initial-scale=1.0'>
    <title>ESP32 Web Server</title>
    <style>
        body { font-family: Arial, sans-serif; margin: 40px; background: linear-gradient(135deg, #1a1a2e 0%, #16213e 50%, #0f3460 100%); color: #e1e5e9; min-height: 100vh; }
        .container { max-width: 800px; margin: 0 auto; background: rgba(30, 30, 50, 0.95); padding: 30px; border-radius: 15px; box-shadow: 0 10px 30px rgba(0,0,0,0.5); border: 1px solid #3a3a5c; }
        h1 { color: #ffffff; text-align: center; text-shadow: 0 2px 4px rgba(0,0,0,0.5); }
        .card { background: #2a2a3e; padding: 20px; margin: 20px 0; border-radius: 10px; border-left: 4px solid #4a9eff; box-shadow: 0 2px 10px rgba(0,0,0,0.3); }
        .btn { background: linear-gradient(135deg, #4a9eff 0%, #2d4a87 100%); color: white; padding: 10px 20px; border: none; border-radius: 8px; cursor: pointer; margin: 5px; text-decoration: none; display: inline-block; transition: all 0.3s ease; font-weight: bold; }
        .btn:hover { background: linear-gradient(135deg, #5aa7ff 0%, #3d5a97 100%); transform: translateY(-2px); box-shadow: 0 4px 15px rgba(74, 158, 255, 0.3); }
        .btn-danger { background: linear-gradient(135deg, #ff4757 0%, #c44569 100%); }
        .btn-danger:hover { background: linear-gradient(135deg, #ff5867 0%, #d45579 100%); box-shadow: 0 4px 15px rgba(255, 71, 87, 0.3); }
        .btn-success { background: linear-gradient(135deg, #5cb85c 0%, #4cae4c 100%); }
        .btn-success:hover { background: linear-gradient(135deg, #6cc76c 0%, #5cbe5c 100%); box-shadow: 0 4px 15px rgba(92, 184, 92, 0.3); }
        .status { padding: 15px; border-radius: 8px; margin: 10px 0; font-weight: bold; }
        .status.connected { background: #1e3a3a; color: #4ade80; border: 1px solid #16a34a; }
        .info-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(200px, 1fr)); gap: 15px; margin: 20px 0; }
        .info-grid div { padding: 12px; background: #3a3a5c; border-radius: 6px; border: 1px solid #4a4a6a; color: #e1e5e9; }
        .progress { width: 100%; height: 20px; background: #3a3a5c; border-radius: 10px; overflow: hidden; }
        .progress-bar { height: 100%; background: linear-gradient(45deg, #4a9eff, #5cb85c); transition: width 0.3s; }
        
        /* Estilos da Bússola */
        .compass-container { display: flex; align-items: center; justify-content: center; flex-wrap: wrap; gap: 30px; margin: 20px 0; }
        .compass { width: 200px; height: 200px; border-radius: 50%; background: radial-gradient(circle, #3a3a5c 60%, #2a2a3e 100%); 
                   border: 4px solid #4a9eff; position: relative; margin: 0 auto; box-shadow: 0 6px 20px rgba(0,0,0,0.5); }
        .compass-face { width: 100%; height: 100%; border-radius: 50%; position: relative; }
        
        /* Marcações da bússola */
        .compass-mark { position: absolute; width: 2px; height: 15px; background: #ffffff; 
                       left: 50%; top: 5px; margin-left: -1px; transform-origin: 50% 95px; }
        .compass-mark.major { width: 3px; height: 25px; background: #4a9eff; margin-left: -1.5px; transform-origin: 50% 85px; }
        .compass-mark:nth-child(1) { transform: rotate(0deg); }
        .compass-mark:nth-child(2) { transform: rotate(30deg); }
        .compass-mark:nth-child(3) { transform: rotate(60deg); }
        .compass-mark:nth-child(4) { transform: rotate(90deg); }
        .compass-mark:nth-child(5) { transform: rotate(120deg); }
        .compass-mark:nth-child(6) { transform: rotate(150deg); }
        .compass-mark:nth-child(7) { transform: rotate(180deg); }
        .compass-mark:nth-child(8) { transform: rotate(210deg); }
        .compass-mark:nth-child(9) { transform: rotate(240deg); }
        .compass-mark:nth-child(10) { transform: rotate(270deg); }
        .compass-mark:nth-child(11) { transform: rotate(300deg); }
        .compass-mark:nth-child(12) { transform: rotate(330deg); }
        
        /* Ponteiro da antena */
        .compass-needle { position: absolute; top: 50%; left: 50%; width: 4px; height: 80px; margin-left: -2px; margin-top: -40px;
                         background: linear-gradient(to bottom, #ff4757 0%, #ff4757 50%, #ffffff 50%, #ffffff 100%);
                         border-radius: 2px; transform-origin: 50% 50%; transition: transform 0.5s ease; z-index: 10;
                         box-shadow: 0 2px 8px rgba(0,0,0,0.6); }
        
        /* Centro da bússola */
        .compass-center { position: absolute; top: 50%; left: 50%; width: 12px; height: 12px; margin-left: -6px; margin-top: -6px;
                         background: #1a1a2e; border: 2px solid #4a9eff; border-radius: 50%; z-index: 20; }
        
        /* Labels das direções */
        .compass-label { position: absolute; font-weight: bold; font-size: 14px; color: #ffffff; 
                        display: flex; align-items: center; justify-content: center; text-shadow: 0 1px 2px rgba(0,0,0,0.5); }
        .compass-label.n { top: 8px; left: 50%; transform: translateX(-50%); color: #ff4757; font-size: 16px; }
        .compass-label.s { bottom: 8px; left: 50%; transform: translateX(-50%); }
        .compass-label.e { right: 8px; top: 50%; transform: translateY(-50%); }
        .compass-label.w { left: 8px; top: 50%; transform: translateY(-50%); }
        
        /* Informações ao lado da bússola */
        .compass-info { min-width: 200px; }
        .degree-display { font-size: 36px; font-weight: bold; color: #4a9eff; text-align: center; margin-bottom: 10px; text-shadow: 0 2px 4px rgba(0,0,0,0.3); }
        .direction-display { font-size: 20px; font-weight: bold; color: #5cb85c; text-align: center; margin-bottom: 15px; }
    </style>
</head>
<body>
    <div class='container'>
        <h1>📡 PU5GDY - GG59pg<br>ESP32 Rotor Controller</h1>
        
        <div class='status connected'>
            ✅ WiFi Conectado: )" + WiFi.SSID() + R"( | 🧭 Magnetômetro: )" + String(compassReady ? "OK" : "ERRO") + R"(
        </div>
        
        <div class='card'>
            <h3 style='color: #ffffff;'>🧭 Posição da Antena</h3>
            <div class='compass-container'>
                <div class='compass'>
                    <div class='compass-face'>
                        <!-- Marcações da bússola -->
                        <div class='compass-mark major'></div>
                        <div class='compass-mark'></div>
                        <div class='compass-mark'></div>
                        <div class='compass-mark major'></div>
                        <div class='compass-mark'></div>
                        <div class='compass-mark'></div>
                        <div class='compass-mark major'></div>
                        <div class='compass-mark'></div>
                        <div class='compass-mark'></div>
                        <div class='compass-mark major'></div>
                        <div class='compass-mark'></div>
                        <div class='compass-mark'></div>
                        
                        <!-- Ponteiro da antena -->
                        <div class='compass-needle' id='compassNeedle' style='transform: rotate()" + String(azimuth) + R"(deg);'></div>
                        
                        <!-- Centro da bússola -->
                        <div class='compass-center'></div>
                        
                        <!-- Labels das direções -->
                        <div class='compass-label n'>N</div>
                        <div class='compass-label s'>S</div>
                        <div class='compass-label e'>E</div>
                        <div class='compass-label w'>W</div>
                    </div>
                </div>
                
                <div class='compass-info'>
                    <div class='degree-display' id='degreeDisplay'>)" + String(azimuth, 1) + R"(°</div>
                    <div class='direction-display' id='directionDisplay'>)" + direction + R"(</div>
                    <div style='font-size: 12px; color: #b8bcc2; text-align: center; margin-bottom: 15px;'>
                        Atualizado em tempo real
                    </div>
                    <div style='font-size: 13px; background: #3a3a5c; padding: 10px; border-radius: 5px; border-left: 3px solid #4a9eff; color: #e1e5e9;'>
                        <strong>Calibração:</strong><br>
                        • N (Norte): 0°<br>
                        • E (Leste): 90°<br>
                        • S (Sul): 180°<br>
                        • W (Oeste): 270°
                    </div>
                </div>
            </div>
        </div>
        
        <div class='card'>
            <h3 style='color: #ffffff;'>🔄 Controle do Rotor</h3>
            <div style='text-align: center; margin: 20px 0;'>

                <div style='margin-top: 20px;'>
                    <h4 style='color: #007bff; margin-bottom: 15px;'>📍 Apontar para Grid Locator</h4>
                    <div style='margin-bottom: 15px;'>
                        <label><strong>Grid Locator de Destino:</strong></label><br>
                        <input type='text' id='gridInput' placeholder='Ex: FN20qi, GG59pg' 
                               style='padding: 8px; font-size: 16px; width: 150px; text-align: center; 
                                      text-transform: uppercase; border: 2px solid #4a4a6a; border-radius: 5px; margin: 10px;
                                      background: #3a3a5c; color: #ffffff;'>
                        <button onclick='apontarParaGrid()' class='btn' style='background: #28a745; margin-left: 10px;'>
                            🎯 Apontar Antena
                        </button>
                    </div>
                    <div style='font-size: 12px; color: #b8bcc2; text-align: center;'>
                        <strong>Seu Grid:</strong> GG59pg (exemplo)<br>
                        Insira o Grid Locator de destino no formato: AA00aa
                    </div>
                </div>
                
                <hr style='margin: 25px 0; border: 1px solid #4a4a6a;'>
                
                <div style='margin: 20px 0;'>
                    <h4 style='color: #4a9eff; margin-bottom: 15px;'>⭐ Grids Favoritos</h4>
                    <div id='gridsFavoritos' style='margin-bottom: 15px; min-height: 20px;'>
                        <span style='color: #b8bcc2; font-size: 12px;'>Carregando favoritos...</span>
                    </div>
                    <div style='text-align: center;'>
                        <button onclick='carregarFavoritos()' class='btn' style='background: #6c757d; margin: 3px; font-size: 12px;'>
                            🔄 Atualizar Lista
                        </button>
                    </div>
                </div>
                
                <hr style='margin: 25px 0; border: 1px solid #4a4a6a;'>
                
                <div style='margin-bottom: 15px;'>
                    <strong>Status:</strong> <span style='color: )" + String(motorState == MOTOR_HORARIO ? "#007bff" : motorState == MOTOR_ANTI_HORARIO ? "#ffc107" : "#28a745") + R"(;'>
                        )" + String(motorState == MOTOR_PARADO ? "PARADO" : motorState == MOTOR_HORARIO ? "GIRANDO HORÁRIO" : "GIRANDO ANTI-HORÁRIO") + R"(
                    </span>
                </div>
                <div style='margin-bottom: 15px;'>
                    <div style='margin-bottom: 10px;'>
                        <a href='/motor/horario' class='btn' style='background: #007bff; margin: 3px;'>⮕ Girar Horário</a>
                        <a href='/motor/parar' class='btn btn-danger' style='margin: 3px;'>⏹️ PARAR</a>
                        <a href='/motor/antihorario' class='btn' style='background: #ffc107; margin: 3px;'>⬅ Girar Anti-Horário</a>
                    </div>
                    <div style='margin-top: 10px;'>
                        <button onclick='ajusteFinoHorario()' class='btn' style='background: #17a2b8; margin: 3px; font-size: 14px;'>+1s ➡️</button>
                        <span style='color: #b8bcc2; font-size: 12px; margin: 0 10px;'>Ajuste Fino</span>
                        <button onclick='ajusteFinoAntiHorario()' class='btn' style='background: #17a2b8; margin: 3px; font-size: 14px;'>⬅️ +1s</button>
                    </div>
                </div>
                <div>
                    <label><strong>Velocidade:</strong></label>
                    <input type='range' id='speedSlider' min='50' max='255' value=')" + String(motorSpeed) + R"(' 
                           onchange='changeSpeed(this.value)' style='width: 200px; margin: 10px;'>
                    <span id='speedValue'>)" + String(motorSpeed) + R"(</span>/255
                </div>

            </div>
        </div>
        
        <div class='card'>
            <h3 style='color: #ffffff;'>📡 Informações da Rede</h3>
            <div class='info-grid'>
                <div><strong>IP:</strong> )" + WiFi.localIP().toString() + R"(</div>
                <div><strong>Gateway:</strong> )" + WiFi.gatewayIP().toString() + R"(</div>
                <div><strong>DNS:</strong> )" + WiFi.dnsIP().toString() + R"(</div>
                <div><strong>RSSI:</strong> )" + String(WiFi.RSSI()) + R"( dBm</div>
                <div><strong>MAC WiFi:</strong> )" + WiFi.macAddress() + R"(</div>
                <div><strong>Canal:</strong> )" + String(WiFi.channel()) + R"(</div>
            </div>
        </div>
        
        <div class='card'>
            <h3 style='color: #ffffff;'>🖥️ Informações do Sistema</h3>
            <div class='info-grid'>
                <div><strong>Chip:</strong> )" + String(ESP.getChipModel()) + R"(</div>
                <div><strong>Cores CPU:</strong> )" + String(ESP.getChipCores()) + R"(</div>
                <div><strong>Freq. CPU:</strong> )" + String(ESP.getCpuFreqMHz()) + R"( MHz</div>
                <div><strong>Revisão:</strong> )" + String(ESP.getChipRevision()) + R"(</div>
                <div><strong>SDK:</strong> )" + String(ESP.getSdkVersion()) + R"(</div>
                <div><strong>Flash:</strong> )" + String(ESP.getFlashChipSize() / 1024 / 1024) + R"( MB</div>
            </div>
        </div>
        
        <div class='card'>
            <h3 style='color: #ffffff;'>💾 Informações de Memória</h3>
            <div style='margin-bottom: 15px;'>
                <strong>Uso de RAM:</strong> )" + String((ESP.getHeapSize() - ESP.getFreeHeap()) / 1024) + R"( KB / )" + String(ESP.getHeapSize() / 1024) + R"( KB
                <div class='progress'>
                    <div class='progress-bar' style='width: )" + String((float)(ESP.getHeapSize() - ESP.getFreeHeap()) / ESP.getHeapSize() * 100) + R"(%;'></div>
                </div>
                <small>)" + String((float)(ESP.getHeapSize() - ESP.getFreeHeap()) / ESP.getHeapSize() * 100, 1) + R"(% usado</small>
            </div>
            <div class='info-grid'>
                <div><strong>RAM Livre:</strong> )" + String(ESP.getFreeHeap() / 1024) + R"( KB</div>
                <div><strong>RAM Total:</strong> )" + String(ESP.getHeapSize() / 1024) + R"( KB</div>
                <div><strong>Menor RAM:</strong> )" + String(ESP.getMinFreeHeap() / 1024) + R"( KB</div>
                <div><strong>Max Alloc:</strong> )" + String(ESP.getMaxAllocHeap() / 1024) + R"( KB</div>
                <div><strong>PSRAM:</strong> )" + String(ESP.getPsramSize() > 0 ? String(ESP.getFreePsram() / 1024) + " KB" : "N/A") + R"(</div>
                <div><strong>Flash Livre:</strong> )" + String(ESP.getFreeSketchSpace() / 1024) + R"( KB</div>
            </div>
        </div>
        
        <div class='card'>
            <h3>⏰ Tempo de Funcionamento</h3>
            <div class='info-grid'>
                <div><strong>Uptime:</strong> )" + String((millis() / 1000 / 86400)) + R"(d )" + String(((millis() / 1000) % 86400) / 3600) + R"(h )" + String(((millis() / 1000) % 3600) / 60) + R"(m )" + String((millis() / 1000) % 60) + R"(s</div>
                <div><strong>Millis:</strong> )" + String(millis()) + R"( ms</div>
                <div><strong>Ciclos CPU:</strong> )" + String(ESP.getCycleCount()) + R"(</div>
                <div><strong>Flash Speed:</strong> )" + String(ESP.getFlashChipSpeed() / 1000000) + R"( MHz</div>
                <div><strong>Sketch MD5:</strong> )" + String(ESP.getSketchMD5()) + R"(</div>
                <div><strong>Sketch Size:</strong> )" + String(ESP.getSketchSize() / 1024) + R"( KB</div>
            </div>
        </div>
        
        <div class='card'>
            <h3>💡 Controle do LED</h3>
            <p>LED está: <strong>)" + (ledState ? "LIGADO" : "DESLIGADO") + R"(</strong></p>
            <a href='/led/on' class='btn btn-success'>Ligar LED</a>
            <a href='/led/off' class='btn btn-danger'>Desligar LED</a>
            <a href='/led/toggle' class='btn'>Alternar LED</a>
        </div>
        
        <div class='card'>
            <h3>🔧 Ações do Sistema</h3>
            <a href='/info' class='btn'>Informações JSON</a>
            <a href='/reset' class='btn btn-danger'>Reiniciar ESP32</a>
            <a href='/' class='btn'>Atualizar Página</a>
        </div>
    </div>
    
    <script>
        // Função para alterar velocidade do motor
        function changeSpeed(speed) {
            document.getElementById('speedValue').innerHTML = speed;
            fetch('/motor/speed?speed=' + speed);
        }
        
        // Função para apontar antena para Grid Locator
        function apontarParaGrid() {
            const gridInput = document.getElementById('gridInput');
            const grid = gridInput.value.trim().toUpperCase();
            
            if (grid.length < 4 || grid.length > 8) {
                alert('❌ Formato inválido! Use formato: AA00aa (ex: FN20qi, GG59pg)');
                return;
            }
            
            console.log('Apontando para Grid:', grid);
            
            // Mostrar indicador de carregamento
            const originalText = 'Calculando azimute...';
            
            fetch('/grid/apontar?grid=' + encodeURIComponent(grid))
                .then(response => response.json())
                .then(data => {
                    console.log('Resposta do servidor:', data);
                    
                    if (data.success) {
                        // Sucesso - mostrar informações detalhadas
                        let message = '🎯 AZIMUTE CALCULADO COM SUCESSO!\\n\\n';
                        message += '📍 Grid Destino: ' + data.grid_destino + '\\n';
                        message += '🧭 Azimute: ' + data.azimute + '°\\n';
                        message += '🧭 Direção: ' + data.direcao + '\\n';
                        message += '📏 Distância: ' + data.distancia + ' km\\n\\n';
                        message += '⚙️ ' + data.motor_action;
                        
                        alert(message);
                        
                        // Limpar o campo de input após sucesso
                        gridInput.value = '';
                        
                        // Opcionalmente, atualizar a bússola para mostrar o azimute calculado
                        // (isso seria visual, o motor físico seria controlado pelo ESP32)
                        
                    } else {
                        // Erro no cálculo
                        alert('❌ ERRO: ' + data.status);
                    }
                })
                .catch(error => {
                    console.error('Erro de rede:', error);
                    alert('❌ Erro de comunicação com o ESP32');
                });
        }
        
        // Função para atualizar a bússola
        function updateCompass(azimuth, direction) {
            const needle = document.getElementById('compassNeedle');
            const degreeDisplay = document.getElementById('degreeDisplay');
            const directionDisplay = document.getElementById('directionDisplay');
            
            if (needle && degreeDisplay && directionDisplay) {
                // Animar o ponteiro da bússola
                needle.style.transform = 'rotate(' + azimuth + 'deg)';
                
                // Atualizar displays numericos
                degreeDisplay.innerHTML = azimuth.toFixed(1) + '°';
                directionDisplay.innerHTML = direction;
                
                // Adicionar efeito de pulsação quando a direção muda
                directionDisplay.style.animation = 'none';
                setTimeout(() => {
                    directionDisplay.style.animation = 'pulse 0.5s ease-in-out';
                }, 10);
            }
        }
        
        // Auto-refresh completo a cada 30 segundos
        setTimeout(function(){ location.reload(); }, 30000);
        
        // Atualizar posição da antena a cada 1 segundo via AJAX
        setInterval(function() {
            fetch('/info')
                .then(response => response.json())
                .then(data => {
                    updateCompass(data.azimuth, data.direction);
                })
                .catch(error => console.log('Erro ao atualizar posição:', error));
        }, 1000);
        
        // Funções de ajuste fino
        function ajusteFinoHorario() {
            fetch('/motor/ajuste/horario')
                .then(response => response.text())
                .then(data => {
                    console.log('Ajuste fino horário:', data);
                })
                .catch(error => console.error('Erro:', error));
        }
        
        function ajusteFinoAntiHorario() {
            fetch('/motor/ajuste/antihorario')
                .then(response => response.text())
                .then(data => {
                    console.log('Ajuste fino anti-horário:', data);
                })
                .catch(error => console.error('Erro:', error));
        }
        
        // Funções de favoritos
        function carregarFavoritos() {
            fetch('/favoritos/listar')
                .then(response => response.json())
                .then(data => {
                    const container = document.getElementById('gridsFavoritos');
                    if (data.length === 0) {
                        container.innerHTML = '<span style=\"color: #b8bcc2; font-size: 12px;\">Nenhum favorito salvo</span>';
                    } else {
                        let html = '';
                        data.forEach(grid => {
                            html += '<span style=\"margin: 3px; padding: 4px 8px; background: #4a4a6a; border-radius: 12px; font-size: 12px; color: #fff; display: inline-block;\">' + grid + ' ';
                            html += '<button onclick=\"apontarParaGrid2(\\'' + grid + '\\')\" style=\"background: #28a745; color: white; border: none; border-radius: 3px; padding: 1px 4px; font-size: 10px; cursor: pointer; margin-left: 3px;\">🎯</button>';
                            html += '<button onclick=\"removerFavorito(\\'' + grid + '\\')\" style=\"background: #dc3545; color: white; border: none; border-radius: 3px; padding: 1px 4px; font-size: 10px; cursor: pointer; margin-left: 2px;\">✖</button>';
                            html += '</span> ';
                        });
                        container.innerHTML = html;
                    }
                })
                .catch(error => {
                    console.error('Erro ao carregar favoritos:', error);
                    document.getElementById('gridsFavoritos').innerHTML = '<span style=\"color: #ff4757;\">Erro ao carregar favoritos</span>';
                });
        }
        
        function apontarParaGrid2(grid) {
            document.getElementById('gridInput').value = grid;
            apontarParaGrid();
        }
        
        function removerFavorito(grid) {
            if (confirm('Remover ' + grid + ' dos favoritos?')) {
                fetch('/favoritos/remover?grid=' + encodeURIComponent(grid))
                    .then(response => response.json())
                    .then(data => {
                        if (data.success) {
                            carregarFavoritos();
                        }
                    })
                    .catch(error => console.error('Erro:', error));
            }
        }
        
        // Carregar favoritos ao inicializar
        carregarFavoritos();
        
        // CSS para animação de pulsação
        const style = document.createElement('style');
        style.textContent = `
            @keyframes pulse {
                0% { transform: scale(1); }
                50% { transform: scale(1.05); }
                100% { transform: scale(1); }
            }
        `;
        document.head.appendChild(style);
    </script>
</body>
</html>
)";
    server.send(200, "text/html", html);
}

// Ligar LED
void handleLedOn() {
    ledState = true;
    digitalWrite(LED_BUILTIN, HIGH);
    Serial.println("LED ligado via web");
    server.sendHeader("Location", "/");
    server.send(302);
}

// Desligar LED
void handleLedOff() {
    ledState = false;
    digitalWrite(LED_BUILTIN, LOW);
    Serial.println("LED desligado via web");
    server.sendHeader("Location", "/");
    server.send(302);
}

// Alternar LED
void handleLedToggle() {
    ledState = !ledState;
    digitalWrite(LED_BUILTIN, ledState ? HIGH : LOW);
    Serial.println("LED alternado via web: " + String(ledState ? "ON" : "OFF"));
    server.sendHeader("Location", "/");
    server.send(302);
}

// Informações em JSON
void handleInfo() {
    String json = "{";
    // WiFi Info
    json += "\"wifi_ssid\":\"" + WiFi.SSID() + "\",";
    json += "\"wifi_ip\":\"" + WiFi.localIP().toString() + "\",";
    json += "\"wifi_gateway\":\"" + WiFi.gatewayIP().toString() + "\",";
    json += "\"wifi_dns\":\"" + WiFi.dnsIP().toString() + "\",";
    json += "\"wifi_rssi\":" + String(WiFi.RSSI()) + ",";
    json += "\"wifi_mac\":\"" + WiFi.macAddress() + "\",";
    json += "\"wifi_channel\":" + String(WiFi.channel()) + ",";
    
    // System Info
    json += "\"chip_model\":\"" + String(ESP.getChipModel()) + "\",";
    json += "\"chip_cores\":" + String(ESP.getChipCores()) + ",";
    json += "\"cpu_freq_mhz\":" + String(ESP.getCpuFreqMHz()) + ",";
    json += "\"chip_revision\":" + String(ESP.getChipRevision()) + ",";
    json += "\"sdk_version\":\"" + String(ESP.getSdkVersion()) + "\",";
    json += "\"flash_size_mb\":" + String(ESP.getFlashChipSize() / 1024 / 1024) + ",";
    json += "\"flash_speed_mhz\":" + String(ESP.getFlashChipSpeed() / 1000000) + ",";
    
    // Memory Info
    json += "\"free_heap_kb\":" + String(ESP.getFreeHeap() / 1024) + ",";
    json += "\"total_heap_kb\":" + String(ESP.getHeapSize() / 1024) + ",";
    json += "\"used_heap_kb\":" + String((ESP.getHeapSize() - ESP.getFreeHeap()) / 1024) + ",";
    json += "\"min_free_heap_kb\":" + String(ESP.getMinFreeHeap() / 1024) + ",";
    json += "\"max_alloc_heap_kb\":" + String(ESP.getMaxAllocHeap() / 1024) + ",";
    json += "\"psram_size_kb\":" + String(ESP.getPsramSize() / 1024) + ",";
    
    // Runtime Info
    json += "\"uptime_seconds\":" + String(millis() / 1000) + ",";
    json += "\"uptime_millis\":" + String(millis()) + ",";
    json += "\"cpu_cycles\":" + String(ESP.getCycleCount()) + ",";
    json += "\"sketch_size_kb\":" + String(ESP.getSketchSize() / 1024) + ",";
    json += "\"sketch_md5\":\"" + String(ESP.getSketchMD5()) + "\",";
    
    // Device Info
    json += "\"led_state\":" + String(ledState ? "true" : "false") + ",";
    json += "\"chip_id\":\"" + String((uint32_t)ESP.getEfuseMac(), HEX) + "\",";
    
    // Rotor Info
    json += "\"compass_ready\":" + String(compassReady ? "true" : "false") + ",";
    json += "\"azimuth\":" + String(azimuth, 2) + ",";
    json += "\"direction\":\"" + direction + "\",";
    json += "\"motor_state\":\"" + String(motorState == MOTOR_PARADO ? "STOPPED" : motorState == MOTOR_HORARIO ? "CW" : "CCW") + "\",";
    json += "\"motor_speed\":" + String(motorSpeed);
    json += "}";
    
    server.send(200, "application/json", json);
}

// Reiniciar ESP32
void handleReset() {
    String html = "<html><body><h1>Reiniciando ESP32...</h1><p>Aguarde alguns segundos e recarregue a página.</p></body></html>";
    server.send(200, "text/html", html);
    delay(1000);
    ESP.restart();
}

// ========== ROTAS DO CONTROLE DO MOTOR ==========

// Girar motor horário
void handleMotorHorario() {
    girarHorario();
    server.sendHeader("Location", "/");
    server.send(302);
}

// Girar motor anti-horário
void handleMotorAntiHorario() {
    girarAntiHorario();
    server.sendHeader("Location", "/");
    server.send(302);
}

// Parar motor
void handleMotorParar() {
    pararMotor();
    server.sendHeader("Location", "/");
    server.send(302);
}

// Ajustar velocidade do motor
void handleMotorSpeed() {
    if (server.hasArg("speed")) {
        int speed = server.arg("speed").toInt();
        setMotorSpeed(speed);
    }
    server.sendHeader("Location", "/");
    server.send(302);
}

// ========== FUNÇÃO GRID LOCATOR ==========

// Apontar antena para Grid Locator
void handleGridLocator() {
    String json = "{";
    
    if (server.hasArg("grid")) {
        String targetGrid = server.arg("grid");
        targetGrid.trim();
        
        Serial.println("📍 Solicitação para apontar para Grid: " + targetGrid);
        
        // Calcular azimute usando as novas funções
        ResultadoAzimute resultado = calcularAzimute(targetGrid);
        
        if (resultado.valido) {
            double azimute = resultado.azimute;
            double distancia = resultado.distancia;
            String direcao = azimutParaDirecao(azimute);
            
            // Log detalhado
            Serial.println("✅ Cálculo bem-sucedido:");
            Serial.println("   Grid Destino: " + targetGrid);
            Serial.println("   Azimute: " + String(azimute, 1) + "°");
            Serial.println("   Direção: " + direcao);
            Serial.println("   Distância: " + String(distancia, 1) + " km");
            
            // Resposta JSON com sucesso
            json += "\"success\":true,";
            json += "\"status\":\"Azimute calculado com sucesso\",";
            json += "\"grid_origem\":\"GG59pg\",";
            json += "\"grid_destino\":\"" + targetGrid + "\",";
            json += "\"azimute\":" + String(azimute, 1) + ",";
            json += "\"direcao\":\"" + direcao + "\",";
            json += "\"distancia\":" + String(distancia, 1) + ",";
            json += "\"motor_action\":\"Movendo antena automaticamente para " + String(azimute, 1) + "° (" + direcao + ")\"";
            
            // Mover motor automaticamente para o azimute calculado
            moverParaAzimute(azimute);
            
            // Adicionar aos favoritos automaticamente (opcional)
            adicionarGridFavorito(targetGrid);
            
        } else {
            // Erro no cálculo
            Serial.println("❌ Erro no cálculo: " + resultado.erro);
            
            json += "\"success\":false,";
            json += "\"status\":\"" + resultado.erro + "\",";
            json += "\"grid_destino\":\"" + targetGrid + "\"";
        }
    } else {
        // Nenhum grid fornecido
        Serial.println("❌ Nenhum Grid Locator fornecido");
        
        json += "\"success\":false,";
        json += "\"status\":\"Grid Locator não fornecido\",";
        json += "\"error\":\"Parâmetro 'grid' obrigatório\"";
    }
    
    json += "}";
    server.send(200, "application/json", json);
}

// Página não encontrada
void handleNotFound() {
    String html = "<html><body><h1>404 - Página não encontrada</h1>";
    html += "<p><a href='/'>Voltar para página principal</a></p></body></html>";
    server.send(404, "text/html", html);
}

// Configurar rotas do servidor
void setupServer() {
    server.on("/", handleRoot);
    server.on("/led/on", handleLedOn);
    server.on("/led/off", handleLedOff);
    server.on("/led/toggle", handleLedToggle);
    server.on("/info", handleInfo);
    server.on("/reset", handleReset);
    
    // Rotas do controle do motor
    server.on("/motor/horario", handleMotorHorario);
    server.on("/motor/antihorario", handleMotorAntiHorario);
    server.on("/motor/parar", handleMotorParar);
    server.on("/motor/speed", handleMotorSpeed);
    
    // Rotas de ajuste fino
    server.on("/motor/ajuste/horario", []() {
        ajusteFinoHorario();
        server.send(200, "text/plain", "Ajuste fino horário (+1s)");
    });
    server.on("/motor/ajuste/antihorario", []() {
        ajusteFinoAntiHorario();
        server.send(200, "text/plain", "Ajuste fino anti-horário (+1s)");
    });
    
    // Rota do Grid Locator
    server.on("/grid/apontar", handleGridLocator);
    
    // Rotas dos favoritos
    server.on("/favoritos/listar", []() {
        server.send(200, "application/json", getGridsFavoritosJSON());
    });
    server.on("/favoritos/adicionar", []() {
        if (server.hasArg("grid")) {
            String grid = server.arg("grid");
            bool sucesso = adicionarGridFavorito(grid);
            String json = "{\"success\":" + String(sucesso ? "true" : "false") + 
                         ",\"grid\":\"" + grid + "\",\"total\":" + String(numGridsFavoritos) + "}";
            server.send(200, "application/json", json);
        } else {
            server.send(400, "application/json", "{\"error\":\"Grid não fornecido\"}");
        }
    });
    server.on("/favoritos/remover", []() {
        if (server.hasArg("grid")) {
            String grid = server.arg("grid");
            bool sucesso = removerGridFavorito(grid);
            String json = "{\"success\":" + String(sucesso ? "true" : "false") + 
                         ",\"grid\":\"" + grid + "\",\"total\":" + String(numGridsFavoritos) + "}";
            server.send(200, "application/json", json);
        } else {
            server.send(400, "application/json", "{\"error\":\"Grid não fornecido\"}");
        }
    });
    
    server.onNotFound(handleNotFound);
    
    server.begin();
    Serial.println("🌐 Servidor web do rotor iniciado!");
    Serial.print("Acesse: http://");
    Serial.println(WiFi.localIP());
}

void setup() {
    // Inicializa comunicação serial
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("========================================");
    Serial.println("🚀 CONTROLADOR DE ROTOR - RADIOAMADOR 🚀");
    Serial.println("========================================");
    
    // Configura LED interno
    pinMode(LED_BUILTIN, OUTPUT);
    startTime = millis();
    
    // Inicializa motor L298N
    initMotor();
    
    // Inicializa magnetômetro
    initCompass();
    
    Serial.println("Iniciando configuração WiFi...");
    
    // Configura modo WiFi como estação (cliente)
    WiFi.mode(WIFI_STA);
    
    // Conecta ao WiFi
    conectarWiFi();
    
    // Se conectado, inicia servidor web
    if (WiFi.status() == WL_CONNECTED) {
        setupServer();
        Serial.println("✅ Sistema do rotor pronto!");
        Serial.println("📡 Aguardando comandos via web...");
    }
}

void loop() {
    // Processa requisições do servidor web
    server.handleClient();
    
    // Lê dados do magnetômetro a cada 500ms
    static unsigned long ultimaLeituraCompass = 0;
    if (millis() - ultimaLeituraCompass > 500) {
        readCompass();
        ultimaLeituraCompass = millis();
    }
    
    // Verifica conexão WiFi a cada 30 segundos
    static unsigned long ultimaVerificacao = 0;
    if (millis() - ultimaVerificacao > 30000) {
        verificarConexao();
        ultimaVerificacao = millis();
    }
    
    // Controle de movimento automático
    if (modoAutomatico) {
        double diferencaAzimute = azimutAlvo - azimuth;
        
        // Normalizar diferença
        while (diferencaAzimute > 180) diferencaAzimute -= 360;
        while (diferencaAzimute < -180) diferencaAzimute += 360;
        
        // Verificar se chegou na posição
        if (abs(diferencaAzimute) <= TOLERANCIA_AZIMUTE) {
            Serial.println("✅ Posição alvo atingida! Parando motor.");
            pararMotor();
            modoAutomatico = false;
        }
        // Verificar timeout
        else if (millis() - tempoInicioMovimento > TIMEOUT_MOVIMENTO) {
            Serial.println("⏰ Timeout do movimento automático. Parando motor.");
            pararMotor();
            modoAutomatico = false;
        }
    }
    
    // Controle de ajuste fino (parar após 1 segundo)
    if (tempoAjusteFino > 0 && millis() - tempoAjusteFino > DURACAO_AJUSTE_FINO) {
        Serial.println("🔧 Ajuste fino concluído");
        pararMotor();
        tempoAjusteFino = 0;
    }
    
    // Log da posição a cada 5 segundos (opcional)
    static unsigned long ultimoLog = 0;
    if (millis() - ultimoLog > 5000) {
        if (compassReady) {
            String modoStr = modoAutomatico ? " [AUTO→" + String(azimutAlvo, 1) + "°]" : "";
            Serial.printf("🧭 Posição: %.1f° (%s) | Motor: %s%s\n", 
                         azimuth, direction.c_str(),
                         motorState == MOTOR_PARADO ? "PARADO" : 
                         motorState == MOTOR_HORARIO ? "HORÁRIO" : "ANTI-HORÁRIO",
                         modoStr.c_str());
        }
        ultimoLog = millis();
    }
    
    delay(10); // Pequeno delay para não sobrecarregar
}
