"""온실 보일러 온도조절기(Autonics TR1D) 웹 제어 서버.

RS485(Modbus RTU)로 컨트롤러와 통신하고, 스마트폰 브라우저용 제어 화면을 제공한다.
실행:  python app.py   →  http://<이 컴퓨터 IP>:8080
"""
import json
import math
import os
import random
import secrets
import threading
import time
from collections import deque
from functools import wraps
from pathlib import Path

from flask import Flask, jsonify, request, send_from_directory, session

BASE = Path(__file__).resolve().parent
CFG_PATH = BASE / ("config.json" if (BASE / "config.json").exists() else "config.example.json")
CFG = json.loads(CFG_PATH.read_text(encoding="utf-8"))
REG = CFG["registers"]
# "auto"면 컨트롤러의 소수점 위치(DOT) 레지스터를 읽어 결정 (0 → 정수, 1 → 소수점 1자리)
SCALE = 1.0 if CFG.get("scale", "auto") == "auto" else float(CFG["scale"])


# ── 장비 통신 ─────────────────────────────────────────────
class SimDevice:
    """장비 없이 화면을 시험하기 위한 가짜 컨트롤러."""

    def __init__(self):
        self.pv, self.sv, self.running, self.t = 12.0, 18.0, True, time.time()

    def read(self, name):
        if name == "pv":
            dt = time.time() - self.t
            self.t = time.time()
            target = self.sv if self.running else 6.0
            self.pv += (target - self.pv) * min(1, dt / 300) + random.uniform(-0.1, 0.1)
            return round(self.pv * SCALE)
        if name == "sv":
            return round(self.sv * SCALE)
        if name == "run":
            return REG["run"]["run_value"] if self.running else REG["run"]["stop_value"]
        if name == "dot":
            return 0

    def write(self, name, raw):
        if name == "sv":
            self.sv = raw / SCALE
        elif name == "run":
            self.running = raw == REG["run"]["run_value"]

    def has(self, name):
        return name in ("pv", "sv", "run", "dot")


class ModbusDevice:
    def __init__(self):
        from pymodbus import FramerType
        from pymodbus.client import ModbusSerialClient, ModbusTcpClient

        if CFG["mode"] == "tcp":
            t = CFG["tcp"]
            framer = FramerType.RTU if t.get("framer") == "rtu" else FramerType.SOCKET
            self.client = ModbusTcpClient(t["host"], port=t["port"], framer=framer, timeout=3)
        else:
            s = CFG["serial"]
            self.client = ModbusSerialClient(
                port=s["port"], baudrate=s["baudrate"], parity=s["parity"],
                stopbits=s["stopbits"], bytesize=s["bytesize"], timeout=1,
            )
        self.dev = CFG.get("device_id", 1)
        self.lock = threading.Lock()

    def has(self, name):
        return REG.get(name, {}).get("address") is not None

    def read(self, name):
        r = REG[name]
        with self.lock:
            self.client.connect()
            fn = {"input": self.client.read_input_registers,
                  "holding": self.client.read_holding_registers,
                  "coil": self.client.read_coils}[r["type"]]
            res = fn(r["address"], count=1, device_id=self.dev)
        if res.isError():
            raise IOError(f"{name} 읽기 실패: {res}")
        if r["type"] == "coil":
            return int(res.bits[0])
        v = res.registers[0]
        return v - 65536 if v > 32767 else v  # 음수 온도

    def write(self, name, raw):
        r = REG[name]
        with self.lock:
            self.client.connect()
            if r["type"] == "coil":
                res = self.client.write_coil(r["address"], bool(raw), device_id=self.dev)
            else:
                res = self.client.write_register(r["address"], raw & 0xFFFF, device_id=self.dev)
        if res.isError():
            raise IOError(f"{name} 쓰기 실패: {res} (컨트롤러의 '통신 쓰기 허용' 설정 확인)")


device = SimDevice() if CFG["mode"] == "sim" else ModbusDevice()

# ── 주기적 읽기 + 기록 ─────────────────────────────────────
state = {"pv": None, "sv": None, "running": None, "ok": False, "error": None, "updated": None}
history = deque(maxlen=int(24 * 3600 / CFG.get("poll_seconds", 10)))  # 최근 24시간


