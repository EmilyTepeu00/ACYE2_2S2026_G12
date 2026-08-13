#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <Arduino.h>
#include <Servo.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#define RELAY_HEAT_PIN     7
#define RELAY_FAN_PIN      8
#define SERVO_PIN          9
#define BUZZER_PIN         6
#define BUTTON_PIN         2

#define RELAY_ACTIVE_LOW   true

#define NUM_EGG_SLOTS      6
extern const uint8_t limitSwitchPins[NUM_EGG_SLOTS];

extern const float TEMP_MIN;
extern const float TEMP_MAX;

extern const float TEMP_CRIT_MIN;
extern const float TEMP_CRIT_MAX;
extern const float HUM_CRIT_MIN;
extern const float HUM_CRIT_MAX;

extern const int SERVO_CENTER_ANGLE;
extern const int SERVO_ROTATION_OFFSET;
extern const unsigned long ROTATION_INTERVAL_MS;

extern volatile bool systemOn;
extern volatile bool tickReady;

void actuadoresInit();
void actuadoresLoop();
void actuadoresTick(float temperaturaActual, float humedadActual);

void controlarCalefaccionVentilacion(float temperatura);
void controlarAlarma(float temperatura, float humedad);
void rotarServomotorSiToca();
int  contarEspaciosDisponibles();
void apagarTodosLosActuadores();

#endif
