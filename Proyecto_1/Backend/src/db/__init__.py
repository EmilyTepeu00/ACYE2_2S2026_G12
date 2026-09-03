"""Carpeta reservada a michelle (modelos, migraciones y repositorios).

Cuando esta carpeta tenga los archivos definitivos, el único archivo 
que cambia es: src/serial/persistence.py

Ni el lector serial ni el cliente MQTT se enteran del cambio.
"""

from src.db.repository import db
