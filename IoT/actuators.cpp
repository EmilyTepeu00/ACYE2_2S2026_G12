#include "actuators.h"

const uint8_t limitSwitchPins[NUM_EGG_SLOTS] = {A0, A1, A2, A3, A4, A5};

const float TEMP_MIN = 37.0;
const float TEMP_MAX = 38.0;

const float TEMP_CRIT_MIN = 35.5;
const float TEMP_CRIT_MAX = 39.5;
const float HUM_CRIT_MIN  = 45.0;
const float HUM_CRIT_MAX  = 70.0;

const int SERVO_CENTER_ANGLE    = 90;
const int SERVO_ROTATION_OFFSET = 45;
const unsigned long ROTATION_INTERVAL_MS = 120000UL;

volatile bool systemOn  = true;
volatile bool tickReady = false;

static Servo servoRotacion;
static bool  posicionDerecha = true;
static bool  alarmaActiva    = false;

static unsigned long segundosDesdeUltimaRotacion = 0;

static const unsigned long SERVO_PASO_INTERVALO_MS = 15;
static int anguloActualServo;
static int anguloObjetivoServo;
static unsigned long ultimoPasoServoMs = 0;

static const unsigned long DEBOUNCE_MS = 200;
static volatile unsigned long ultimoCambioBoton = 0;

static void escribirRele(uint8_t pin, bool activar) {
  if (RELAY_ACTIVE_LOW) {
    digitalWrite(pin, activar ? LOW : HIGH);
  } else {
    digitalWrite(pin, activar ? HIGH : LOW);
  }
}

void actuadoresInit() {
  pinMode(RELAY_HEAT_PIN, OUTPUT);
  pinMode(RELAY_FAN_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  for (uint8_t i = 0; i < NUM_EGG_SLOTS; i++) {
    pinMode(limitSwitchPins[i], INPUT_PULLUP);
  }

  escribirRele(RELAY_HEAT_PIN, false);
  escribirRele(RELAY_FAN_PIN, false);
  digitalWrite(BUZZER_PIN, LOW);

  servoRotacion.attach(SERVO_PIN);
  servoRotacion.write(SERVO_CENTER_ANGLE);
  anguloActualServo   = SERVO_CENTER_ANGLE;
  anguloObjetivoServo = SERVO_CENTER_ANGLE;
  ultimoPasoServoMs   = millis();

  noInterrupts();

  EICRA |= (1 << ISC01);
  EICRA &= ~(1 << ISC00);
  EIMSK |= (1 << INT0);

  TCCR2A = 0;
  TCCR2B = 0;
  TCNT2  = 0;
  TCCR2A |= (1 << WGM21);
  TCCR2B |= (1 << CS22) | (1 << CS21) | (1 << CS20);
  OCR2A = 124;
  TIMSK2 |= (1 << OCIE2A);

  interrupts();

  Serial.println(F("[actuators] Modulo de actuadores inicializado (ISR puras: INT0 + Timer2)."));
}

void controlarCalefaccionVentilacion(float temperatura) {
  if (temperatura < TEMP_MIN) {
    escribirRele(RELAY_HEAT_PIN, true);
    escribirRele(RELAY_FAN_PIN, false);
  } else if (temperatura > TEMP_MAX) {
    escribirRele(RELAY_HEAT_PIN, false);
    escribirRele(RELAY_FAN_PIN, true);
  } else {
    escribirRele(RELAY_HEAT_PIN, false);
    escribirRele(RELAY_FAN_PIN, false);
  }
}

void controlarAlarma(float temperatura, float humedad) {
  bool condicionCritica =
      (temperatura <= TEMP_CRIT_MIN) || (temperatura >= TEMP_CRIT_MAX) ||
      (humedad <= HUM_CRIT_MIN)      || (humedad >= HUM_CRIT_MAX);

  if (condicionCritica && !alarmaActiva) {
    alarmaActiva = true;
    digitalWrite(BUZZER_PIN, HIGH);
    Serial.println(F("[actuators] ALARMA: condicion critica detectada."));
  } else if (!condicionCritica && alarmaActiva) {
    alarmaActiva = false;
    digitalWrite(BUZZER_PIN, LOW);
    Serial.println(F("[actuators] Alarma despejada."));
  }
}

void actuadoresLoop() {
  if (anguloActualServo == anguloObjetivoServo) {
    return;
  }

  unsigned long ahora = millis();
  if (ahora - ultimoPasoServoMs < SERVO_PASO_INTERVALO_MS) {
    return;
  }

  ultimoPasoServoMs = ahora;

  if (anguloActualServo < anguloObjetivoServo) {
    anguloActualServo++;
  } else {
    anguloActualServo--;
  }

  servoRotacion.write(anguloActualServo);
}

void rotarServomotorSiToca() {
  segundosDesdeUltimaRotacion += 1000;

  if (segundosDesdeUltimaRotacion >= ROTATION_INTERVAL_MS) {
    segundosDesdeUltimaRotacion = 0;

    if (posicionDerecha) {
      anguloObjetivoServo = SERVO_CENTER_ANGLE - SERVO_ROTATION_OFFSET;
    } else {
      anguloObjetivoServo = SERVO_CENTER_ANGLE + SERVO_ROTATION_OFFSET;
    }
    posicionDerecha = !posicionDerecha;

    Serial.print(F("[actuators] Nueva rotacion de huevos solicitada. Angulo objetivo: "));
    Serial.println(anguloObjetivoServo);
  }
}

int contarEspaciosDisponibles() {
  int disponibles = 0;
  for (uint8_t i = 0; i < NUM_EGG_SLOTS; i++) {
    if (digitalRead(limitSwitchPins[i]) == HIGH) {
      disponibles++;
    }
  }
  return disponibles;
}

void apagarTodosLosActuadores() {
  escribirRele(RELAY_HEAT_PIN, false);
  escribirRele(RELAY_FAN_PIN, false);
  digitalWrite(BUZZER_PIN, LOW);
  alarmaActiva = false;
}

void actuadoresTick(float temperaturaActual, float humedadActual) {
  if (!systemOn) {
    apagarTodosLosActuadores();
    return;
  }

  controlarCalefaccionVentilacion(temperaturaActual);
  controlarAlarma(temperaturaActual, humedadActual);
  rotarServomotorSiToca();

  int espacios = contarEspaciosDisponibles();
  Serial.print(F("[actuators] Espacios disponibles: "));
  Serial.println(espacios);
}

ISR(INT0_vect) {
  unsigned long ahora = millis();
  if (ahora - ultimoCambioBoton > DEBOUNCE_MS) {
    systemOn = !systemOn;
    ultimoCambioBoton = ahora;
  }
}

ISR(TIMER2_COMPA_vect) {
  static uint8_t contadorDe8ms = 0;
  contadorDe8ms++;
  if (contadorDe8ms >= 125) {
    contadorDe8ms = 0;
    tickReady = true;
  }
}
