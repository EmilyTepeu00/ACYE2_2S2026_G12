// SmartEgg – panel interactivo (p5.js + MQTT sobre WebSocket)

// ---- Configuración: editable aquí o por la URL
// Ejemplo: index.html?url=wss://mi-servidor/mqtt&user=web&pass=clave&node=incubadora-01
const Q = new URLSearchParams(location.search);
const CFG = {
  url:    Q.get('url')  || 'ws://localhost:9001',   // en la nube: ws://IP_PUBLICA:PUERTO_WS
  user:   Q.get('user') || '',
  pass:   Q.get('pass') || '',
  prefix: Q.get('prefix') || 'smartegg',
  node:   Q.get('node') || 'incubadora-01'
};
const base = `${CFG.prefix}/${CFG.node}/`;

// Rangos ideales (los mismos de la incubadora)
const RANGO = { t: { min: 30, max: 45, lo: 37, hi: 38 }, h: { min: 0, max: 100, lo: 50, hi: 65 } };

// ---- Estado que se muestra
const S = {
  conn: false, t: null, h: null, cal: false, ven: false, rot: false,
  vis: null, ml: null, en: null,
  sys: { bloqueado: false, ciclo_activo: false, motivo: '' }
};
const $ = id => document.getElementById(id);
const num  = v => { v = Number(v); return Number.isFinite(v) ? v : null; };
const bool = v => v === true || v === 1 || ['1', 'on', 'true', 'ON'].includes(v);

// ---- Mensajes que llegan del broker
function onMsg(topic, buf) {
  const raw = buf.toString();
  let p; try { p = JSON.parse(raw); } catch { p = raw; }
  const obj = (p && typeof p === 'object') ? p : {};

  switch (topic.slice(base.length)) {
    case 'sensores/lectura': {
      const t = num(obj.temperatura ?? obj.temp), h = num(obj.humedad ?? obj.hum);
      if (t !== null) S.t = t;
      if (h !== null) S.h = h;
      break;
    }
    case 'sensores/temperatura': S.t = num(obj.valor ?? p) ?? S.t; break;
    case 'sensores/humedad':     S.h = num(obj.valor ?? p) ?? S.h; break;
    case 'actuadores/estado': {
      const a = obj.actuadores || obj;
      S.cal = bool(a.calefaccion); S.ven = bool(a.ventilacion); S.rot = bool(a.rotacion);
      break;
    }
    case 'vision/resultado': S.vis = { clase: obj.clase, conf: num(obj.confianza) }; break;
    case 'ml/anomalia':      S.ml  = { anom: bool(obj.anomalia ?? obj.es_anomalia) }; break;
    case 'energia/consumo':  S.en  = obj; break;
    case 'sistema/estado': {
      Object.assign(S.sys, obj);
      S.sys.bloqueado = bool(obj.bloqueado) || obj.estado === 'bloqueado';
      S.sys.ciclo_activo = bool(obj.ciclo_activo);
      const m = obj.motivo;
      S.sys.motivo = m && typeof m === 'object'
        ? (m.descripcion || m.mensaje || m.tipo || JSON.stringify(m)) : (m || '');
      break;
    }
    case 'alarmas/critica':
      $('alarma').textContent = 'Última alarma: ' + (obj.mensaje || obj.tipo || raw) +
        ' (' + new Date().toLocaleTimeString('es-GT') + ')';
      break;
  }
  render();
}

// ---- Conexión MQTT sobre WebSocket
const cli = mqtt.connect(CFG.url, {
  username: CFG.user || undefined,
  password: CFG.pass || undefined,
  reconnectPeriod: 3000,
  clientId: 'smartegg-p5-' + Math.random().toString(16).slice(2, 8)
});
cli.on('connect', () => { S.conn = true; cli.subscribe(base + '#', { qos: 1 }); render(); });
cli.on('close',   () => { S.conn = false; render(); });
cli.on('error',   e  => console.error('MQTT:', e.message));
cli.on('message', onMsg);

function pub(sufijo, obj) {
  if (!S.conn) return;
  cli.publish(base + sufijo,
    JSON.stringify({ ...obj, node_id: CFG.node, timestamp: new Date().toISOString() }),
    { qos: 1 });
}

// ---- Controles: todo se envía por MQTT, nunca por API
document.querySelectorAll('[data-sys]').forEach(b =>
  b.onclick = () => pub('sistema/cmd', { accion: b.dataset.sys }));
document.querySelectorAll('[data-act]').forEach(b => b.onclick = () => {
  const enc = { calefaccion: S.cal, ventilacion: S.ven, rotacion: S.rot }[b.dataset.act];
  pub('actuadores/cmd', { actuador: b.dataset.act, accion: enc ? 'off' : 'on' });
});
$('unlock').onclick = () => pub('sistema/cmd', { accion: 'desbloquear', autorizado: true, rol: 'admin' });

// ---- Pintar las tarjetas HTML
function medida(idValor, idMarca, v, r, unidad) {
  const el = $(idValor);
  el.textContent = v === null ? '—' : v.toFixed(1) + ' ' + unidad;
  const ok = v !== null && v >= r.lo && v <= r.hi;
  el.className = 'value' + (v === null ? '' : ok ? ' ok' : ' bad');
  if (v !== null) $(idMarca).style.left = 'calc(' + Math.min(100, Math.max(0, (v - r.min) / (r.max - r.min) * 100)) + '% - 2px)';
}
function chip(id, texto, tipo) { const e = $(id); e.className = 'badge ' + tipo; e.innerHTML = '<i></i>' + texto; }

