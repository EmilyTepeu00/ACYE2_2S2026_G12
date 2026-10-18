# Backend Fase 3: MQTT, MongoDB y energía

El backend recibe los mensajes bajo `smartegg/{node_id}/#`, persiste los eventos de Fase 3 y publica estado de bloqueo, consumo y alarmas. El lector serial del backend no se inicia en esta fase; la entrada de datos debe llegar por MQTT desde el puente o el nodo WiFi.

## Topics consumidos

Todos los mensajes de aplicación usan objetos JSON UTF-8. El backend acepta `timestamp` ISO-8601 o epoch; si no viene, asigna la hora UTC de recepción. El `node_id` del topic es la fuente de verdad; si no coincide con el del payload, se registra el dato recibido y se usa el del topic. Para lecturas completas se aceptan `temperatura`/`humedad` o los alias `temp`/`hum`; temperaturas fuera de -40 a 100 °C y humedades fuera de 0 a 100 % se descartan.

| Topic | Campos esperados | Persistencia / acción |
| --- | --- | --- |
| `sensores/lectura` | `temperatura` (o `temp`), `humedad` (o `hum`), estado y `timestamp` | Colección `lecturas`; publica alarma si `alarma` es verdadero. También integra energía si la lectura trae estados de actuadores. |
| `actuadores/estado` | `calefaccion`, `ventilacion`, `rotacion` (booleanos); también acepta el objeto `actuadores` | Guarda el estado y actualiza energía. |
| `ml/anomalia` | `anomalia` o `es_anomalia`, puntaje y detalles | Colección `ml_anomalias`; si es anómalo publica `alarmas/critica`. |
| `vision/resultado` | `clase`, `confianza` | Colección `vision_resultados`; aplica la política de bloqueo. |
| `sistema/cmd` | `accion`: `iniciar`, `detener` o `desbloquear` | Guarda el comando; inicia/detiene ciclo o procesa desbloqueo. |
| `actuadores/cmd` | actuador y acción | Guarda el comando para trazabilidad. |
| `status` | estado de conexión del nodo | Colección `mqtt_eventos`. |

Los mensajes retenidos de sensores se consideran el último snapshot conocido y no se insertan como nuevas muestras históricas al reiniciar o reconectar el backend. Los estados retenidos de actuadores sí se procesan para restaurar el estado de energía. Los fotogramas `camara/frame` no se guardan en MongoDB porque son binarios y el resultado procesado llega por `vision/resultado`.

## Topics publicados

- `sistema/estado`: estado vigente con `estado`, `bloqueado`, `ciclo_activo`, `motivo` y `timestamp`. Se publica retenido para que el nodo y la página recuperen el bloqueo al reconectarse.
- `energia/consumo`: `potencia_actual_w`, `energia_kwh`, `kwh_por_actuador`, `actuadores_encendidos` y límite configurado.
- `alarmas/critica`: alarmas de umbral, ML, visión o consumo.

Ejemplo de desbloqueo aceptado:

```json
{
  "accion": "desbloquear",
  "autorizado": true,
  "rol": "administrador"
}
```

El rol debe estar en `SYSTEM_UNLOCK_ROLES`. El mensaje JSON por sí solo no prueba la identidad del emisor: la configuración actual de Mosquitto permite acceso anónimo, por lo que Integrante 4 debe exigir autenticación y limitar con ACL quién publica en `sistema/cmd` antes de exponer el broker. No usar este estado como una frontera de seguridad mientras siga habilitado el acceso anónimo.

## Política de bloqueo

El ciclo inicia con `sistema/cmd` y acción `iniciar`. Si el ciclo está activo, se cuentan los resultados consecutivos de clase `objeto_extrano` cuya confianza sea mayor o igual a `VISION_CONFIDENCE_THRESHOLD`. Una clasificación distinta o por debajo del umbral reinicia el contador. Al alcanzar `VISION_CONSECUTIVE_FRAMES`, se persiste el motivo, se marca el sistema como bloqueado y se publica `sistema/estado` retenido. Un comando `desbloquear` no autorizado se registra como rechazado y no cambia el estado.

Valores iniciales configurables: umbral de confianza `0.80` (también acepta escalas de 0 a 100), tres fotogramas consecutivos y roles `admin,administrador`.

## Cálculo de consumo

En cada nuevo estado de actuadores se integra el estado anterior durante el intervalo transcurrido:

```text
kWh = potencia_W × segundos_encendido / 3 600 000
```

El valor acumulado se guarda por actuador y para el nodo, incluso después de reiniciar el backend. La potencia actual es la suma de los watts configurados para los actuadores encendidos. Al llegar a `ENERGY_LIMIT_KWH` (si es mayor que cero), se publica una sola alarma de consumo por nodo; el umbral actual compara el acumulado histórico y no se reinicia automáticamente por ciclo o por día.

`ENERGY_POWER_WATTS` y `ENERGY_LIMIT_KWH` son valores provisionales para facilitar el arranque. Sustituir las potencias por las medidas reales del prototipo que entregue Integrante 1 y acordar la ventana del límite antes de usar la alerta en la calificación. Si los estados MQTT llegan espaciados, la estimación asume que el estado anterior se mantuvo durante todo el intervalo.

## Colecciones MongoDB

- `lecturas`: telemetría de sensores, compatible con el historial previo.
- `actuadores_estado`, `ml_anomalias`, `vision_resultados`: eventos por tipo.
- `sistema_eventos`: comandos, bloqueos y desbloqueos.
- `estado_sistema`: último estado por `node_id`.
- `energia_consumo`: snapshots publicados de potencia y acumulado.
- `estado_energia`: estado anterior de actuadores y acumulados usado para integrar el siguiente intervalo.
- `mqtt_eventos`: topics auxiliares y estado de conexión.

Las rutas REST históricas quedan para consulta heredada; el control del ciclo y los actuadores de Fase 3 debe viajar por MQTT.