def poll_once():
    global SCALE
    try:
        if CFG.get("scale", "auto") == "auto" and device.has("dot"):
            SCALE = 10.0 if device.read("dot") == 1 else 1.0
        pv = device.read("pv") / SCALE
        sv = device.read("sv") / SCALE
        running = device.read("run") == REG["run"]["run_value"] if device.has("run") else None
        state.update(pv=round(pv, 1), sv=round(sv, 1), running=running, ok=True, error=None,
                     updated=time.time())
        history.append((int(time.time()), round(pv, 1), round(sv, 1)))
    except Exception as e:  # 통신 끊김 등
        state.update(ok=False, error=str(e))


def poller():
    while True:
        poll_once()
        time.sleep(CFG.get("poll_seconds", 10))


# ── 웹 ────────────────────────────────────────────────────
app = Flask(__name__, static_folder=None)
app.secret_key = os.environ.get("SECRET_KEY") or secrets.token_hex(16)
app.config.update(SESSION_COOKIE_HTTPONLY=True, SESSION_COOKIE_SAMESITE="Strict",
                  PERMANENT_SESSION_LIFETIME=30 * 24 * 3600)
_fails = {}


def login_required(f):
    @wraps(f)
    def wrap(*a, **kw):
        if not session.get("ok"):
            return jsonify(error="로그인이 필요합니다"), 401
        return f(*a, **kw)
    return wrap


@app.get("/")
def index():
    return send_from_directory(BASE / "static", "index.html")


@app.post("/api/login")
def login():
    ip = request.remote_addr
    n, until = _fails.get(ip, (0, 0))
    if time.time() < until:
        return jsonify(error="잠시 후 다시 시도하세요"), 429
    if secrets.compare_digest(str(request.json.get("pin", "")), str(CFG["pin"])):
        _fails.pop(ip, None)
        session.permanent = True
        session["ok"] = True
        return jsonify(ok=True)
    n += 1
    _fails[ip] = (n, time.time() + 60 if n >= 5 else 0)
    return jsonify(error="비밀번호가 틀렸습니다"), 403


@app.post("/api/logout")
def logout():
    session.clear()
    return jsonify(ok=True)


@app.get("/api/status")
@login_required
def status():
    return jsonify(**state, now=time.time(), sv_min=CFG["sv_min"], sv_max=CFG["sv_max"],
                   low_alarm=CFG["low_alarm"], high_alarm=CFG["high_alarm"],
                   has_run=device.has("run"), sim=CFG["mode"] == "sim")


@app.get("/api/history")
@login_required
def get_history():
    hours = float(request.args.get("hours", 6))
    since = time.time() - hours * 3600
    pts = [p for p in history if p[0] >= since]
    step = max(1, len(pts) // 300)  # 그래프용으로 최대 ~300점
    return jsonify(points=pts[::step])


@app.post("/api/sv")
@login_required
def set_sv():
    try:
        v = float(request.json["sv"])
    except (KeyError, TypeError, ValueError):
        return jsonify(error="숫자를 입력하세요"), 400
    if not (CFG["sv_min"] <= v <= CFG["sv_max"]) or math.isnan(v):
        return jsonify(error=f"{CFG['sv_min']}~{CFG['sv_max']}℃ 범위만 설정할 수 있습니다"), 400
    try:
        device.write("sv", round(v * SCALE))
        poll_once()
        return jsonify(ok=True, sv=state["sv"])
    except Exception as e:
        return jsonify(error=str(e)), 502


@app.post("/api/run")
@login_required
def set_run():
    if not device.has("run"):
        return jsonify(error="RUN/STOP 레지스터가 설정되지 않았습니다"), 400
    run = bool(request.json.get("run"))
    try:
        device.write("run", REG["run"]["run_value"] if run else REG["run"]["stop_value"])
        poll_once()
        return jsonify(ok=True, running=state["running"])
    except Exception as e:
        return jsonify(error=str(e)), 502


if __name__ == "__main__":
    print(f"설정 파일: {CFG_PATH.name} / 모드: {CFG['mode']}")
    if str(CFG["pin"]) == "1234":
        print("⚠️  비밀번호가 기본값(1234)입니다. config.json에서 바꾸세요.")
    threading.Thread(target=poller, daemon=True).start()
    app.run(host="0.0.0.0", port=int(os.environ.get("PORT", 8080)))
