/*
  puerta.cpp - SmartEgg Proyecto 1 - Integrante 1
*/

#include "puerta.h"
#include "estado_compartido.h"

#include <SPI.h>
#include <MFRC522.h>
#include <string.h>

const int CERRADURA_ANGULO_BLOQUEADA    = 0;
const int CERRADURA_ANGULO_DESBLOQUEADA = 90;

// reemplazar con el UID real de la tarjeta. este es nomas temporal xd
// Mientras siga en {0,0,0,0}, cualquier tarjeta genera
// {"evento":"tarjeta_no_registrada","uid":"..."} para poder aqui.
static const byte UID_TARJETA[4] = {0x00, 0x00, 0x00, 0x00};

enum EstadoCerradura { CERRADURA_TRABADA, CERRADURA_DESTRABADA };

static MFRC522 lector(RFID_SS_PIN, RFID_RST_PIN);
static Servo servoCerradura;

static EstadoCerradura estadoCerradura = CERRADURA_TRABADA;
static int espaciosLibresAlDestrabar = 0;

static int anguloActualCerradura;
static int anguloObjetivoCerradura;

static bool coincideUID(const MFRC522::Uid &uid, const byte *referencia) {
  if (uid.size != 4) return false;
  for (byte i = 0; i < 4; i++) {
    if (uid.uidByte[i] != referencia[i]) return false;
  }
  return true;
}

static void uidAHex(const MFRC522::Uid &uid, char *destino, size_t tamDestino) {
  static const char HEX[] = "0123456789ABCDEF";
  size_t pos = 0;
  for (byte i = 0; i < uid.size && (pos + 2) < tamDestino; i++) {
    destino[pos++] = HEX[(uid.uidByte[i] >> 4) & 0x0F];
    destino[pos++] = HEX[uid.uidByte[i] & 0x0F];
  }
  destino[pos] = '\0';
}

static void cerraduraPasoSuave() {
  if (anguloActualCerradura == anguloObjetivoCerradura) return;
  if (anguloActualCerradura < anguloObjetivoCerradura) anguloActualCerradura++;
  else anguloActualCerradura--;
  servoCerradura.write(anguloActualCerradura);
}

void puertaInit() {
  SPI.begin();
  lector.PCD_Init();

  servoCerradura.attach(CERRADURA_SERVO_PIN);
  servoCerradura.write(CERRADURA_ANGULO_BLOQUEADA);
  anguloActualCerradura   = CERRADURA_ANGULO_BLOQUEADA;
  anguloObjetivoCerradura = CERRADURA_ANGULO_BLOQUEADA;
}

void puertaActualizar() {
  cerraduraPasoSuave();

  if (!(lector.PICC_IsNewCardPresent() && lector.PICC_ReadCardSerial())) {
    return;
  }

  if (coincideUID(lector.uid, UID_TARJETA)) {
    if (estadoCerradura == CERRADURA_TRABADA) {
      anguloObjetivoCerradura = CERRADURA_ANGULO_DESBLOQUEADA;
      estadoCerradura = CERRADURA_DESTRABADA;
      espaciosLibresAlDestrabar = estadoLeer().espaciosLibres;

      estadoSetPuertaAbierta(true);
      estadoSetOperadorActual("OP1");
      estadoNotificarEventoPuerta("abrir", "OP1", "rfid", 0);
    } else {
      anguloObjetivoCerradura = CERRADURA_ANGULO_BLOQUEADA;
      estadoCerradura = CERRADURA_TRABADA;

      int huevosDelta = espaciosLibresAlDestrabar - estadoLeer().espaciosLibres;

      estadoSetPuertaAbierta(false);
      estadoSetOperadorActual("");
      estadoNotificarEventoPuerta("cerrar", "OP1", "rfid", huevosDelta);
    }
  } else {
    char uidHex[21];
    uidAHex(lector.uid, uidHex, sizeof(uidHex));
    estadoNotificarTarjetaNoRegistrada(uidHex);
  }

  lector.PICC_HaltA();
  lector.PCD_StopCrypto1();
}
