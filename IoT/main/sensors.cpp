#include "sensors.h"
#include <DHT.h>
#include <TimerOne.h>

static DHT dht(DHTPIN, DHTTYPE);

volatile bool g_banderaMuestreo = false;

void sensors_isrMuestreo(){
    g_banderaMuestreo = true;
}

void sensors_init(){
    dht.begin();

    Timer1.initialize(MUESTREO_US);
    Timer1.attachInterrupt(sensors_isrMuestreo);
}

bool sensors_debeLeer(){
    if (g_banderaMuestreo) {
        g_banderaMuestreo = false;
        return true;
    }

    return false;
}

LecturaSensor sensors_leer() {
    LecturaSensor s1;
    s1.temperatura = dht.readTemperature();
    s1.humedad = dht.readHumidity();

    s1.valida = !(isnan(s1.temperatura) || isnan(s1.humedad));

    return s1;
}
