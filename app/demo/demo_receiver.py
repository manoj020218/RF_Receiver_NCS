"""Demo SmartCall receiver for screenshots and sales demos (no hardware).

Answers the same local REST API as the receiver firmware (firmware/LOCAL_REST_API.md)
with sample buttons, open calls and history for the mode in use. The app's Settings ›
Used for switches the mode here too.

Run:  python demo_receiver.py [port] [tzMinutes]   (defaults 8080, 330 = India)
Phone over USB:  adb reverse tcp:8080 tcp:8080, then add the receiver by address 127.0.0.1:8080
"""
import json
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8080
STARTED = time.time()
TZ = int(sys.argv[2]) if len(sys.argv) > 2 else 330   # minutes east of UTC (India 330)

# place ids, area names and button types per mode (types: firmware RemoteButtonType)
SAMPLES = {
    "hospital": {
        "areas": ["ICU", "Ward A", "Ward B"],
        "buttons": [("3", "ICU", 2), ("5", "ICU", 1), ("12", "Ward A", 2), ("14", "Ward A", 6), ("21", "Ward B", 5), ("22", "Ward B", 2)],
        "calls": [("5", "ICU", 1, 25, 1), ("12", "Ward A", 2, 140, 3), ("21", "Ward B", 5, 230, 1)],
        "staff": ["Sr. Anita", "Br. Joseph", "Sr. Meena"],
    },
    "hotel": {
        "areas": ["1st floor", "2nd floor"],
        "buttons": [("101", "1st floor", 11), ("104", "1st floor", 12), ("108", "1st floor", 7), ("203", "2nd floor", 11), ("207", "2nd floor", 5)],
        "calls": [("104", "1st floor", 12, 40, 1), ("203", "2nd floor", 11, 95, 2), ("108", "1st floor", 7, 260, 1)],
        "staff": ["Ravi", "Pooja", "Imran"],
    },
    "restaurant": {
        "areas": ["Ground floor", "Terrace"],
        "buttons": [("5", "Ground floor", 13), ("5", "Ground floor", 10), ("5", "Ground floor", 5), ("5", "Ground floor", 9),
                    ("8", "Ground floor", 13), ("12", "Terrace", 13), ("12", "Terrace", 10)],
        "calls": [("8", "Ground floor", 13, 18, 1), ("5", "Ground floor", 10, 75, 2), ("12", "Terrace", 13, 200, 1)],
        "staff": ["Suresh", "Anil", "Kavya"],
    },
    "office": {
        "areas": ["Accounts", "Sales"],
        "buttons": [("1", "Accounts", 3), ("3", "Accounts", 14), ("7", "Sales", 5), ("9", "Sales", 7)],
        "calls": [("3", "Accounts", 14, 30, 1), ("7", "Sales", 5, 120, 1)],
        "staff": ["Ramesh", "Sunil"],
    },
}
TYPE_NAMES = {1: "sos", 2: "nurse_call", 3: "service_call", 4: "food", 5: "water", 6: "toilet_assistance",
              7: "housekeeping", 8: "custom", 9: "cancel", 10: "bill", 11: "room_service", 12: "laundry",
              13: "waiter", 14: "tea_coffee"}
PLACE = {"hospital": "Bed", "hotel": "Room", "restaurant": "Table", "office": "Desk"}

state = {
    "mode": "restaurant",
    "settings": {"relay": {"mode": "pulse", "pulseMs": 200, "pulseCount": 1, "pulseGapMs": 300, "onSeconds": 60,
                           "onRepeat": True, "onOverdue": True},
                 "holdAttendSeconds": 2, "overdueMinutes": 3, "tzOffsetMinutes": TZ},
    "attended": set(),
}


def sample():
    return SAMPLES[state["mode"]]


def label(bed):
    return bed if not bed[0].isdigit() else f"{PLACE[state['mode']]} {bed}"


def remotes():
    out = []
    for i, (bed, area, t) in enumerate(sample()["buttons"], start=1):
        out.append({"slot": i, "name": label(bed), "type": t, "typeName": TYPE_NAMES[t], "wardId": area, "roomId": "",
                    "bedId": bed, "enabled": True, "pressCountLifetime": 17 + i * 9})
    return out


def calls():
    now = int(time.time())
    out = []
    for i, (bed, area, t, age, presses) in enumerate(sample()["calls"], start=1):
        cid = f"CALL-{i:02d}-{1000 + i:08d}"
        if cid in state["attended"]:
            continue
        overdue = age >= state["settings"]["overdueMinutes"] * 60
        out.append({"callId": cid, "remoteSlot": i, "statusName": "active_unattended", "pressCount": presses,
                    "firstPressedAgeMs": age * 1000, "lastPressedAgeMs": min(age, 8) * 1000, "remoteName": label(bed),
                    "bedId": bed, "wardId": area, "createdAt": now - age, "lastPressedAt": now - 8, "overdue": overdue,
                    "buttonType": t, "buttonTypeName": TYPE_NAMES[t]})
    return out


