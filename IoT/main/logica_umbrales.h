#ifndef LOGICA_UMBRALES_H
#define LOGICA_UMBRALES_H
#include "sensors.h"

struct EstadoControl{
    bool activarCalefaccion;    //temp < TEMP_MIN ? true
    bool activarVentilador;     //temp > TEMP_MAX ? true
    bool alarmaCritica;         //humedad (fueraDeUmbral) || !lecturaValida ? true
    bool lecturaValida;         //sensorFallo ? false
};

EstadoControl umbrales_evaluar(const LecturaSensor &lectura);

void umbrales_imprimirSerial(const LecturaSensor &lectura, const EstadoControl &estado);

#endif