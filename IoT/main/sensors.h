#ifndef SENSORS_H
#define SENSORS_H
#include <Arduino.h>

#define DHTPIN 2
#define DHTTYPE DHT11
#define MUESTREO_US 2000000UL

#define TEMP_MIN 37.0
#define TEMP_MAX 38.0
#define HUM_MIN 50.0
#define HUM_MAX 65.0

struct LecturaSensor{
    float temperatura;
    float humedad;
    bool valida;
};

extern volatile bool g_banderaMuestreo;

void sensors_init();

bool sensors_debeLeer();

LecturaSensor sensors_leer();

void sensors_isrMuestreo();

#endif