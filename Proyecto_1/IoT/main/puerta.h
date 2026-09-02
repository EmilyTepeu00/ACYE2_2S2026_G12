#ifndef PUERTA_H
#define PUERTA_H



#include <Arduino.h>
#include <Servo.h>

// Pines. SPI hardware fijo: MISO=50, MOSI=51, SCK=52.
#define RFID_SS_PIN          53
#define RFID_RST_PIN         49
#define CERRADURA_SERVO_PIN  10

extern const int CERRADURA_ANGULO_BLOQUEADA;
extern const int CERRADURA_ANGULO_DESBLOQUEADA;

void puertaInit();
void puertaActualizar();

#endif

