from pymongo import MongoClient, ASCENDING, DESCENDING
from pymongo.errors import PyMongoError
from src.config import config
from src.logger import get_logger

log = get_logger("db")


class Conexion:
    def __init__(self):
        self._conectado = False
        try:
            self.client = MongoClient(config.MONGO_URI, serverSelectionTimeoutMS=3000, tz_aware=True)
            self.client.admin.command("ping")
            self.db = self.client[config.MONGO_DB_NAME]

            self.lecturas = self.db["lecturas"]
            self.alarmas = self.db["alarmas"]
            self.lotes = self.db["lotes"]
            self.operadores = self.db["operadores"]
            self.aperturas_puerta = self.db["aperturas_puerta"]

            self._crear_indices()
            self._conectado = True
            log.info("Conexión a MongoDB establecida (%s)", config.MONGO_DB_NAME)
        except PyMongoError as exc:
            log.error("Mongo no disponible, modo degradado: %s", exc)

    def _crear_indices(self):
        self.lecturas.create_index([("timestamp", DESCENDING)])
        self.alarmas.create_index([("inicio", DESCENDING)])
        self.alarmas.create_index([("activa", ASCENDING)])
        self.aperturas_puerta.create_index([("timestamp", DESCENDING)])
        self.aperturas_puerta.create_index([("id_operador", ASCENDING)])
        self.operadores.create_index([("id_operador", ASCENDING)], unique=True)