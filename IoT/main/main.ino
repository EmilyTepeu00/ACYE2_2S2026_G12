#include "sensors.h"
#include "logica_umbrales.h"
#include "actuators.h"
#include "lcd_display.h"

uint32_t ultimoRefreshLCD = 0;
uint32_t ultimoEnvioSerial = 0;

const uint32_t INTERVALO_LCD = 500;
const uint32_t INTERVALO_SERIAL = 1000;

LecturaSensor lecturaActual = {37.5, 55.0, true};

void setup() {
    Serial.begin(9600);

    lcd_init();
    actuadoresInit();
    sensors_init();
}

void loop() {
    uint32_t tiempoActual = millis();

    if (sensors_debeLeer()) {
        LecturaSensor nuevaLectura = sensors_leer();
        if (nuevaLectura.valida) {
            lecturaActual = nuevaLectura;
        }
    }

    EstadoControl estado = umbrales_evaluar(lecturaActual);

    if (systemOn) {
        actuadoresTick(lecturaActual.temperatura, lecturaActual.humedad);
    } else {
        apagarTodosLosActuadores();
    }
    actuadoresLoop();

    int espaciosLibres = contarEspaciosDisponibles();

    if (tiempoActual - ultimoRefreshLCD >= INTERVALO_LCD) {
        ultimoRefreshLCD = tiempoActual;
        lcd_mostrar(lecturaActual.temperatura, lecturaActual.humedad, systemOn, estado.alarmaCritica, espaciosLibres);
    }

    if (tiempoActual - ultimoEnvioSerial >= INTERVALO_SERIAL) {
        ultimoEnvioSerial = tiempoActual;
        Serial.print("Temperatura: ");
        Serial.print(lecturaActual.temperatura);
        Serial.print(", ");
        Serial.print("Humedad: ");
        Serial.print(lecturaActual.humedad);
        Serial.print(", ");
        Serial.print("Sistema Encendido: ");
        Serial.print(systemOn ? 1 : 0);
        Serial.print(", ");
        Serial.print("Alarma: ");
        Serial.print(estado.alarmaCritica ? 1 : 0);
        Serial.print(", ");
        Serial.print("Espacios Libres: ");
        Serial.println(espaciosLibres);
    }
}
