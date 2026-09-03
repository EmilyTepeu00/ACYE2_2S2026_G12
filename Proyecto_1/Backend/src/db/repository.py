from datetime import datetime, timezone
from pymongo import DESCENDING, ASCENDING
from pymongo.errors import PyMongoError

from src.db.connection import Conexion
from src.config import config
from src.logger import get_logger

log = get_logger("db.repo")


def _ahora():
    return datetime.now(timezone.utc)


class Database:
    def __init__(self):
        self._conn = Conexion()

    @property
    def disponible(self) -> bool:
        return self._conn._conectado

    def estado(self) -> dict:
        return {
            "conectado": self.disponible,
            "uri": config.MONGO_URI,
            "nombre_base": config.MONGO_DB_NAME,
        }

    def _ejecutar(self, fn, default=None):
        if not self.disponible:
            return default
        try:
            return fn()
        except PyMongoError as exc:
            log.error("Error en operación de Mongo: %s", exc)
            return default

    # LECTURAS
    def guardar_lectura(self, lectura: dict):
        lectura.setdefault("timestamp", _ahora())
        lectura.setdefault("node_id", config.NODE_ID)
        return self._ejecutar(lambda: self._conn.lecturas.insert_one(lectura))

    def obtener_ultima_lectura(self):
        return self._ejecutar(
            lambda: self._conn.lecturas.find_one({}, sort=[("timestamp", DESCENDING)])
        )

    def obtener_historial(self, limit: int = 100, desde=None, hasta=None):
        filtro = {}
        if desde or hasta:
            filtro["timestamp"] = {}
            if desde: filtro["timestamp"]["$gte"] = desde
            if hasta: filtro["timestamp"]["$lte"] = hasta
        return self._ejecutar(
            lambda: list(self._conn.lecturas.find(filtro, sort=[("timestamp", DESCENDING)], limit=limit)),
            default=[],
        )

    def obtener_lecturas_rango(self, desde, hasta):
        filtro = {"timestamp": {"$gte": desde, "$lte": hasta}}
        return self._ejecutar(
            lambda: list(self._conn.lecturas.find(filtro, sort=[("timestamp", ASCENDING)])),
            default=[],
        )

    def estadisticas_rango(self, desde, hasta):
        def _query():
            pipeline = [
                {"$match": {"timestamp": {"$gte": desde, "$lte": hasta}}},
                {"$group": {
                    "_id": None,
                    "temp_min": {"$min": "$temperatura"},
                    "temp_max": {"$max": "$temperatura"},
                    "temp_prom": {"$avg": "$temperatura"},
                    "hum_min": {"$min": "$humedad"},
                    "hum_max": {"$max": "$humedad"},
                    "hum_prom": {"$avg": "$humedad"},
                    "lecturas_totales": {"$sum": 1},
                }},
            ]
            resultado = list(self._conn.lecturas.aggregate(pipeline))
            if not resultado:
                return None
            r = resultado[0]
            r.pop("_id")
            return r
        return self._ejecutar(_query)

    # ALARMAS
    def abrir_alarma(self, alarma: dict):
        alarma.setdefault("inicio", _ahora())
        alarma.setdefault("fin", None)
        alarma.setdefault("duracion_segundos", None)
        alarma.setdefault("activa", True)
        alarma.setdefault("node_id", config.NODE_ID)

        def _query():
            result = self._conn.alarmas.insert_one(alarma)
            alarma["_id"] = result.inserted_id
            return alarma
        return self._ejecutar(_query)

    def cerrar_alarma(self, alarma_id, mensaje: str = None):
        def _query():
            doc = self._conn.alarmas.find_one({"_id": alarma_id})
            if not doc:
                return None
            fin = _ahora()
            duracion = (fin - doc["inicio"]).total_seconds()
            self._conn.alarmas.update_one(
                {"_id": alarma_id},
                {"$set": {"activa": False, "fin": fin,
                          "duracion_segundos": duracion, "mensaje_resolucion": mensaje}},
            )
            return self._conn.alarmas.find_one({"_id": alarma_id})
        return self._ejecutar(_query)

    def obtener_alarma_activa(self):
        return self._ejecutar(lambda: self._conn.alarmas.find_one({"activa": True}))

    def obtener_alarmas_recientes(self, limit: int = 50):
        return self._ejecutar(
            lambda: list(self._conn.alarmas.find({}, sort=[("inicio", DESCENDING)], limit=limit)),
            default=[],
        )

    def obtener_alarmas_rango(self, desde, hasta):
        filtro = {"inicio": {"$gte": desde, "$lte": hasta}}
        return self._ejecutar(
            lambda: list(self._conn.alarmas.find(filtro, sort=[("inicio", DESCENDING)])),
            default=[],
        )

    # LOTES
    def crear_lote(self, lote: dict):
        lote.setdefault("fecha_ingreso", _ahora())
        lote.setdefault("estado", "incubando")
        def _query():
            result = self._conn.lotes.insert_one(lote)
            lote["_id"] = result.inserted_id
            return lote
        return self._ejecutar(_query)

    def listar_lotes(self):
        return self._ejecutar(
            lambda: list(self._conn.lotes.find({}, sort=[("fecha_ingreso", DESCENDING)])),
            default=[],
        )

    def obtener_lote(self, lote_id):
        return self._ejecutar(lambda: self._conn.lotes.find_one({"_id": lote_id}))

    def actualizar_lote(self, lote_id, cambios: dict):
        return self._ejecutar(lambda: self._conn.lotes.update_one({"_id": lote_id}, {"$set": cambios}))

    def eliminar_lote(self, lote_id):
        return self._ejecutar(lambda: self._conn.lotes.delete_one({"_id": lote_id}))

    def estadisticas_por_lote(self, lote_id):
        def _query():
            pipeline = [
                {"$match": {"lote_id": lote_id}},
                {"$group": {
                    "_id": None,
                    "temp_min": {"$min": "$temperatura"},
                    "temp_max": {"$max": "$temperatura"},
                    "temp_prom": {"$avg": "$temperatura"},
                    "hum_min": {"$min": "$humedad"},
                    "hum_max": {"$max": "$humedad"},
                    "hum_prom": {"$avg": "$humedad"},
                }},
            ]
            resultado = list(self._conn.lecturas.aggregate(pipeline))
            if not resultado:
                return None
            r = resultado[0]
            r.pop("_id")
            return r
        return self._ejecutar(_query)
    
    # OPERADORES
    def crear_operador(self, operador: dict):
        operador.setdefault("activo", True)
        operador.setdefault("fecha_registro", _ahora())
        return self._ejecutar(lambda: self._conn.operadores.insert_one(operador))

    def listar_operadores(self):
        return self._ejecutar(lambda: list(self._conn.operadores.find({})), default=[])

    def obtener_operador(self, id_operador: str):
        return self._ejecutar(lambda: self._conn.operadores.find_one({"id_operador": id_operador}))

    def actualizar_operador(self, id_operador: str, cambios: dict):
        return self._ejecutar(
            lambda: self._conn.operadores.update_one({"id_operador": id_operador}, {"$set": cambios})
        )

    def eliminar_operador(self, id_operador: str):
        return self._ejecutar(lambda: self._conn.operadores.delete_one({"id_operador": id_operador}))

    # PUERTA
    def registrar_apertura(self, evento: dict):
        evento.setdefault("timestamp", _ahora())
        evento.setdefault("node_id", config.NODE_ID)
        def _query():
            result = self._conn.aperturas_puerta.insert_one(evento)
            evento["_id"] = result.inserted_id
            return evento
        return self._ejecutar(_query)

    def listar_aperturas(self, limit: int = 100, id_operador: str = None, desde=None, hasta=None):
        filtro = {}
        if id_operador:
            filtro["id_operador"] = id_operador
        if desde or hasta:
            filtro["timestamp"] = {}
            if desde: filtro["timestamp"]["$gte"] = desde
            if hasta: filtro["timestamp"]["$lte"] = hasta
        return self._ejecutar(
            lambda: list(self._conn.aperturas_puerta.find(filtro, sort=[("timestamp", DESCENDING)], limit=limit)),
            default=[],
        )

    def resumen_puerta(self, desde=None, hasta=None, id_operador: str = None):
        def _query():
            filtro = {}
            if id_operador:
                filtro["id_operador"] = id_operador
            if desde or hasta:
                filtro["timestamp"] = {}
                if desde: filtro["timestamp"]["$gte"] = desde
                if hasta: filtro["timestamp"]["$lte"] = hasta

            pipeline = [
                {"$match": filtro},
                {"$group": {
                    "_id": "$id_operador",
                    "veces_abierta": {"$sum": {"$cond": [{"$eq": ["$accion", "abrir"]}, 1, 0]}},
                    "veces_cerrada": {"$sum": {"$cond": [{"$eq": ["$accion", "cerrar"]}, 1, 0]}},
                    "huevos_ingresados": {"$sum": {"$ifNull": ["$huevos_ingresados", 0]}},
                    "huevos_retirados": {"$sum": {"$ifNull": ["$huevos_retirados", 0]}},
                }},
            ]
            filas = list(self._conn.aperturas_puerta.aggregate(pipeline))
            por_operador = [
                {"id_operador": f["_id"], "veces_abierta": f["veces_abierta"],
                 "veces_cerrada": f["veces_cerrada"], "huevos_ingresados": f["huevos_ingresados"],
                 "huevos_retirados": f["huevos_retirados"]}
                for f in filas
            ]
            return {
                "veces_abierta": sum(o["veces_abierta"] for o in por_operador),
                "veces_cerrada": sum(o["veces_cerrada"] for o in por_operador),
                "huevos_ingresados": sum(o["huevos_ingresados"] for o in por_operador),
                "huevos_retirados": sum(o["huevos_retirados"] for o in por_operador),
                "por_operador": por_operador,
            }
        return self._ejecutar(_query)


db = Database()