#include "sensors.h"
#include "logica_umbrales.h"
#include "actuators.h"
#include "lcd_display.h"

// Temporizacion asincrona mediante millis()
uint32_t ultimoRefreshLCD = 0;
uint32_t ultimoEnvioSerial = 0;

const uint32_t INTERVALO_LCD = 500;     // CADA 500MS
const uint32_t INTERVALO_SERIAL = 1000;  // CADA 1000MS

// Estructura para almacenar la ultima lectura valida de sensores
LecturaSensor lecturaActual = {37.5, 55.0, true};

void setup() {
    Serial.begin(9600);
    
    // Inicializacion del modulo LCD
    lcd_init();
    
    // Inicializacion de actuadores y reles
    actuadoresInit();
    
    // Inicializacion de sensores DHT y Timer1
    sensors_init();
    
    // Configuracion de la interrupcion externa del boton en pin 2
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), botonISR, FALLING);

    Serial.println(F("SmartEgg - Integracion Completa"));
}

void loop() {
    uint32_t tiempoActual = millis();

    // Muestreo de sensores 
    if (sensors_debeLeer()) {
        LecturaSensor nuevaLectura = sensors_leer();
        if (nuevaLectura.valida) {
            lecturaActual = nuevaLectura;
        }
    }

    // Evaluamos los umbrales de temperatura y humedad
    EstadoControl estado = umbrales_evaluar(lecturaActual);

    // Control de Actuadores
    if (systemOn) {
        // Mantiene encendidos o apagados los reles, servo o buzzer
        actuadoresTick(lecturaActual.temperatura, lecturaActual.humedad);
    } else {
        apagarTodosLosActuadores();
    }

    // Obtener el conteo de espacios libres mediante finales de carrera
    int espaciosLibres = contarEspaciosDisponibles();

    // Renderizado en pantalla LCD
    if (tiempoActual - ultimoRefreshLCD >= INTERVALO_LCD) {
        ultimoRefreshLCD = tiempoActual;
        lcd_mostrar(lecturaActual.temperatura, lecturaActual.humedad, systemOn, estado.alarmaCritica, espaciosLibres);
    }

    // Transmision serial para backend y serial plotter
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