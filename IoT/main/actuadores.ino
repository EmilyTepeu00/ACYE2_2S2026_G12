#include "actuators.h"

float temperaturaSimulada = 36.5;
float humedadSimulada     = 55.0;
bool  subiendoTemp = true;

void generarLecturaSimulada() {
  if (subiendoTemp) {
    temperaturaSimulada += 0.1;
    if (temperaturaSimulada >= 40.0) subiendoTemp = false;
  } else {
    temperaturaSimulada -= 0.1;
    if (temperaturaSimulada <= 35.0) subiendoTemp = true;
  }
  humedadSimulada = 55.0 + (random(-50, 50) / 10.0);
}

void setup() {
  Serial.begin(9600);
  Serial.println(F("SmartEgg - Modulo de Actuadores"));

  actuadoresInit();

  Serial.println(F("Sistema listo. Formato para Serial Plotter: temp,hum,systemOn"));
}

void loop() {
  actuadoresLoop();

  if (tickReady) {
    tickReady = false;

    generarLecturaSimulada();

    actuadoresTick(temperaturaSimulada, humedadSimulada);

    Serial.print(temperaturaSimulada);
    Serial.print(",");
    Serial.print(humedadSimulada);
    Serial.print(",");
    Serial.println(systemOn ? 1 : 0);
  }
}