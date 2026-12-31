import os
import json
import socket
from datetime import datetime, timezone
import paho.mqtt.client as mqtt

TCP_HOST = "0.0.0.0"
TCP_PORT = 5000

MQTT_BROKER = "localhost"
MQTT_PORT = 8883
MQTT_TOPIC = "hushhub/studyroom01/node01/telemetry"
MQTT_USER = "pi_gateway"
MQTT_PASS = os.environ["MQTT_PASS"]

mqtt_client = mqtt.Client(client_id="hushhub-pi-gateway")
if MQTT_USER:
    mqtt_client.username_pw_set(MQTT_USER, MQTT_PASS)
mqtt_client.tls_set(ca_certs="/tmp/hushhub_certs/ca.crt")

mqtt_client.connect(MQTT_BROKER, MQTT_PORT, 60)
mqtt_client.loop_start()

server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
server.bind((TCP_HOST, TCP_PORT))
server.listen(5)
print(f"[Gateway] Listening on TCP {TCP_HOST}:{TCP_PORT} -> MQTT {MQTT_BROKER}:{MQTT_PORT}")

try:
    while True:
        conn, addr = server.accept()
        with conn:
            raw = conn.recv(1024).decode("utf-8", errors="ignore").strip()
            if not raw:
                continue
            try:
                data = json.loads(raw)
                data["timestamp_utc"] = datetime.now(timezone.utc).isoformat()
                payload = json.dumps(data)
                mqtt_client.publish(MQTT_TOPIC, payload, qos=1)
                print(f"[Forwarded] from {addr[0]} -> {payload}")
            except json.JSONDecodeError:
                print(f"[Invalid JSON] from {addr[0]}: {raw}")
except KeyboardInterrupt:
    print("\n[Gateway] Stopped.")
finally:
    server.close()
    mqtt_client.loop_stop()
    mqtt_client.disconnect()
