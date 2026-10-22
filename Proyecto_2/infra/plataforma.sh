#!/usr/bin/env bash
# Maneja la plataforma SmartEgg (Fase 3) sin tener que recordar banderas de Docker.
#
#   ./plataforma.sh todo              arriba + puente y cámara en vivo en otras terminales
#                                     + abre en el navegador el dashboard, Grafana y la página p5.js
#   ./plataforma.sh camara            ventana con la cámara en vivo + detección de visión (vía MQTT)
#   ./plataforma.sh roi               recalibra el recuadro del disco si la cámara se movió
#   ./plataforma.sh arriba            levanta broker, Mongo, backend, ML, visión, Grafana
#                                     y la página p5.js local (puerto 8765)
#   ./plataforma.sh puente [args]     corre el puente Arduino/cámara -> broker (Ctrl+C para cortarlo)
#                                     sin args: PUENTE_SERIAL y CAMARA de .env (def. /dev/ttyACM0 y 0)
#                                     sin hardware: ./plataforma.sh puente --simulate --no-camera
#                                     contra la nube: MQTT_HOST=IP_PUBLICA ./plataforma.sh puente
#   ./plataforma.sh verificar [IP]    comprueba que todo responda (local, o la EC2 si se da la IP)
#   ./plataforma.sh estado            qué contenedores están corriendo
#   ./plataforma.sh logs [servicio]   últimos logs (ej. backend, vision, ml)
#   ./plataforma.sh abajo             apaga todo; el historial (volúmenes) se conserva
#
# En la EC2 se corre con sudo: sudo ./plataforma.sh arriba

set -u
cd "$(dirname "$0")" || exit 1

uso() { sed -n '2,18p' "$0" | sed 's/^# \{0,1\}//'; }