function render() {
  // conexión
  $('badge').className = 'badge ' + (S.conn ? 'success' : 'neutral');
  $('badgeTxt').textContent = S.conn ? 'Conectado al broker' : 'Sin conexión';
  // mediciones
  medida('vT', 'mT', S.t, RANGO.t, '°C');
  medida('vH', 'mH', S.h, RANGO.h, '%');
  const w = S.en && num(S.en.potencia_actual_w), kwh = S.en && num(S.en.energia_ciclo_kwh);
  $('vW').textContent = w === null || w === undefined ? '—' : w.toFixed(1) + ' W';
  $('vKwh').textContent = 'Energía del ciclo: ' + (kwh === null || kwh === undefined ? '—' : kwh.toFixed(4) + ' kWh');
  // estados
  const v = S.vis;
  if (!v || !v.clase) chip('chVis', 'Visión: sin datos', 'neutral');
  else {
    const pct = v.conf === null ? '' : ' ' + Math.round(v.conf <= 1 ? v.conf * 100 : v.conf) + '%';
    chip('chVis', 'Visión: ' + v.clase.replace('_', ' ') + pct,
      v.clase === 'objeto_extrano' ? 'danger' : v.clase === 'huevo' ? 'success' : 'info');
  }
  chip('chMl', S.ml ? (S.ml.anom ? 'Modelo ML: anomalía' : 'Modelo ML: normal') : 'Modelo ML: sin datos',
    S.ml ? (S.ml.anom ? 'danger' : 'success') : 'neutral');
  chip('chCiclo', S.sys.ciclo_activo ? 'Ciclo en marcha' : 'Ciclo detenido', S.sys.ciclo_activo ? 'success' : 'neutral');
  // controles y bloqueo
  document.querySelectorAll('.ctl').forEach(b => b.disabled = !S.conn || S.sys.bloqueado);
  document.querySelectorAll('[data-act]').forEach(b =>
    b.classList.toggle('on', { calefaccion: S.cal, ventilacion: S.ven, rotacion: S.rot }[b.dataset.act]));
  $('unlock').disabled = !S.conn;
  $('lock').classList.toggle('show', S.sys.bloqueado);
  $('motivo').textContent = S.sys.motivo || '';
}

// Zonas ideales dibujadas en los medidores
function bandas() {
  [['bT', RANGO.t], ['bH', RANGO.h]].forEach(([id, r]) => {
    const a = (r.lo - r.min) / (r.max - r.min) * 100, b = (r.hi - r.min) / (r.max - r.min) * 100;
    $(id).style.left = a + '%'; $(id).style.width = (b - a) + '%';
  });
}
$('nodo').textContent = CFG.node;
bandas(); render();

// ---- Visualización p5.js (solo la incubadora; lo demás es HTML)
function setup() { createCanvas(10, 10).parent('cv'); fit(); textFont('Plus Jakarta Sans'); }
function windowResized() { fit(); }
function fit() { const w = $('cv').clientWidth; resizeCanvas(w, Math.min(440, Math.max(300, w * 0.8))); }

function draw() {
  clear();
  const w = width, h = height;
  const cx = w / 2, cy = h / 2 + 6, R = Math.min(w, h) * 0.3;
  const t = S.t, caliente = t !== null && t > 38, fria = t !== null && t < 37;

  // Cámara: el color cambia con la temperatura
  noStroke();
  fill(caliente ? 'rgba(255,107,107,0.22)' : fria ? 'rgba(94,200,255,0.22)' : 'rgba(61,220,151,0.16)');
  circle(cx, cy, R * 2.5);
  if (S.cal) {   // resplandor de la fuente de calor
    const p = sin(frameCount * 0.08) * 0.5 + 0.5;
    fill(245, 184, 74, 30 + p * 50); circle(cx, cy, R * 2.5 + p * 22);
  }

  // Huevos: giran ±45° mientras el volteo está activo
  const giro = S.rot ? sin(frameCount * 0.02) * QUARTER_PI : 0;
  const clase = S.vis && S.vis.clase;
  for (let i = 0; i < 6; i++) {
    const a = i * TWO_PI / 6 + giro;
    push();
    translate(cx + cos(a) * R * 0.72, cy + sin(a) * R * 0.72);
    rotate(a + HALF_PI);
    if (clase === 'objeto_extrano') { fill('#ff6b6b'); noStroke(); }
    else if (clase === 'vacio')     { noFill(); stroke(124, 132, 163); strokeWeight(2); }
    else                            { fill('#f6efe0'); noStroke(); }
    ellipse(0, 0, R * 0.34, R * 0.44);
    pop();
  }
  noStroke(); fill(76, 107, 255, 90); circle(cx, cy, R * 0.3);

  // Ventilador: aspas giratorias cuando está encendido
  push();
  translate(cx + R * 1.05, cy - R * 1.05);
  rotate(S.ven ? frameCount * 0.3 : 0);
  stroke(S.ven ? '#3ddc97' : '#7c84a3'); strokeWeight(5);
  for (let k = 0; k < 3; k++) { rotate(TWO_PI / 3); line(0, 0, 0, 20); }
  pop();

  // Bloqueo: la escena parpadea en rojo
  if (S.sys.bloqueado) {
    noStroke(); fill(255, 107, 107, 40 + abs(sin(frameCount * 0.1)) * 70); rect(0, 0, w, h);
    fill(255); textAlign(CENTER, CENTER); textStyle(BOLD); textSize(Math.max(22, w * 0.06));
    text('SISTEMA BLOQUEADO', w / 2, h / 2);
  }
}