// 온실 보일러 Cloudflare 중계 서버
// ESP32(온실)가 10초마다 /device/sync 로 상태를 보내고 대기 중인 명령을 받아 간다.
// 폰은 이 Worker 주소로 접속해 상태를 보고 설정 온도·운전/정지 명령을 남긴다.
import { DurableObject } from "cloudflare:workers";
import HTML from "../../static/index.html";

const OFFLINE_SEC = 45;           // 이 시간 동안 ESP32 소식이 없으면 '연결 끊김'
const CMD_EXPIRE_SEC = 600;       // 10분 동안 ESP32가 안 가져간 명령은 취소
const HIST_EVERY_SEC = 60;        // 그래프 기록 간격
const HIST_KEEP_SEC = 7 * 86400;  // 7일 보관

const now = () => Math.floor(Date.now() / 1000);

export class Hub extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.sql = ctx.storage.sql;
    this.sql.exec(`
      CREATE TABLE IF NOT EXISTS kv (k TEXT PRIMARY KEY, v TEXT);
      CREATE TABLE IF NOT EXISTS hist (t INTEGER PRIMARY KEY, pv REAL, sv REAL);
      CREATE TABLE IF NOT EXISTS cmd (id INTEGER PRIMARY KEY AUTOINCREMENT, type TEXT, value REAL, created INTEGER);`);
  }
  get(k, d = null) {
    const r = this.sql.exec("SELECT v FROM kv WHERE k = ?", k).toArray()[0];
    return r ? JSON.parse(r.v) : d;
  }
  put(k, v) {
    this.sql.exec("INSERT OR REPLACE INTO kv (k, v) VALUES (?, ?)", k, JSON.stringify(v));
  }

  // ESP32 → 상태 보고 + 명령 결과(acks) / ← 대기 중인 명령
  deviceSync(body) {
    const t = now();
    for (const a of body.acks || []) {
      const c = this.sql.exec("SELECT type, value FROM cmd WHERE id = ?", a.id).toArray()[0];
      this.sql.exec("DELETE FROM cmd WHERE id = ?", a.id);
      if (!a.ok) this.put("cmd_error", { msg: `${c?.type === "run" ? "운전/정지" : "설정 온도"} 변경 실패: ${a.error || "알 수 없음"}`, t });
    }
    const st = {
      ok: !!body.ok, error: body.error || null,
      pv: body.pv ?? null, sv: body.sv ?? null, running: body.running ?? null,
      updated: body.ok ? t : (this.get("state")?.updated ?? null), seen: t,
    };
    this.put("state", st);
    if (st.ok && st.pv != null && t - this.get("last_hist", 0) >= HIST_EVERY_SEC) {
      this.sql.exec("INSERT OR REPLACE INTO hist (t, pv, sv) VALUES (?, ?, ?)", t, st.pv, st.sv);
      this.sql.exec("DELETE FROM hist WHERE t < ?", t - HIST_KEEP_SEC);
      this.put("last_hist", t);
    }
    const expired = this.sql.exec("SELECT id FROM cmd WHERE created < ?", t - CMD_EXPIRE_SEC).toArray();
    if (expired.length) {
      this.sql.exec("DELETE FROM cmd WHERE created < ?", t - CMD_EXPIRE_SEC);
      this.put("cmd_error", { msg: "명령이 시간 안에 전달되지 않아 취소됨", t });
    }
    return this.sql.exec("SELECT id, type, value FROM cmd ORDER BY id").toArray();
  }

  queue(type, value) {
    this.sql.exec("DELETE FROM cmd WHERE type = ?", type);   // 같은 종류의 이전 명령은 대체
    this.sql.exec("INSERT INTO cmd (type, value, created) VALUES (?, ?, ?)", type, value, now());
    this.put("cmd_error", null);
  }

  status() {
    const t = now();
    const st = this.get("state", { ok: false, error: "온실 장치가 아직 연결되지 않았습니다" });
    if (st.seen && t - st.seen > OFFLINE_SEC) {
      const m = Math.round((t - st.seen) / 60);
      st.ok = false;
      st.error = `온실 장치 연결 끊김 (마지막 수신 ${m < 1 ? "1분 이내" : m + "분"} 전)`;
    }
    const pending = this.sql.exec("SELECT type, value FROM cmd ORDER BY id").toArray();
    const ce = this.get("cmd_error");
    return { ...st, pending, cmd_error: ce && t - ce.t < 600 ? ce.msg : null };
  }

  history(hours) {
    const since = now() - hours * 3600;
    const pts = this.sql.exec("SELECT t, pv, sv FROM hist WHERE t >= ? ORDER BY t", since).toArray();
    const step = Math.max(1, Math.floor(pts.length / 300));
    return pts.filter((_, i) => i % step === 0).map(p => [p.t, p.pv, p.sv]);
  }

  // 비밀번호 5회 실패 시 1분 잠금
  loginGate(ip, success) {
    const f = this.get("fail:" + ip, { n: 0, until: 0 });
    if (success === undefined) return now() >= f.until;
    if (success) { this.put("fail:" + ip, null); return true; }
    f.n += 1;
    if (f.n >= 5) { f.until = now() + 60; f.n = 0; }
    this.put("fail:" + ip, f);
    return false;
  }
}

