#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <Arduino.h>
#include <Servo.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include "sensors.h"

#define RELAY_LUZ_PIN      7
#define RELAY_FAN_PIN      8
#define SERVO_PIN_IZQ      9
#define SERVO_PIN_DER      10
#define BUZZER_PIN         6
#define BUTTON_PIN         2

#define RELAY_ACTIVE_LOW   true

#define NUM_EGG_SLOTS      6
extern const uint8_t limitSwitchPins[NUM_EGG_SLOTS];

extern const float TEMP_CRIT_MIN;
extern const float TEMP_CRIT_MAX;
extern const float HUM_CRIT_MIN;
extern const float HUM_CRIT_MAX;

extern const int SERVO_CENTER_ANGLE;
extern const int SERVO_ROTATION_OFFSET;
extern const unsigned long ROTATION_INTERVAL_MS;

extern volatile bool systemOn;
extern volatile bool tickReady;
extern volatile uint32_t segundosSistema;

void actuadoresInit();
void actuadoresLoop();
void actuadoresTick(float temperaturaActual, float humedadActual);

void controlarLuzVentilador(float temperatura);
void controlarAlarma(float temperatura, float humedad);
void rotarServomotorSiToca();
int  contarEspaciosDisponibles();
void apagarTodosLosActuadores();
bool alarmaEstaActiva();
uint32_t obtenerSegundosSistema();

#endif
