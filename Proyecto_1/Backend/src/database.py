import sys
import threading
import time
from datetime import datetime, timedelta, timezone

from pymongo import ASCENDING, DESCENDING, MongoClient
from pymongo.errors import PyMongoError

from src.config import config
from src.logger import get_logger

log = get_logger("db")


def _ahora() -> datetime:
    return datetime.now(timezone.utc)


def _rango_dia(dia: datetime):
    inicio = dia.replace(hour=0, minute=0, second=0, microsecond=0)
    fin = inicio + timedelta(days=1) - timedelta(microseconds=1)
    return inicio, fin


class Database:
    def __init__(self):
        self.client = None
        self.db = None
        self.lecturas = None
        self.lotes = None
        self.alarmas = None
        self.operadores = None
        self.aperturas = None
        self._disponible = False
        self._lock = threading.Lock()
        self._reintento_activo = False

        if not self._conectar():
            if config.MONGO_REQUIRED:
                log.critical(
                    "MONGO_REQUIRED=true y no hay base de datos disponible. Se aborta."
                )
                sys.exit(1)
            log.warning(
                "Backend en modo degradado: sin persistencia. "
                "Se reintentará la conexión cada %.0f s.",
                config.MONGO_RECONNECT_DELAY,
            )
            self._lanzar_reintento()

    # Conexión
    def _conectar(self) -> bool:
        try:
            client = MongoClient(config.MONGO_URI, serverSelectionTimeoutMS=3000)
            client.admin.command("ping")
        except PyMongoError as exc:
            log.error("No se pudo conectar a MongoDB: %s", exc)
            return False

        self.client = client
        self.db = client[config.MONGO_DB_NAME]
        self.lecturas = self.db["lecturas"]
        self.lotes = self.db["lotes"]
        self.alarmas = self.db["alarmas"]
        self.operadores = self.db["operadores"]
        self.aperturas = self.db["aperturas_puerta"]

        try:
            self.lecturas.create_index([("timestamp", DESCENDING)])
            self.alarmas.create_index([("inicio", DESCENDING)])
            self.alarmas.create_index([("activa", ASCENDING)])
            self.aperturas.create_index([("timestamp", DESCENDING)])
            self.aperturas.create_index([("id_operador", ASCENDING)])
            self.operadores.create_index([("id_operador", ASCENDING)], unique=True)
        except PyMongoError as exc:
            log.warning("No se pudieron crear todos los índices: %s", exc)

        self._disponible = True
        log.info("Conexión a MongoDB establecida (%s)", config.MONGO_DB_NAME)
        return True

    def _lanzar_reintento(self):
        if self._reintento_activo:
            return
        self._reintento_activo = True

        def _loop():
            while not self._disponible:
                time.sleep(config.MONGO_RECONNECT_DELAY)
                log.info("Reintentando conexión a MongoDB...")
                if self._conectar():
                    log.info("Persistencia restablecida.")
                    break
            self._reintento_activo = False

        threading.Thread(target=_loop, name="MongoReconnect", daemon=True).start()

    @property
    def disponible(self) -> bool:
        return self._disponible

    def estado(self) -> dict:
        return {
            "conectado": self._disponible,
            "uri": config.MONGO_URI.split("@")[-1],
            "base": config.MONGO_DB_NAME,
        }

    def _guard(self, valor_por_defecto=None):
        """Devuelve True si hay base; si no, loguea una vez y devuelve False."""
        if not self._disponible:
            log.debug("Operación de base omitida: sin conexión.")
            return False
        return True

    # Lecturas
    def guardar_lectura(self, lectura: dict):
        if not self._guard():
            return None
        try:
            return self.lecturas.insert_one(dict(lectura)).inserted_id
        except PyMongoError as exc:
            log.error("Error al guardar lectura: %s", exc)
            self._marcar_caida(exc)
            return None

    def obtener_ultima_lectura(self):
        if not self._guard():
            return None
        try:
            docs = list(
                self.lecturas.find({}, sort=[("timestamp", DESCENDING)], limit=1)
            )
            return docs[0] if docs else None
        except PyMongoError as exc:
            log.error("Error al obtener última lectura: %s", exc)
            return None

    def obtener_historial(self, limit: int = 100, desde=None, hasta=None):
        if not self._guard():
            return []
        filtro = self._filtro_rango("timestamp", desde, hasta)
        try:
            return list(
                self.lecturas.find(
                    filtro, sort=[("timestamp", DESCENDING)], limit=limit
                )
            )
        except PyMongoError as exc:
            log.error("Error al obtener historial: %s", exc)
            return []

    def obtener_lecturas_del_dia(self, dia: datetime):
        inicio, fin = _rango_dia(dia)
        return self.obtener_lecturas_rango(inicio, fin)

    def obtener_lecturas_rango(self, desde: datetime, hasta: datetime):
        if not self._guard():
            return []
        try:
            return list(
                self.lecturas.find(
                    {"timestamp": {"$gte": desde, "$lte": hasta}},
                    sort=[("timestamp", DESCENDING)],
                )
            )
        except PyMongoError as exc:
            log.error("Error al obtener lecturas por rango: %s", exc)
            return []

    def estadisticas_rango(self, desde: datetime, hasta: datetime):
        """Mínimo, máximo y promedio de temperatura y humedad"""
        if not self._guard():
            return None
        pipeline = [
            {"$match": {"timestamp": {"$gte": desde, "$lte": hasta}}},
            {
                "$group": {
                    "_id": None,
                    "temp_min": {"$min": "$temperatura"},
                    "temp_max": {"$max": "$temperatura"},
                    "temp_prom": {"$avg": "$temperatura"},
                    "hum_min": {"$min": "$humedad"},
                    "hum_max": {"$max": "$humedad"},
                    "hum_prom": {"$avg": "$humedad"},
                    "lecturas_totales": {"$sum": 1},
                }
            },
        ]
        try:
            resultado = list(self.lecturas.aggregate(pipeline))
        except PyMongoError as exc:
            log.error("Error al calcular estadísticas: %s", exc)
            return None
        if not resultado:
            return None
        doc = resultado[0]
        doc.pop("_id", None)
        return doc

    # Lotes
    def crear_lote(self, lote: dict):
        if not self._guard():
            return None
        lote = dict(lote)
        lote.setdefault("fecha_ingreso", _ahora())
        result = self.lotes.insert_one(lote)
        lote["_id"] = getattr(result, "inserted_id", None)
        return lote

    def listar_lotes(self):
        if not self._guard():
            return []
        try:
            return list(self.lotes.find({}, sort=[("fecha_ingreso", DESCENDING)]))
        except PyMongoError as exc:
            log.error("Error al listar lotes: %s", exc)
            return []

    def obtener_lote(self, lote_id):
        if not self._guard():
            return None
        return self.lotes.find_one({"_id": lote_id})

    def actualizar_lote(self, lote_id, cambios: dict):
        if not self._guard():
            return None
        return self.lotes.update_one({"_id": lote_id}, {"$set": cambios})

    def eliminar_lote(self, lote_id):
        if not self._guard():
            return None
        return self.lotes.delete_one({"_id": lote_id})

    def contar_lotes_activos(self):
        if not self._guard():
            return 0
        return self.lotes.count_documents({"estado": "incubando"})

    # Alarmas con ciclo de vida
    def abrir_alarma(self, alarma: dict):
        """Registra el inicio de una condición crítica y devuelve el documento."""
        if not self._guard():
            return None
        doc = dict(alarma)
        doc.setdefault("inicio", _ahora())
        doc.setdefault("timestamp", doc["inicio"])
        doc["fin"] = None
        doc["duracion_segundos"] = None
        doc["activa"] = True
        try:
            doc["_id"] = self.alarmas.insert_one(doc).inserted_id
            return doc
        except PyMongoError as exc:
            log.error("Error al registrar alarma: %s", exc)
            return None

    def cerrar_alarma(self, alarma_id, mensaje_resolucion: str = None):
        """Cierra la alarma abierta y calcula su duración."""
        if not self._guard() or alarma_id is None:
            return None
        try:
            doc = self.alarmas.find_one({"_id": alarma_id})
            if not doc:
                return None
            inicio = doc.get("inicio") or doc.get("timestamp") or _ahora()
            if inicio.tzinfo is None:
                inicio = inicio.replace(tzinfo=timezone.utc)
            fin = _ahora()
            cambios = {
                "fin": fin,
                "duracion_segundos": round((fin - inicio).total_seconds(), 2),
                "activa": False,
            }
            if mensaje_resolucion:
                cambios["mensaje_resolucion"] = mensaje_resolucion
            self.alarmas.update_one({"_id": alarma_id}, {"$set": cambios})
            doc.update(cambios)
            return doc
        except PyMongoError as exc:
            log.error("Error al cerrar alarma: %s", exc)
            return None

    def obtener_alarma_activa(self):
        if not self._guard():
            return None
        try:
            return self.alarmas.find_one(
                {"activa": True}, sort=[("inicio", DESCENDING)]
            )
        except PyMongoError as exc:
            log.error("Error al buscar alarma activa: %s", exc)
            return None

    def obtener_alarmas_recientes(self, limit: int = 50):
        if not self._guard():
            return []
        try:
            return list(
                self.alarmas.find({}, sort=[("timestamp", DESCENDING)], limit=limit)
            )
        except PyMongoError as exc:
            log.error("Error al obtener alarmas recientes: %s", exc)
            return []

    def obtener_alarmas_del_dia(self, dia: datetime):
        inicio, fin = _rango_dia(dia)
        return self.obtener_alarmas_rango(inicio, fin)

    def obtener_alarmas_rango(self, desde: datetime, hasta: datetime):
        if not self._guard():
            return []
        try:
            return list(
                self.alarmas.find(
                    {"timestamp": {"$gte": desde, "$lte": hasta}},
                    sort=[("timestamp", DESCENDING)],
                )
            )
        except PyMongoError as exc:
            log.error("Error al obtener alarmas por rango: %s", exc)
            return []

    # Operadores
    def crear_operador(self, operador: dict):
        if not self._guard():
            return None
        doc = dict(operador)
        doc.setdefault("fecha_registro", _ahora())
        doc["_id"] = self.operadores.insert_one(doc).inserted_id
        return doc

    def listar_operadores(self):
        if not self._guard():
            return []
        try:
            return list(self.operadores.find({}, sort=[("id_operador", ASCENDING)]))
        except PyMongoError as exc:
            log.error("Error al listar operadores: %s", exc)
            return []

    def obtener_operador(self, id_operador: str):
        if not self._guard():
            return None
        return self.operadores.find_one({"id_operador": id_operador})

    def actualizar_operador(self, id_operador: str, cambios: dict):
        if not self._guard():
            return None
        return self.operadores.update_one(
            {"id_operador": id_operador}, {"$set": cambios}
        )

    def eliminar_operador(self, id_operador: str):
        if not self._guard():
            return None
        return self.operadores.delete_one({"id_operador": id_operador})

    # Aperturas de puerta
    def registrar_apertura(self, evento: dict):
        if not self._guard():
            return None
        doc = dict(evento)
        doc.setdefault("timestamp", _ahora())
        try:
            doc["_id"] = self.aperturas.insert_one(doc).inserted_id
            return doc
        except PyMongoError as exc:
            log.error("Error al registrar evento de puerta: %s", exc)
            self._marcar_caida(exc)
            return None

    def listar_aperturas(
        self, limit: int = 100, id_operador=None, desde=None, hasta=None
    ):
        if not self._guard():
            return []
        filtro = self._filtro_rango("timestamp", desde, hasta)
        if id_operador:
            filtro["id_operador"] = id_operador
        try:
            return list(
                self.aperturas.find(
                    filtro, sort=[("timestamp", DESCENDING)], limit=limit
                )
            )
        except PyMongoError as exc:
            log.error("Error al listar aperturas: %s", exc)
            return []

    def resumen_puerta(self, desde: datetime, hasta: datetime, id_operador=None):
        """Conteo de aperturas/cierres y saldo de huevos"""
        if not self._guard():
            return {
                "veces_abierta": 0,
                "veces_cerrada": 0,
                "huevos_ingresados": 0,
                "huevos_retirados": 0,
                "por_operador": [],
            }
        match = {"timestamp": {"$gte": desde, "$lte": hasta}}
        if id_operador:
            match["id_operador"] = id_operador

        pipeline = [
            {"$match": match},
            {
                "$group": {
                    "_id": "$id_operador",
                    "aperturas": {
                        "$sum": {"$cond": [{"$eq": ["$accion", "abrir"]}, 1, 0]}
                    },
                    "cierres": {
                        "$sum": {"$cond": [{"$eq": ["$accion", "cerrar"]}, 1, 0]}
                    },
                    "ingresados": {
                        "$sum": {
                            "$cond": [
                                {"$gt": ["$huevos_delta", 0]},
                                "$huevos_delta",
                                0,
                            ]
                        }
                    },
                    "retirados": {
                        "$sum": {
                            "$cond": [
                                {"$lt": ["$huevos_delta", 0]},
                                {"$abs": "$huevos_delta"},
                                0,
                            ]
                        }
                    },
                }
            },
            {"$sort": {"_id": ASCENDING}},
        ]
        try:
            grupos = list(self.aperturas.aggregate(pipeline))
        except PyMongoError as exc:
            log.error("Error al resumir eventos de puerta: %s", exc)
            grupos = []

        resumen = {
            "veces_abierta": sum(g["aperturas"] for g in grupos),
            "veces_cerrada": sum(g["cierres"] for g in grupos),
            "huevos_ingresados": sum(g["ingresados"] for g in grupos),
            "huevos_retirados": sum(g["retirados"] for g in grupos),
            "por_operador": [
                {
                    "id_operador": g["_id"] or "desconocido",
                    "veces_abierta": g["aperturas"],
                    "veces_cerrada": g["cierres"],
                    "huevos_ingresados": g["ingresados"],
                    "huevos_retirados": g["retirados"],
                }
                for g in grupos
            ],
        }
        return resumen

    # Utilidades internas
    @staticmethod
    def _filtro_rango(campo: str, desde, hasta):
        filtro = {}
        rango = {}
        if desde is not None:
            rango["$gte"] = desde
        if hasta is not None:
            rango["$lte"] = hasta
        if rango:
            filtro[campo] = rango
        return filtro

    def _marcar_caida(self, exc):
        """Si la base se cae en ejecucion, vuelve a modo degradado y reintenta."""
        from pymongo.errors import AutoReconnect, ServerSelectionTimeoutError

        if isinstance(exc, (AutoReconnect, ServerSelectionTimeoutError)):
            self._disponible = False
            log.warning("Se perdió la conexión con MongoDB. Modo degradado activo.")
            self._lanzar_reintento()


db = Database()
