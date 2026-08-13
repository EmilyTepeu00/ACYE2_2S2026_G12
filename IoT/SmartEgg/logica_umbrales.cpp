#include "logica_umbrales.h"

EstadoControl umbrales_evaluar(const LecturaSensor &lectura){
    EstadoControl estado;

    if (!lectura.valida){
        estado.activarCalefaccion = false;
        estado.activarVentilador = false;
        estado.alarmaCritica = false;
        estado.lecturaValida = false;
        return estado;
    }

    estado.lecturaValida = true;

    //Temperatura
    estado.activarCalefaccion = lectura.temperatura < TEMP_MIN;
    estado.activarVentilador = lectura.temperatura > TEMP_MAX;

    //Alarma: humedad fuera de rango o temperatura muy fuera de rango
    //más de 2 grados por encima/debajo se considera crítico
    bool humedadFueraDeRango = (lectura.humedad < HUM_MIN) || (lectura.humedad > HUM_MAX);
    bool tempCritica = (lectura.temperatura < TEMP_MIN - 2.0) || (lectura.temperatura > TEMP_MAX + 2.0);
    estado.alarmaCritica = humedadFueraDeRango || tempCritica;

    return estado;
}

void umbrales_imprimirSerial(const LecturaSensor &lectura, const EstadoControl &estado){
    //Formato csv
    Serial.print(lectura.temperatura);
    Serial.print(",");
    Serial.print(lectura.humedad);
    Serial.print(",");
    Serial.print(estado.activarCalefaccion);
    Serial.print(",");
    Serial.print(estado.activarVentilador);
    Serial.print(",");
    Serial.print(estado.alarmaCritica);
}