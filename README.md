# 📡 ESP32 Rotor Controller - by PU5GDY
# Desenvolvido por Genilto Dallo - PU5GDY
# Com ajuda do Copilot no VSCode.
# 07/12/2025

Sistema completo de controle de rotor de antena para radioamador com interface web, cálculos de Grid Locator e controle automático de posicionamento.

![ESP32](https://img.shields.io/badge/ESP32-000000?style=for-the-badge&logo=espressif&logoColor=white)
![Arduino](https://img.shields.io/badge/Arduino-00979D?style=for-the-badge&logo=Arduino&logoColor=white)
![HTML5](https://img.shields.io/badge/HTML5-E34F26?style=for-the-badge&logo=html5&logoColor=white)
![CSS3](https://img.shields.io/badge/CSS3-1572B6?style=for-the-badge&logo=css3&logoColor=white)
![JavaScript](https://img.shields.io/badge/JavaScript-F7DF1E?style=for-the-badge&logo=javascript&logoColor=black)

## 🎯 Funcionalidades

### 🧭 **Navegação e Posicionamento**
- **Magnetômetro HMC5883L** integrado para leitura de azimute em tempo real
- **Bússola visual** na interface web com atualização automática
- **Cálculos precisos de Grid Locator** usando sistema Maidenhead
- **Conversão automática** Grid → Coordenadas → Azimute
- **Suporte completo** para grids de 4 e 6 caracteres (AA00 e AA00aa)

### 🔄 **Controle de Motor**
- **Driver L298N** para controle bidirecional
- **Velocidade variável** (PWM 0-255)
- **Movimento automático** para azimute calculado
- **Ajuste fino** com pulsos de 1 segundo (+1s/-1s)
- **Sistema de segurança** com timeout de 30 segundos
- **Tolerância configurável** (±5°) para parada automática

### 🌐 **Interface Web Moderna**
- **Dark mode** profissional e elegante
- **Design responsivo** para desktop e mobile
- **Atualização em tempo real** da posição da antena
- **Feedback visual** com animações suaves
- **Controles intuitivos** para todas as funções

### ⭐ **Sistema de Favoritos**
- **Até 10 Grid Locators** salvos em memória
- **Acesso rápido** com um clique
- **Adição automática** de novos grids calculados
- **Gerenciamento fácil** (adicionar/remover)
- **Interface dinâmica** com botões de ação

## 🔧 Hardware Necessário

### **Componentes Principais**
- **ESP32 DevKit** (qualquer modelo compatível)
- **HMC5883L** - Magnetômetro 3 eixos
- **L298N** - Driver para motor DC
- **Motor DC** - Para rotação da antena
- **Fonte 12V** - Para alimentação do motor

### **Conexões**

#### **Magnetômetro HMC5883L (I2C)**
```
ESP32    HMC5883L
GPIO21 → SDA
GPIO22 → SCL
3.3V   → VCC
GND    → GND
```

#### **Driver L298N**
```
ESP32    L298N
GPIO25 → IN1
GPIO26 → IN2
GPIO27 → IN3
GPIO14 → IN4
GPIO32 → ENA (PWM)
GPIO33 → ENB (PWM)
```

#### **Alimentação**
```
Fonte 12V → L298N (12V/GND)
ESP32 5V  → L298N (5V)
GND comum entre todos os componentes
```

## 🚀 Instalação e Configuração

### **1. Preparação do Ambiente**
```bash
# Clone o repositório
git clone https://github.com/seuusuario/esp32-rotor-controller.git
cd esp32-rotor-controller

# Instale o PlatformIO (se não tiver)
pip install platformio
```

### **2. Configuração das Coordenadas**
Edite o arquivo `src/main.cpp` e ajuste suas coordenadas:

```cpp
// ========== COORDENADAS DA ESTAÇÃO ==========
const double MINHA_LATITUDE = -23.5489;   // Sua latitude
const double MINHA_LONGITUDE = -46.6388;  // Sua longitude  
const String MEU_GRID = "GG59pg";         // Seu Grid Locator
```

### **3. Configuração WiFi**
No arquivo `src/main.cpp`, ajuste suas credenciais WiFi:

```cpp
const char* ssid = "SUA_REDE_WIFI";
const char* password = "SUA_SENHA_WIFI";
```

### **4. Compilação e Upload**
```bash
# Compile o projeto
platformio run

# Faça o upload para o ESP32
platformio run --target upload

# Monitor serial (opcional)
platformio device monitor
```

## 📱 Como Usar

### **1. Acesso à Interface**
1. Após o boot, o ESP32 mostra o IP no Serial Monitor
2. Acesse `http://IP_DO_ESP32` no navegador
3. A interface carrega automaticamente

### **2. Controle Manual**
- **⮕ Girar Horário**: Rotação contínua no sentido horário
- **⬅ Girar Anti-Horário**: Rotação contínua no sentido anti-horário
- **⏹️ PARAR**: Para imediatamente o motor
- **+1s ➡️ / ⬅️ +1s**: Ajuste fino com pulsos de 1 segundo

### **3. Posicionamento Automático**
1. Digite o **Grid Locator** de destino (ex: `FN20qi`)
2. Clique em **🎯 Apontar Antena**
3. O sistema calcula o azimute automaticamente
4. O motor se move para a posição correta
5. O grid é salvo nos favoritos automaticamente

### **4. Gerenciamento de Favoritos**
- **🎯**: Aponta rapidamente para um grid favorito
- **✖**: Remove da lista de favoritos
- **Lista dinâmica**: Atualiza automaticamente na interface

## 📐 Cálculos Matemáticos

### **Conversão Grid Locator**
O sistema implementa o **Maidenhead Locator System** completo:

1. **Campo Principal**: AA (20° longitude × 10° latitude)
2. **Quadrado**: 00 (2° longitude × 1° latitude)  
3. **Subquadrado**: aa (5' longitude × 2.5' latitude)

### **Cálculo de Azimute**
Utiliza a **fórmula Great Circle** para máxima precisão:

```cpp
// Azimute = atan2(sen(Δlon) × cos(lat2), 
//                 cos(lat1) × sen(lat2) - sen(lat1) × cos(lat2) × cos(Δlon))
```

### **Distância**
Calculada pela **fórmula de Haversine**:
- Precisão em quilômetros
- Considera a curvatura da Terra
- Ideal para longas distâncias

## 🎨 Interface Web

### **Recursos Visuais**
- **Bússola animada** com ponteiro em tempo real
- **Indicadores de direção** (N, S, E, W, NE, etc.)
- **Display digital** do azimute em graus
- **Status do motor** com cores indicativas
- **Tema escuro** otimizado para uso noturno

### **Responsividade**
- **Layout adaptativo** para diferentes tamanhos de tela
- **Botões touch-friendly** para dispositivos móveis
- **Atualização automática** a cada segundo
- **Feedback visual** para todas as ações

## 📊 Monitoramento

### **Serial Monitor**
O sistema fornece logs detalhados:

```
=== ESP32 WiFi Configuration ===
Iniciando configuração...
Conectando ao WiFi...
..........
WiFi conectado com sucesso!
Endereço IP: 192.168.1.123
Nome da rede: MinhaRede
Força do sinal: -45 dBm
✅ WiFi ainda conectado
IP: 192.168.1.123
```

## 🔧 Configurações Avançadas

O arquivo `src/wifi_exemplos.cpp` contém exemplos de funcionalidades avançadas:

- 📡 **Scan de redes**: Lista redes WiFi disponíveis
- 🌐 **IP estático**: Configura IP fixo
- 📶 **Access Point**: Cria hotspot WiFi
- 🖥️ **Servidor Web**: Interface web simples
- 📨 **Cliente HTTP**: Faz requisições web
- 💾 **Salvar credenciais**: Armazena WiFi na memória

## 🛠️ Estrutura do Projeto

```
esp32/
├── platformio.ini          # Configurações do PlatformIO
├── src/
│   ├── main.cpp            # Código principal
│   └── wifi_exemplos.cpp   # Exemplos avançados
└── README.md              # Este arquivo
```

## ⚙️ Arquivo platformio.ini

```ini
[env:esp32dev]
platform = espressif32     # Plataforma Espressif ESP32
board = esp32dev           # Placa ESP32 genérica
framework = arduino        # Framework Arduino
monitor_speed = 115200     # Velocidade do monitor serial
lib_deps = 
    WiFi                   # Biblioteca WiFi (já incluída)
```

## 🔍 Solução de Problemas

### WiFi não conecta:
1. ✅ Verifique as credenciais (SSID e senha)
2. ✅ Certifique-se que o ESP32 está no alcance da rede
3. ✅ Verifique se a rede é 2.4GHz (ESP32 não suporta 5GHz)

### Erro de compilação:
1. ✅ Verifique se o PlatformIO está instalado
2. ✅ Certifique-se que o ESP32 está conectado via USB
3. ✅ Tente uma porta USB diferente

### Monitor serial não mostra nada:
1. ✅ Verifique a velocidade (115200 baud)
2. ✅ Pressione o botão RESET no ESP32
3. ✅ Verifique a porta COM/USB correta

## 📚 Próximos Passos

Agora que você tem o WiFi funcionando, pode explorar:

1. 🌐 **MQTT**: Comunicação IoT
2. 🔄 **HTTP REST APIs**: Integração com serviços web
3. 📱 **Blynk/Firebase**: Apps móveis
4. 🏠 **Home Assistant**: Automação residencial
5. ⏰ **NTP**: Sincronização de horário
6. 🔐 **HTTPS/SSL**: Conexões seguras

## 📖 Recursos Úteis

- [Documentação ESP32](https://docs.espressif.com/projects/esp-idf/en/latest/)
- [PlatformIO Docs](https://docs.platformio.org/)
- [Arduino WiFi Library](https://www.arduino.cc/en/Reference/WiFi)

---

**Desenvolvido para iniciantes em ESP32** 🚀