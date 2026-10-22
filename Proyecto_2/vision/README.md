# Módulo de visión IA (Integrante 3)

Clasifica cada fotograma de la cámara en **huevo / objeto / vacio** para bloquear el sistema si hay un objeto extraño.

## Flujo
`camara/frame` (JPEG) → OpenCV (decodificar, recortar ROI, redimensionar 224×224, normalizar) → MobileNetV3-small (ONNX) → `vision/resultado`.

## Contrato MQTT
- Suscribe: `smartegg/{id}/camara/frame` — payload: bytes JPEG crudos.
- Publica: `smartegg/{id}/vision/resultado` — JSON:
```json
{"clase":"objeto_extrano","confianza":0.97,"probabilidades":{"huevo":0.02,"objeto_extrano":0.97,"vacio":0.01},
 "umbral":0.9,"objeto_detectado":true,"latencia_ms":18.4,"ts":"2026-10-21T15:00:00+00:00"}
```
`objeto_detectado` = clase objeto_extrano con confianza ≥ umbral. El bloqueo (varios fotogramas seguidos) lo decide el backend.

## Condiciones detectadas
| Clase | Qué es |
|---|---|
| huevo | Uno o más huevos en la incubadora |
| objeto | Cualquier cosa que no sea huevo (provoca bloqueo) |
| vacio | Cámara sin nada |

## Dataset
Fotos reales con la cámara instalada, `dataset/{clase}/{clase}_{sesion}_{n}.jpg`, varias iluminaciones y objetos. _(Completar: cantidad por clase, iluminaciones, enlace.)_

## Entrenamiento y resultados
`python train.py --roi x,y,w,h` → `models/modelo.onnx`, `config.json`, `metrics.json`, `matriz_confusion.png`.
_(Completar: exactitud test, matriz de confusión, tabla de umbrales y umbral elegido.)_

## Ejecución
```bash
pip install -r requirements.txt
MQTT_HOST=... MQTT_USER=... MQTT_PASS=... python service.py
```
Variables: `MQTT_HOST, MQTT_PORT, MQTT_USER, MQTT_PASS, DEVICE_ID (def. +), UMBRAL, EVIDENCE_DIR, EVIDENCE_EVERY`.

## Ejemplos procesados
_(Pegar imágenes de `evidencias/`: frame anotado + ROI procesada.)_
