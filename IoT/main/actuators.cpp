#include "actuators.h"

const uint8_t limitSwitchPins[NUM_EGG_SLOTS] = {50, 51, 52, 53, 11, 12};

const float TEMP_CRIT_MIN = 20.0;
const float TEMP_CRIT_MAX = 42.0;
const float HUM_CRIT_MIN  = 20.0;
const float HUM_CRIT_MAX  = 85.0;

const int SERVO_CENTER_ANGLE    = 90;
const int SERVO_ROTATION_OFFSET = 45;
const unsigned long ROTATION_INTERVAL_MS = 120000UL;

volatile bool systemOn  = true;
volatile bool tickReady = false;
volatile uint32_t segundosSistema = 0;

static Servo servoIzquierdo;
static Servo servoDerecho;
static bool  posicionDerecha = true;
static bool  alarmaActiva    = false;

static unsigned long msDesdeUltimaRotacion = 0;

static const unsigned long SERVO_PASO_INTERVALO_MS = 15;
static int anguloActualServo;
static int anguloObjetivoServo;
static unsigned long ultimoPasoServoMs = 0;

static const unsigned long DEBOUNCE_MS = 200;
static volatile unsigned long ultimoCambioBoton = 0;

static volatile int espaciosDisponiblesCache = 0;
static const unsigned long DEBOUNCE_FIN_CARRERA_MS = 50;
static volatile unsigned long ultimoCambioFinCarrera = 0;

static void escribirRele(uint8_t pin, bool activar) {
  if (RELAY_ACTIVE_LOW) {
    digitalWrite(pin, activar ? LOW : HIGH);
  } else {
    digitalWrite(pin, activar ? HIGH : LOW);
  }
}

static void actualizarEspaciosDisponibles() {
  int disponibles = 0;
  for (uint8_t i = 0; i < NUM_EGG_SLOTS; i++) {
    if (digitalRead(limitSwitchPins[i]) == HIGH) {
      disponibles++;
    }
  }
  espaciosDisponiblesCache = disponibles;
}

void actuadoresInit() {
  pinMode(RELAY_LUZ_PIN, OUTPUT);
  pinMode(RELAY_FAN_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  for (uint8_t i = 0; i < NUM_EGG_SLOTS; i++) {
    pinMode(limitSwitchPins[i], INPUT_PULLUP);
  }
  actualizarEspaciosDisponibles();

  escribirRele(RELAY_LUZ_PIN, false);
  escribirRele(RELAY_FAN_PIN, false);
  digitalWrite(BUZZER_PIN, LOW);

  servoIzquierdo.attach(SERVO_PIN_IZQ);
  servoDerecho.attach(SERVO_PIN_DER);
  servoIzquierdo.write(SERVO_CENTER_ANGLE);
  servoDerecho.write(SERVO_CENTER_ANGLE);
  anguloActualServo   = SERVO_CENTER_ANGLE;
  anguloObjetivoServo = SERVO_CENTER_ANGLE;
  ultimoPasoServoMs   = millis();

  noInterrupts();

  EICRB |= (1 << ISC41);
  EICRB &= ~(1 << ISC40);
  EIMSK |= (1 << INT4);

  TCCR2A = 0;
  TCCR2B = 0;
  TCNT2  = 0;
  TCCR2A |= (1 << WGM21);
  TCCR2B |= (1 << CS22) | (1 << CS21) | (1 << CS20);
  OCR2A = 124;
  TIMSK2 |= (1 << OCIE2A);

  PCICR  |= (1 << PCIE0);
  PCMSK0 |= (1 << PCINT0) | (1 << PCINT1) | (1 << PCINT2) | (1 << PCINT3) |
            (1 << PCINT5) | (1 << PCINT6);

  interrupts();
}

void controlarLuzVentilador(float temperatura) {
  if (temperatura < TEMP_MIN) {
    escribirRele(RELAY_LUZ_PIN, true);
    escribirRele(RELAY_FAN_PIN, false);
  } else if (temperatura > TEMP_MAX) {
    escribirRele(RELAY_LUZ_PIN, false);
    escribirRele(RELAY_FAN_PIN, true);
  } else {
    escribirRele(RELAY_LUZ_PIN, false);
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
  } else if (!condicionCritica && alarmaActiva) {
    alarmaActiva = false;
    digitalWrite(BUZZER_PIN, LOW);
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

  servoIzquierdo.write(anguloActualServo);
  servoDerecho.write(anguloActualServo);
}

void rotarServomotorSiToca() {
  if (!tickReady) {
    return;
  }
  tickReady = false;

  msDesdeUltimaRotacion += 1000;

  if (msDesdeUltimaRotacion >= ROTATION_INTERVAL_MS) {
    msDesdeUltimaRotacion = 0;

    if (posicionDerecha) {
      anguloObjetivoServo = SERVO_CENTER_ANGLE - SERVO_ROTATION_OFFSET;
    } else {
      anguloObjetivoServo = SERVO_CENTER_ANGLE + SERVO_ROTATION_OFFSET;
    }
    posicionDerecha = !posicionDerecha;
  }
}

int contarEspaciosDisponibles() {
  return espaciosDisponiblesCache;
}

bool alarmaEstaActiva() {
  return alarmaActiva;
}

uint32_t obtenerSegundosSistema() {
  uint32_t valor;
  noInterrupts();
  valor = segundosSistema;
  interrupts();
  return valor;
}

void apagarTodosLosActuadores() {
  escribirRele(RELAY_LUZ_PIN, false);
  escribirRele(RELAY_FAN_PIN, false);
  digitalWrite(BUZZER_PIN, LOW);
  alarmaActiva = false;
  anguloObjetivoServo = SERVO_CENTER_ANGLE;
}

void actuadoresTick(float temperaturaActual, float humedadActual) {
  if (!systemOn) {
    apagarTodosLosActuadores();
    return;
  }

  controlarLuzVentilador(temperaturaActual);
  controlarAlarma(temperaturaActual, humedadActual);
  rotarServomotorSiToca();
}

ISR(INT4_vect) {
  unsigned long ahora = millis();
  if (ahora - ultimoCambioBoton > DEBOUNCE_MS) {
    systemOn = !systemOn;
    ultimoCambioBoton = ahora;
  }
}

ISR(TIMER2_COMPA_vect) {
  static uint8_t contador = 0;
  contador++;
  if (contador >= 125) {
    contador = 0;
    tickReady = true;
    segundosSistema++;
  }
}

ISR(PCINT0_vect) {
  unsigned long ahora = millis();
  if (ahora - ultimoCambioFinCarrera > DEBOUNCE_FIN_CARRERA_MS) {
    actualizarEspaciosDisponibles();
    ultimoCambioFinCarrera = ahora;
  }
}
