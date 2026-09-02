#include <Arduino_FreeRTOS.h>
#include <semphr.h>
#include <string.h>

#include "estado_compartido.h"

static EstadoSistema estado = {37.5, 55.0, true, true, false, 0, false, ""};

static EventoPuertaPendiente eventoPendiente = {false, "", "", "", "", 0, ""};

static SemaphoreHandle_t estadoMutex = NULL;

bool estadoInit() {
    estadoMutex = xSemaphoreCreateMutex();
    return (estadoMutex != NULL);
}

EstadoSistema estadoLeer() {
    EstadoSistema copia;
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    copia = estado;
    xSemaphoreGive(estadoMutex);
    return copia;
}

void estadoSetLectura(const LecturaSensor &lectura) {
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    estado.temperatura   = lectura.temperatura;
    estado.humedad       = lectura.humedad;
    estado.lecturaValida = lectura.valida;
    xSemaphoreGive(estadoMutex);
}

void estadoSetSistemaEncendido(bool encendido) {
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    estado.sistemaEncendido = encendido;
    xSemaphoreGive(estadoMutex);
}

void estadoSetAlarma(bool activa) {
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    estado.alarmaActiva = activa;
    xSemaphoreGive(estadoMutex);
}

void estadoSetEspaciosLibres(int espacios) {
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    estado.espaciosLibres = espacios;
    xSemaphoreGive(estadoMutex);
}

bool estadoSistemaEncendido() {
    bool encendido;
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    encendido = estado.sistemaEncendido;
    xSemaphoreGive(estadoMutex);
    return encendido;
}

// control de acceso a la puerta.
// Reutiliza el mismo estadoMutex de arriba, no se crea ningun semaforo nuevo.

void estadoSetPuertaAbierta(bool abierta) {
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    estado.puertaAbierta = abierta;
    xSemaphoreGive(estadoMutex);
}

bool estadoPuertaAbierta() {
    bool abierta;
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    abierta = estado.puertaAbierta;
    xSemaphoreGive(estadoMutex);
    return abierta;
}

void estadoSetOperadorActual(const char *idOperador) {
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    strncpy(estado.idOperadorActual, idOperador, sizeof(estado.idOperadorActual) - 1);
    estado.idOperadorActual[sizeof(estado.idOperadorActual) - 1] = '\0';
    xSemaphoreGive(estadoMutex);
}

void estadoNotificarEventoPuerta(const char *accion, const char *idOperador,
                                  const char *metodo, int huevosDelta) {
    xSemaphoreTake(estadoMutex, portMAX_DELAY);

    eventoPendiente.pendiente = true;

    strncpy(eventoPendiente.tipo, "puerta", sizeof(eventoPendiente.tipo) - 1);
    eventoPendiente.tipo[sizeof(eventoPendiente.tipo) - 1] = '\0';

    strncpy(eventoPendiente.accion, accion, sizeof(eventoPendiente.accion) - 1);
    eventoPendiente.accion[sizeof(eventoPendiente.accion) - 1] = '\0';

    strncpy(eventoPendiente.idOperador, idOperador, sizeof(eventoPendiente.idOperador) - 1);
    eventoPendiente.idOperador[sizeof(eventoPendiente.idOperador) - 1] = '\0';

    strncpy(eventoPendiente.metodo, metodo, sizeof(eventoPendiente.metodo) - 1);
    eventoPendiente.metodo[sizeof(eventoPendiente.metodo) - 1] = '\0';

    eventoPendiente.huevosDelta = huevosDelta;

    xSemaphoreGive(estadoMutex);
}

void estadoNotificarTarjetaNoRegistrada(const char *uidHex) {
    xSemaphoreTake(estadoMutex, portMAX_DELAY);

    eventoPendiente.pendiente = true;

    strncpy(eventoPendiente.tipo, "tarjeta_no_registrada", sizeof(eventoPendiente.tipo) - 1);
    eventoPendiente.tipo[sizeof(eventoPendiente.tipo) - 1] = '\0';

    strncpy(eventoPendiente.uidHex, uidHex, sizeof(eventoPendiente.uidHex) - 1);
    eventoPendiente.uidHex[sizeof(eventoPendiente.uidHex) - 1] = '\0';

    xSemaphoreGive(estadoMutex);
}

bool estadoConsumirEventoPuerta(EventoPuertaPendiente &destino) {
    bool habia = false;
    xSemaphoreTake(estadoMutex, portMAX_DELAY);
    if (eventoPendiente.pendiente) {
        destino = eventoPendiente;
        eventoPendiente.pendiente = false;
        habia = true;
    }
    xSemaphoreGive(estadoMutex);
    return habia;
}
