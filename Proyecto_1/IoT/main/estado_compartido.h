#ifndef ESTADO_COMPARTIDO_H
#define ESTADO_COMPARTIDO_H

#include <Arduino.h>
#include "sensors.h"

// Estado que varias tareas de FreeRTOS leen y escriben.
// Todo acceso pasa por un mutex, por eso no se expone la estructura directamente.
struct EstadoSistema {
    float temperatura;
    float humedad;
    bool  lecturaValida;
    bool  sistemaEncendido;
    bool  alarmaActiva;
    int   espaciosLibres;

    bool  puertaAbierta;
    char  idOperadorActual[8]; 
};

struct EventoPuertaPendiente {
    bool pendiente;
    char tipo[24];       
    char accion[8];       
    char idOperador[8];   
    char metodo[8];        
    int  huevosDelta;      
    char uidHex[21];       
};

// Debe llamarse en setup(), antes de crear las tareas.
bool estadoInit();

EstadoSistema estadoLeer();

void estadoSetLectura(const LecturaSensor &lectura);
void estadoSetSistemaEncendido(bool encendido);
void estadoSetAlarma(bool activa);
void estadoSetEspaciosLibres(int espacios);

bool estadoSistemaEncendido();

// control de acceso a la puerta 
void estadoSetPuertaAbierta(bool abierta);
bool estadoPuertaAbierta();
void estadoSetOperadorActual(const char *idOperador);

void estadoNotificarEventoPuerta(const char *accion, const char *idOperador,
                                  const char *metodo, int huevosDelta);
void estadoNotificarTarjetaNoRegistrada(const char *uidHex);
bool estadoConsumirEventoPuerta(EventoPuertaPendiente &destino);

#endif
