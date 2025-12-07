#include "grid_locator.h"

/**
 * Valida se o Grid Locator está no formato correto
 * Formato aceito: AA00aa (6 caracteres) ou AA00 (4 caracteres)
 */
bool validarGridLocator(String grid) {
    grid = normalizarGrid(grid);
    
    if (grid.length() != 4 && grid.length() != 6) {
        return false;
    }
    
    // Primeiros 2 caracteres devem ser letras maiúsculas (A-R)
    if (grid[0] < 'A' || grid[0] > 'R' || grid[1] < 'A' || grid[1] > 'R') {
        return false;
    }
    
    // Próximos 2 caracteres devem ser dígitos (0-9)
    if (grid[2] < '0' || grid[2] > '9' || grid[3] < '0' || grid[3] > '9') {
        return false;
    }
    
    // Se tem 6 caracteres, os últimos 2 devem ser letras minúsculas (a-x)
    if (grid.length() == 6) {
        if (grid[4] < 'a' || grid[4] > 'x' || grid[5] < 'a' || grid[5] > 'x') {
            return false;
        }
    }
    
    return true;
}

/**
 * Normaliza o Grid Locator (maiúsculas/minúsculas e remove espaços)
 */
String normalizarGrid(String grid) {
    grid.trim();
    grid.toUpperCase();
    
    // Se tem 6 caracteres, os últimos 2 devem ser minúsculos
    if (grid.length() == 6) {
        grid.setCharAt(4, tolower(grid[4]));
        grid.setCharAt(5, tolower(grid[5]));
    }
    
    return grid;
}

/**
 * Converte Grid Locator para coordenadas geográficas (latitude e longitude)
 * Baseado no sistema Maidenhead Locator System
 */
Coordenadas gridParaCoordenadas(String grid) {
    Coordenadas resultado = {0.0, 0.0, false};
    
    grid = normalizarGrid(grid);
    
    if (!validarGridLocator(grid)) {
        return resultado;
    }
    
    // Cálculo da Longitude
    double longitude = -180.0 + (grid[0] - 'A') * 20.0;  // Campo principal (20° cada)
    longitude += (grid[2] - '0') * 2.0;                   // Quadrado (2° cada)
    
    if (grid.length() == 6) {
        longitude += (grid[4] - 'a') * (2.0/24.0);        // Subquadrado (5 min cada)
        longitude += (2.0/24.0) / 2.0;                    // Centro do subquadrado
    } else {
        longitude += 1.0;                                 // Centro do quadrado
    }
    
    // Cálculo da Latitude
    double latitude = -90.0 + (grid[1] - 'A') * 10.0;    // Campo principal (10° cada)
    latitude += (grid[3] - '0') * 1.0;                    // Quadrado (1° cada)
    
    if (grid.length() == 6) {
        latitude += (grid[5] - 'a') * (1.0/24.0);         // Subquadrado (2.5 min cada)
        latitude += (1.0/24.0) / 2.0;                     // Centro do subquadrado
    } else {
        latitude += 0.5;                                  // Centro do quadrado
    }
    
    resultado.latitude = latitude;
    resultado.longitude = longitude;
    resultado.valido = true;
    
    return resultado;
}

/**
 * Calcula o azimute e distância para um Grid Locator de destino
 */
ResultadoAzimute calcularAzimute(String gridDestino) {
    ResultadoAzimute resultado = {0.0, 0.0, false, ""};
    
    // Validar grid de destino
    if (!validarGridLocator(gridDestino)) {
        resultado.erro = "Grid Locator inválido: " + gridDestino;
        return resultado;
    }
    
    // Converter grid para coordenadas
    Coordenadas coordDestino = gridParaCoordenadas(gridDestino);
    if (!coordDestino.valido) {
        resultado.erro = "Erro ao converter Grid Locator para coordenadas";
        return resultado;
    }
    
    // Calcular azimute usando coordenadas fixas da estação
    return calcularAzimute(MINHA_LATITUDE, MINHA_LONGITUDE, 
                          coordDestino.latitude, coordDestino.longitude);
}

