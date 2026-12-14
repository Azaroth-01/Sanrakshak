
import json
import time
from websocket import create_connection

URL = "ws://localhost:8080/ws"
TRAIN_COUNT = 40

print("[TEST] Connecting to Sanrakshan...")

ws = create_connection(URL, timeout=5)

# Receive initial railway network information
initial_data = json.loads(ws.recv())

if initial_data.get("type") != "MAP_LAYOUT":
    raise RuntimeError("Could not retrieve railway network layout")

stations = {
    station["id"] for station in initial_data["stations"]
}

if "ANDHERI" not in stations or "PUNE" not in stations:
    raise RuntimeError(
        "Demo yard missing. Click AUTO-BUILD YARD first."
    )

print("[TEST] Railway network verified.")

# Reset simulation clock
ws.send(json.dumps({
    "action": "SET_TIME",
    "hour": 0,
    "minute": 0
}))

time.sleep(0.2)

# Dispatch trains
print(f"[TEST] Dispatching {TRAIN_COUNT} trains...")

for i in range(1, TRAIN_COUNT + 1):

    train = {
        "action": "SMART_DISPATCH",
        "src": "ANDHERI",
        "tgt": "PUNE",
        "type": "Local",
        "name": f"LOAD-{i:03d}",
        "sched_hour": 0,
        "sched_min": 0
    }

    ws.send(json.dumps(train))

    print(f"[TEST] Dispatched request: LOAD-{i:03d}")

    time.sleep(0.05)

# Allow dispatch requests to reach the server
time.sleep(0.5)

print("[TEST] Starting simulation...")

ws.send(json.dumps({
    "action": "TOGGLE_SIMULATION"
}))

time.sleep(1)
ws.close()

print("\n[TEST] All dispatch requests sent.")
print(f"[TEST] Requested trains: {TRAIN_COUNT}")
print("[TEST] Check backend logs and dashboard for results.")

