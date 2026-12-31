import os
import json
import sqlite3
from flask import Flask, jsonify, render_template_string
import paho.mqtt.client as mqtt

MQTT_BROKER = "localhost"
MQTT_PORT = 8883
MQTT_TOPIC = "hushhub/#"
MQTT_USER = "dashboard_sub"
MQTT_PASS = os.environ["MQTT_PASS"]
USE_TLS = True
CA_CERT = "/tmp/hushhub_certs/ca.crt"

DB_PATH = "/home/user1/hushhub.db"
NOISE_ALERT_THRESHOLD = 65

def init_db():
    conn = sqlite3.connect(DB_PATH)
    conn.execute("""
        CREATE TABLE IF NOT EXISTS readings (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            seq INTEGER,
            noise INTEGER,
            pir INTEGER,
            moving_avg REAL,
            alert INTEGER,
            timestamp_utc TEXT
        )
    """)
    conn.commit()
    conn.close()

def on_message(client, userdata, msg):
    try:
        data = json.loads(msg.payload.decode("utf-8"))
        seq = data.get("seq", 0)
        noise = int(data.get("noise", 0))
        pir = int(data.get("pir", 0))
        ts = data.get("timestamp_utc", "")

        conn = sqlite3.connect(DB_PATH)

        rows = conn.execute("SELECT noise FROM readings ORDER BY id DESC LIMIT 2").fetchall()
        recent = [r[0] for r in rows] + [noise]
        m_avg = round(sum(recent) / len(recent), 1)
        alert = 1 if m_avg >= NOISE_ALERT_THRESHOLD else 0

        conn.execute(
            "INSERT INTO readings (seq, noise, pir, moving_avg, alert, timestamp_utc) VALUES (?, ?, ?, ?, ?, ?)",
            (seq, noise, pir, m_avg, alert, ts),
        )
        conn.commit()
        conn.close()
        print(f"[DB Saved] noise={noise}, avg={m_avg}, pir={pir}, alert={alert}")
    except Exception as e:
        print(f"[Error] {e}")

init_db()

mqtt_client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="hushhub-dashboard")
if MQTT_USER:
    mqtt_client.username_pw_set(MQTT_USER, MQTT_PASS)
if USE_TLS:
    mqtt_client.tls_set(ca_certs=CA_CERT)
mqtt_client.on_message = on_message
mqtt_client.connect(MQTT_BROKER, MQTT_PORT, 60)
mqtt_client.subscribe(MQTT_TOPIC)
mqtt_client.loop_start()

app = Flask(__name__)

HTML = """
<!DOCTYPE html>
<html>
<head>
  <title>HushHub Live Dashboard</title>
  <script src="https://cdn.jsdelivr.net/npm/chart.js"></script>
  <style>
    body { font-family: Arial; margin: 20px; background: #f4f6f9; }
    .cards { display: flex; gap: 20px; margin-bottom: 20px; }
    .card { background: #fff; padding: 20px; border-radius: 8px; flex: 1; box-shadow: 0 2px 5px rgba(0,0,0,0.1); }
    .val { font-size: 32px; font-weight: bold; }
    .alert { color: red; } .ok { color: green; }
  </style>
</head>
<body>
  <h2>HushHub: Study Area Noise Monitor</h2>
  <div class="cards">
    <div class="card"><div>Current Noise (dB)</div><div id="noise" class="val">--</div></div>
    <div class="card"><div>3-Point Moving Avg</div><div id="avg" class="val">--</div></div>
    <div class="card"><div>Occupancy (PIR)</div><div id="pir" class="val">--</div></div>
    <div class="card"><div>Status / Rule Alert</div><div id="status" class="val">--</div></div>
  </div>
  <div class="card"><canvas id="noiseChart" height="90"></canvas></div>
  <script>
    const ctx = document.getElementById('noiseChart').getContext('2d');
    const chart = new Chart(ctx, {
      type: 'line',
      data: { labels: [], datasets: [
        { label: 'Noise Level', data: [], borderColor: 'blue', tension: 0.2 },
        { label: 'Moving Avg', data: [], borderColor: 'orange', tension: 0.2 }
      ]}
    });
    async function refresh() {
      const res = await fetch('/api/data');
      const rows = await res.json();
      if (!rows.length) return;
      const latest = rows[rows.length - 1];
      document.getElementById('noise').innerText = latest.noise;
      document.getElementById('avg').innerText = latest.moving_avg;
      document.getElementById('pir').innerText = latest.pir ? 'Occupied' : 'Empty';
      const st = document.getElementById('status');
      st.innerText = latest.alert ? 'TOO LOUD!' : 'Quiet';
      st.className = 'val ' + (latest.alert ? 'alert' : 'ok');
      chart.data.labels = rows.map(r => r.timestamp_utc.slice(11, 19) + 'Z');
      chart.data.datasets[0].data = rows.map(r => r.noise);
      chart.data.datasets[1].data = rows.map(r => r.moving_avg);
      chart.update();
    }
    setInterval(refresh,1000);
    refresh();
  </script>
</body>
</html>
"""

@app.route("/")
def index():
    return render_template_string(HTML)

@app.route("/api/data")
def api_data():
    conn = sqlite3.connect(DB_PATH)
    rows = conn.execute("SELECT noise, moving_avg, pir, alert, timestamp_utc FROM readings ORDER BY id DESC LIMIT 20").fetchall()
    conn.close()
    rows.reverse()
    return jsonify([{"noise": r[0], "moving_avg": r[1], "pir": r[2], "alert": r[3], "timestamp_utc": r[4]} for r in rows])

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=8080)