def history():
    now = int(time.time())
    s = sample()
    out = []
    methods = ["app", "hold", "app", "button", "app", "hold"]
    # one entry per place in turn (a 4-button table shows once per round), Cancel never opens a call
    places = []
    for bed, area, t in s["buttons"]:
        if t != 9 and (bed, area) not in [(p[0], p[1]) for p in places]:
            places.append((bed, area, t))
    extra = [t for _, _, t in s["buttons"] if t != 9]
    for k in range(12):
        bed, area, t = places[k % len(places)]
        t = extra[(k * 3) % len(extra)] if k >= len(places) else t
        created = now - 600 - k * 1150
        resp = [42, 95, 61, 130, 38, 205, 77, 54, 110, 66, 29, 88][k]
        m = methods[k % len(methods)]
        out.append({"callId": f"CALL-{k:02d}-{900 - k:08d}", "remoteSlot": 1, "remoteName": label(bed), "bedId": bed,
                    "wardId": area, "buttonType": t, "responseDurationMs": resp * 1000, "pressCount": 1 + (k % 3 == 0),
                    "createdAt": created, "attendedAt": created + resp, "overdue": resp > 180, "attendMethod": m,
                    "attendedBy": s["staff"][k % len(s["staff"])] if m == "app" else ""})
    return out


def settings_doc():
    d = dict(state["settings"])
    d["mode"] = state["mode"]
    d["wards"] = sample()["areas"]
    return d


class Handler(BaseHTTPRequestHandler):
    def _send(self, code, body):
        data = json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Headers", "*")
        self.send_header("Access-Control-Allow-Methods", "GET,POST,PUT,OPTIONS")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *args):
        pass

    def do_OPTIONS(self):
        self._send(204, {})

    def _body(self):
        n = int(self.headers.get("Content-Length") or 0)
        try:
            return json.loads(self.rfile.read(n) or b"{}")
        except ValueError:
            return {}

    def do_GET(self):
        p = self.path.split("?")[0].replace("/api/v1", "", 1)
        now = int(time.time())
        if p == "/device":
            return self._send(200, {"productName": "Jenix SmartCall Receiver", "pid": "PD-RFNC-01", "firmwareVersion": "0.3.0",
                                    "hardwareRevision": "HW-RFNC-C3-SRX882-R1", "deviceId": "JNX-RFNC-DEMO",
                                    "macAddress": "00:00:00:00:00:00", "hostName": "jnx-rfnc-demo"})
        if p == "/status":
            return self._send(200, {"apMode": False, "wifiConnected": True, "stationSsid": "Office WiFi", "stationIp": f"127.0.0.1:{PORT}",
                                    "activeCalls": len(calls()), "pairedRemotes": len(remotes()), "relayAvailable": True,
                                    "relayOn": False, "learningActive": False, "learningCandidateReady": False,
                                    "time": {"epoch": now, "source": "internet", "lastSyncAgeS": 40, "tzOffsetMinutes": TZ}})
        if p == "/calls/active":
            return self._send(200, {"calls": calls()})
        if p == "/calls/history":
            return self._send(200, {"history": history()})
        if p == "/remotes":
            return self._send(200, {"remotes": remotes()})
        if p == "/nurse/settings":
            return self._send(200, settings_doc())
        if p == "/time":
            return self._send(200, {"epoch": now, "source": "internet", "lastSyncAgeS": 40, "tzOffsetMinutes": TZ})
        if p == "/ota/status":
            return self._send(200, {"state": "idle"})
        return self._send(404, {"error": "not found"})

    def do_PUT(self):
        p = self.path.replace("/api/v1", "", 1)
        body = self._body()
        if p == "/nurse/settings":
            if body.get("mode") in SAMPLES:
                state["mode"] = body["mode"]
                state["attended"].clear()
            for k in ("holdAttendSeconds", "overdueMinutes"):
                if k in body:
                    state["settings"][k] = body[k]
            if "relay" in body:
                state["settings"]["relay"].update(body["relay"])
            return self._send(200, settings_doc())
        return self._send(200, {"status": "ok"})

    def do_POST(self):
        p = self.path.replace("/api/v1", "", 1)
        body = self._body()
        if p == "/calls/attend":
            state["attended"].add(body.get("callId", ""))
            return self._send(200, {"status": "attended"})
        if p == "/demo/mode":   # for scripts: switch the sample data
            state["mode"] = body.get("mode", state["mode"])
            state["attended"].clear()
            return self._send(200, {"mode": state["mode"]})
        if p == "/demo/reset":
            state["attended"].clear()
            return self._send(200, {"status": "reset"})
        return self._send(200, {"status": "ok", "changed": True})


if __name__ == "__main__":
    print(f"Demo SmartCall receiver on port {PORT} (mode {state['mode']})")
    ThreadingHTTPServer(("0.0.0.0", PORT), Handler).serve_forever()
