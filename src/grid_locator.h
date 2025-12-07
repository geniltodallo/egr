#ifndef GRID_LOCATOR_H
#define GRID_LOCATOR_H

#include <Arduino.h>
#include <cmath>

// Constantes matemáticas (usando as do Arduino para evitar conflitos)
#ifndef PI
#define PI 3.14159265358979323846
#endif

#ifndef DEG_TO_RAD
#define DEG_TO_RAD (PI / 180.0)
#endif

#ifndef RAD_TO_DEG
#define RAD_TO_DEG (180.0 / PI)
#endif

// Estrutura para coordenadas geográficas
struct Coordenadas {
    double latitude;
    double longitude;
    bool valido;
};

// Estrutura para resultado do azimute
struct ResultadoAzimute {
    double azimute;        // Azimute em graus (0-359.9)
    double distancia;      // Distância em quilômetros
    bool valido;           // Se o cálculo é válido
    String erro;           // Mensagem de erro se houver
};

// Coordenadas fixas da estação (definidas no main.cpp)
extern const double MINHA_LATITUDE;
extern const double MINHA_LONGITUDE;

// Funções principais
bool validarGridLocator(String grid);
Coordenadas gridParaCoordenadas(String grid);
ResultadoAzimute calcularAzimute(String gridDestino);
ResultadoAzimute calcularAzimute(double latOrigem, double lonOrigem, double latDestino, double lonDestino);
double calcularDistancia(double lat1, double lon1, double lat2, double lon2);
String azimutParaDirecao(double azimute);

// Funções auxiliares
String normalizarGrid(String grid);
double haversine(double lat1, double lon1, double lat2, double lon2);

#endif