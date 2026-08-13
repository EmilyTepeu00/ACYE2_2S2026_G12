#include "sensors.h"
#include <DHT.h>

static DHT dht(DHTPIN, DHTTYPE);

static unsigned long ultimaLecturaMs = 0;

void sensors_init(){
    dht.begin();
}

bool sensors_debeLeer(){
    unsigned long ahora = millis();
    if (ahora - ultimaLecturaMs >= MUESTREO_MS) {
        ultimaLecturaMs = ahora;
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
