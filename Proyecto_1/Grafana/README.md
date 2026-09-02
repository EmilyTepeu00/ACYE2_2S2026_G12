# Grafana

Carpeta montada por `infra/docker-compose.yml` en `/etc/grafana/provisioning`.

- `provisioning/datasources/*.yml` — datasource MQTT (`grafana-mqtt-datasource`,
  se instala solo vía `GF_INSTALL_PLUGINS`) y datasource de la base de datos.
  Dentro de la red de Docker los host son `mosquitto:1883` y `mongo:27017`.
- `provisioning/dashboards/*.yml` más los `.json` exportados — para que los
  paneles aparezcan solos al levantar, sin importarlos a mano.