/**
 * Calcula azimute e distância entre duas coordenadas usando Great Circle
 * Fórmula do azimute de grande círculo (ortodrômica)
 */
ResultadoAzimute calcularAzimute(double latOrigem, double lonOrigem, double latDestino, double lonDestino) {
    ResultadoAzimute resultado = {0.0, 0.0, false, ""};
    
    // Converter graus para radianos
    double lat1_rad = latOrigem * DEG_TO_RAD;
    double lon1_rad = lonOrigem * DEG_TO_RAD;
    double lat2_rad = latDestino * DEG_TO_RAD;
    double lon2_rad = lonDestino * DEG_TO_RAD;
    
    // Diferença de longitude
    double dlon = lon2_rad - lon1_rad;
    
    // Cálculo do azimute usando a fórmula de great circle
    double y = sin(dlon) * cos(lat2_rad);
    double x = cos(lat1_rad) * sin(lat2_rad) - sin(lat1_rad) * cos(lat2_rad) * cos(dlon);
    
    double azimute_rad = atan2(y, x);
    double azimute_deg = azimute_rad * RAD_TO_DEG;
    
    // Normalizar azimute para 0-359.9 graus
    if (azimute_deg < 0) {
        azimute_deg += 360.0;
    }
    
    // Calcular distância usando Haversine
    double distancia = haversine(latOrigem, lonOrigem, latDestino, lonDestino);
    
    resultado.azimute = azimute_deg;
    resultado.distancia = distancia;
    resultado.valido = true;
    
    return resultado;
}

/**
 * Calcula a distância entre duas coordenadas usando a fórmula de Haversine
 * Retorna a distância em quilômetros
 */
double haversine(double lat1, double lon1, double lat2, double lon2) {
    const double RAIO_TERRA_KM = 6371.0;
    
    // Converter para radianos
    double lat1_rad = lat1 * DEG_TO_RAD;
    double lon1_rad = lon1 * DEG_TO_RAD;
    double lat2_rad = lat2 * DEG_TO_RAD;
    double lon2_rad = lon2 * DEG_TO_RAD;
    
    // Diferenças
    double dlat = lat2_rad - lat1_rad;
    double dlon = lon2_rad - lon1_rad;
    
    // Fórmula de Haversine
    double a = sin(dlat/2.0) * sin(dlat/2.0) + 
               cos(lat1_rad) * cos(lat2_rad) * 
               sin(dlon/2.0) * sin(dlon/2.0);
    
    double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
    double distancia = RAIO_TERRA_KM * c;
    
    return distancia;
}

/**
 * Calcula apenas a distância entre duas coordenadas
 */
double calcularDistancia(double lat1, double lon1, double lat2, double lon2) {
    return haversine(lat1, lon1, lat2, lon2);
}

/**
 * Converte azimute em graus para direção cardinal
 */
String azimutParaDirecao(double azimute) {
    // Normalizar azimute
    while (azimute < 0) azimute += 360;
    while (azimute >= 360) azimute -= 360;
    
    if (azimute >= 348.75 || azimute < 11.25) return "N";
    else if (azimute >= 11.25 && azimute < 33.75) return "NNE";
    else if (azimute >= 33.75 && azimute < 56.25) return "NE";
    else if (azimute >= 56.25 && azimute < 78.75) return "ENE";
    else if (azimute >= 78.75 && azimute < 101.25) return "E";
    else if (azimute >= 101.25 && azimute < 123.75) return "ESE";
    else if (azimute >= 123.75 && azimute < 146.25) return "SE";
    else if (azimute >= 146.25 && azimute < 168.75) return "SSE";
    else if (azimute >= 168.75 && azimute < 191.25) return "S";
    else if (azimute >= 191.25 && azimute < 213.75) return "SSW";
    else if (azimute >= 213.75 && azimute < 236.25) return "SW";
    else if (azimute >= 236.25 && azimute < 258.75) return "WSW";
    else if (azimute >= 258.75 && azimute < 281.25) return "W";
    else if (azimute >= 281.25 && azimute < 303.75) return "WNW";
    else if (azimute >= 303.75 && azimute < 326.25) return "NW";
    else return "NNW";
}