// ---------- 공통 도우미 ----------
const json = (o, status = 200, headers = {}) =>
  new Response(JSON.stringify(o), { status, headers: { "content-type": "application/json; charset=utf-8", ...headers } });
const err = (msg, status) => json({ error: msg }, status);

function safeEqual(a, b) {
  a = String(a ?? ""); b = String(b ?? "");
  let d = a.length ^ b.length;
  for (let i = 0; i < Math.max(a.length, b.length); i++) d |= (a.charCodeAt(i) || 0) ^ (b.charCodeAt(i) || 0);
  return d === 0;
}
async function hmac(secret, msg) {
  const key = await crypto.subtle.importKey("raw", new TextEncoder().encode(secret), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  const sig = await crypto.subtle.sign("HMAC", key, new TextEncoder().encode(msg));
  return [...new Uint8Array(sig)].map(b => b.toString(16).padStart(2, "0")).join("");
}
async function makeSession(env) {
  const exp = now() + 30 * 86400;
  return `${exp}.${await hmac(env.SESSION_SECRET, "s" + exp)}`;
}
async function checkSession(req, env) {
  const m = (req.headers.get("cookie") || "").match(/(?:^|;\s*)sess=([^;]+)/);
  if (!m) return false;
  const [exp, sig] = m[1].split(".");
  return Number(exp) > now() && safeEqual(sig, await hmac(env.SESSION_SECRET, "s" + exp));
}

export default {
  async fetch(req, env) {
    const url = new URL(req.url);
    const hub = env.HUB.get(env.HUB.idFromName("greenhouse"));
    const p = url.pathname;
    const svMin = Number(env.SV_MIN ?? 5), svMax = Number(env.SV_MAX ?? 40);

    if (!env.PIN || !env.DEVICE_KEY || !env.SESSION_SECRET)
      return new Response("PIN, DEVICE_KEY, SESSION_SECRET 비밀값을 먼저 설정하세요 (wrangler secret put)", { status: 500 });

    if (p === "/" && req.method === "GET")
      return new Response(HTML, { headers: { "content-type": "text/html; charset=utf-8", "cache-control": "no-store" } });

    // ----- 온실 ESP32 전용 -----
    if (p === "/device/sync" && req.method === "POST") {
      if (!safeEqual(req.headers.get("x-device-key"), env.DEVICE_KEY)) return new Response("forbidden", { status: 403 });
      let body;
      try { body = await req.json(); } catch { return new Response("bad json", { status: 400 }); }
      const cmds = await hub.deviceSync(body);
      // ESP32가 쉽게 읽도록 한 줄에 명령 하나: "cmd <id> <sv|run> <값>"
      return new Response(cmds.map(c => `cmd ${c.id} ${c.type} ${c.value}`).join("\n") + "\n",
        { headers: { "content-type": "text/plain" } });
    }

    // ----- 폰 화면용 API -----
    if (p === "/api/login" && req.method === "POST") {
      const ip = req.headers.get("cf-connecting-ip") || "unknown";
      if (!(await hub.loginGate(ip))) return err("잠시 후 다시 시도하세요", 429);
      const body = await req.json().catch(() => ({}));
      const ok = safeEqual(String(body.pin ?? ""), env.PIN);
      await hub.loginGate(ip, ok);
      if (!ok) return err("비밀번호가 틀렸습니다", 403);
      return json({ ok: true }, 200, {
        "set-cookie": `sess=${await makeSession(env)}; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=2592000`,
      });
    }
    if (p === "/api/logout" && req.method === "POST")
      return json({ ok: true }, 200, { "set-cookie": "sess=; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=0" });

    if (p.startsWith("/api/")) {
      if (!(await checkSession(req, env))) return err("로그인이 필요합니다", 401);

      if (p === "/api/status" && req.method === "GET") {
        const s = await hub.status();
        return json({ ...s, now: now(), sv_min: svMin, sv_max: svMax,
          low_alarm: Number(env.LOW_ALARM ?? 8), high_alarm: Number(env.HIGH_ALARM ?? 38),
          has_run: true, sim: false, relay: true });
      }
      if (p === "/api/history" && req.method === "GET") {
        const h = Math.min(168, Math.max(0.1, Number(url.searchParams.get("hours")) || 6));
        return json({ now: now(), points: await hub.history(h) });
      }
      if (p === "/api/sv" && req.method === "POST") {
        const body = await req.json().catch(() => ({}));
        const v = Number(body.sv);
        if (!Number.isFinite(v)) return err("숫자를 입력하세요", 400);
        if (v < svMin || v > svMax) return err(`${svMin}~${svMax}℃ 범위만 설정할 수 있습니다`, 400);
        const sv = Math.round(v * 10) / 10;
        await hub.queue("sv", sv);
        return json({ ok: true, queued: true, sv });
      }
      if (p === "/api/run" && req.method === "POST") {
        const body = await req.json().catch(() => ({}));
        const run = body.run === true;
        await hub.queue("run", run ? 1 : 0);
        return json({ ok: true, queued: true, running: run });
      }
    }
    return new Response("Not found", { status: 404 });
  },
};