# Lee una variable de .env sin ejecutarlo (instalar_vm.sh guarda los valores entre comillas simples).
val() {
  local v
  v=$(grep -m1 "^$1=" .env 2>/dev/null | cut -d= -f2-)
  v=${v#\'}; v=${v%\'}; v=${v#\"}; v=${v%\"}
  printf '%s' "${v:-${2:-}}"
}

# CAMARA puede ser índice (2) o ruta estable (/dev/v4l/by-id/...): el índice cambia entre arranques.
camara() {
  local c; c=$(val CAMARA 0)
  case $c in /*) c=$(readlink -f "$c"); c=${c#/dev/video} ;; esac
  printf '%s' "$c"
}

WEB_PID=.web.pid

[ -f .env ] || { echo "Falta infra/.env: cp .env.example .env y defina MQTT_PASS"; exit 1; }

case "${1:-}" in

  arriba)
    servicios=$(docker compose config --services)
    # Sin modelo entrenado la imagen de visión no se puede construir (COPY models/).
    if [ ! -f ../vision/models/modelo.onnx ]; then
      echo "AVISO: falta vision/models/modelo.onnx; se levanta todo menos visión (ver vision/README.md)."
      servicios=$(echo "$servicios" | grep -vx vision)
    fi
    # shellcheck disable=SC2086
    docker compose up -d --build $servicios || exit 1

    # `up -d` vuelve apenas los contenedores ARRANCAN, no cuando están listos.
    echo -n "Esperando a que los servicios queden listos"
    for _ in $(seq 1 60); do
      docker compose ps --format '{{.Health}}' | grep -qE 'starting|unhealthy' || break
      echo -n "."
      sleep 2
    done
    echo
    docker compose ps

    # Página p5.js servida en local; en la nube va en el bucket S3 (nube/subir_web_s3.sh).
    if [ ! -f "$WEB_PID" ] || ! kill -0 "$(cat "$WEB_PID")" 2>/dev/null; then
      python3 -m http.server 8765 --directory ../web >/dev/null 2>&1 &
      echo $! > "$WEB_PID"
    fi
    usuario=$(val MQTT_USER smartegg)
    echo
    echo "  Página:  http://localhost:8765/?url=ws://localhost:$(val MQTT_WS_PORT_HOST 9001)&user=$usuario&pass=$(val MQTT_PASS)&node=$(val NODE_ID incubadora-01)"
    echo "  Grafana: http://localhost:$(val GRAFANA_PORT_HOST 3000)/grafana/d/smartegg-fase3"
    echo "  Falta el puente: ./plataforma.sh puente   (o --simulate --no-camera sin hardware)"
    ;;

  puente)
    shift
    # Dos puentes publican fotogramas de cámaras distintas alternados y se pelean el serial.
    if pid=$(pgrep -f 'gateway/bridge\.py'); then
      echo "Ya hay un puente corriendo (PID $pid). Ciérrelo antes (Ctrl+C en su terminal o kill $pid)."
      exit 1
    fi
    [ $# -eq 0 ] && set -- --serial-port "$(val PUENTE_SERIAL /dev/ttyACM0)" --camera "$(camara)"
    py=$(realpath ../gateway)/.venv/bin/python
    [ -x "$py" ] || py=python3
    # Por variables de entorno (bridge.py las lee) para que la clave no aparezca en `ps`.
    export MQTT_USER="${MQTT_USER:-$(val MQTT_USER smartegg)}" MQTT_PASS="${MQTT_PASS:-$(val MQTT_PASS)}"
    export NODE_ID="${NODE_ID:-$(val NODE_ID incubadora-01)}"
    if [ -n "${MQTT_HOST:-}" ]; then
      export MQTT_PORT="${MQTT_PORT:-1883}"
    else
      export MQTT_HOST=localhost MQTT_PORT="${MQTT_PORT:-$(val MQTT_PORT_HOST 1883)}"
    fi
    echo "Puente -> $MQTT_HOST:$MQTT_PORT ($NODE_ID)  $*"
    exec "$py" ../gateway/bridge.py "$@"
    ;;

  todo)
    "$0" arriba || exit 1
    if command -v gnome-terminal >/dev/null; then
      gnome-terminal --title="SmartEgg puente" -- bash -c "'$PWD/plataforma.sh' puente; echo; echo 'Puente detenido.'; exec bash"
      gnome-terminal --title="SmartEgg cámara" -- bash -c "'$PWD/plataforma.sh' camara; exec bash"
      echo "  Puente y cámara en vivo abiertos en otras terminales (Ctrl+C / q para cortarlos)."
    else
      echo "  Abra otras terminales y corra: ./plataforma.sh puente  y  ./plataforma.sh camara"
    fi
    # Dashboard React, Grafana y página p5.js de alarmas.
    if command -v xdg-open >/dev/null; then
      for url in \
        "http://localhost:$(val FRONTEND_PORT_HOST 5173)" \
        "http://localhost:$(val GRAFANA_PORT_HOST 3000)/grafana/d/smartegg-fase3" \
        "http://localhost:8765/?url=ws://localhost:$(val MQTT_WS_PORT_HOST 9001)&user=$(val MQTT_USER smartegg)&pass=$(val MQTT_PASS)&node=$(val NODE_ID incubadora-01)"; do
        xdg-open "$url" >/dev/null 2>&1
      done
    fi
    ;;

  camara)
    py=$(realpath ../vision)/.venv/bin/python
    [ -x "$py" ] || py=python3
    export MQTT_HOST="${MQTT_HOST:-localhost}" MQTT_PORT="${MQTT_PORT:-$(val MQTT_PORT_HOST 1883)}"
    export MQTT_USER="$(val MQTT_USER smartegg)" MQTT_PASS="$(val MQTT_PASS)" NODE_ID="$(val NODE_ID incubadora-01)"
    cd ../vision && exec "$py" ver_camara.py
    ;;

  roi)
    cam=$(camara)  # leer .env antes del cd a ../vision
    if fuser "/dev/video$cam" >/dev/null 2>&1; then
      echo "La cámara está ocupada: cierre el puente (Ctrl+C en su terminal) y vuelva a correr esto."; exit 1
    fi
    echo "Arrastre el recuadro sobre el disco completo (ventana 'modelo' = lo que ve la red) y presione q."
    # --out temporal: si se presiona espacio por error, la foto no entra al dataset.
    (cd ../vision && .venv/bin/python capture_dataset.py --source "$cam" --sesion roi --out "$(mktemp -d)") || exit 1
    python3 -c "
import json; p = '../vision/models/config.json'; c = json.load(open(p))
c['roi'] = [float(v) for v in open('../vision/roi.txt').read().split(',')]
json.dump(c, open(p, 'w'), indent=2); print('ROI nuevo:', c['roi'])"
    docker compose up -d vision >/dev/null && docker compose restart vision >/dev/null && echo "Visión reiniciada con el ROI nuevo. Relance el puente: ./plataforma.sh puente"
    ;;

  verificar)
    ./verificar.sh "${2:-}"
    ;;

  estado)
    docker compose ps -a
    ;;

  logs)
    docker compose logs --tail=60 ${2:+"$2"}
    ;;

  abajo)
    if [ -f "$WEB_PID" ]; then
      kill "$(cat "$WEB_PID")" 2>/dev/null
      rm -f "$WEB_PID"
    fi
    # Sin -v: los volúmenes (Mongo, Grafana, broker) NO se borran.
    docker compose down
    echo
    echo "Volúmenes conservados (el historial NO se borró):"
    docker volume ls --filter name=smartegg --format '  {{.Name}}'
    ;;

  *)
    uso
    exit 1
    ;;
esac
