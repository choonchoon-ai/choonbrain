// 자동 생성 파일: esp32/make_index_h.py 로 만듦. 직접 고치지 마세요.
#pragma once
const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="ko">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#f4f6f3">
<meta name="apple-mobile-web-app-capable" content="yes">
<title>온실 보일러</title>
<style>
  :root{--bg:#f4f6f3;--card:#fff;--ink:#1d2a22;--sub:#66746b;--line:#e3e8e4;
        --accent:#2f7d4f;--warm:#d9622b;--cold:#2b6cd9;--bad:#c23b3b}
  *{box-sizing:border-box}
  body{margin:0;font-family:-apple-system,"Apple SD Gothic Neo","Noto Sans KR",system-ui,sans-serif;
       background:var(--bg);color:var(--ink);-webkit-tap-highlight-color:transparent}
  main{max-width:460px;margin:0 auto;padding:16px 16px calc(24px + env(safe-area-inset-bottom))}
  header{display:flex;justify-content:space-between;align-items:center;margin:4px 2px 14px}
  h1{font-size:19px;margin:0}
  .dot{display:inline-block;width:8px;height:8px;border-radius:50%;background:var(--sub);margin-right:6px}
  .dot.ok{background:var(--accent)} .dot.bad{background:var(--bad)}
  .meta{font-size:12px;color:var(--sub)}
  .card{background:var(--card);border:1px solid var(--line);border-radius:18px;padding:18px;margin-bottom:12px}
  .label{font-size:13px;color:var(--sub);margin-bottom:4px}
  .pv{font-size:64px;font-weight:700;letter-spacing:-2px;line-height:1}
  .pv small{font-size:26px;font-weight:500;margin-left:2px;color:var(--sub)}
  .row{display:flex;justify-content:space-between;align-items:flex-end}
  .badge{font-size:13px;padding:5px 10px;border-radius:99px;background:#eaf3ed;color:var(--accent);font-weight:600}
  .badge.stop{background:#eee;color:var(--sub)}
  .alert{display:none;border-radius:14px;padding:12px 14px;margin-bottom:12px;font-weight:600;font-size:14px}
  .alert.show{display:block}
  .alert.cold{background:#e8f0fd;color:var(--cold)} .alert.hot{background:#fdeee6;color:var(--warm)}
  .alert.err{background:#fbeaea;color:var(--bad)}
  .sv{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:10px 0 14px}
  .sv button{width:60px;height:60px;border-radius:16px;font-size:28px}
  .svnum{font-size:44px;font-weight:700;text-align:center;flex:1}
  .svnum.changed{color:var(--warm)}
  button{border:1px solid var(--line);background:#f7f9f7;color:var(--ink);font:inherit;cursor:pointer}
  button:active{transform:scale(.97)}
  .primary{width:100%;height:52px;border-radius:14px;background:var(--accent);color:#fff;border:0;font-size:17px;font-weight:600}
  .primary:disabled{background:#b9c7be}
  .seg{display:flex;gap:6px} .seg button{flex:1;height:36px;padding:0 10px;border-radius:10px;font-size:13px;white-space:nowrap}
  .seg button.on{background:var(--ink);color:#fff;border-color:var(--ink)}
  svg{width:100%;height:170px;display:block;margin-top:10px}
  .legend{font-size:12px;color:var(--sub);margin-top:6px}
  .legend i{display:inline-block;width:14px;height:3px;vertical-align:middle;margin:0 4px 0 8px}
  .toggle{display:flex;justify-content:space-between;align-items:center}
  .toggle button{height:44px;padding:0 18px;border-radius:12px;font-weight:600}
  .toggle button.danger{color:var(--bad);border-color:#efcaca}
  .toast{position:fixed;left:50%;bottom:28px;transform:translateX(-50%);background:var(--ink);color:#fff;
         padding:10px 16px;border-radius:12px;font-size:14px;opacity:0;transition:.25s;pointer-events:none}
  .toast.show{opacity:1}
  #login{max-width:320px;margin:18vh auto 0;text-align:center}
  #login input{width:100%;height:56px;font-size:24px;text-align:center;letter-spacing:8px;
               border:1px solid var(--line);border-radius:14px;margin:18px 0 10px}
  .hidden{display:none!important}
  .foot{text-align:center;margin-top:8px} .foot button{border:0;background:none;color:var(--sub);font-size:13px}
</style>
</head>
<body>
<main>
  <section id="login" class="hidden">
    <h1>🌱 온실 보일러</h1>
    <input id="pin" type="password" inputmode="numeric" autocomplete="current-password" placeholder="••••">
    <button class="primary" id="loginBtn">들어가기</button>
    <p class="meta" id="loginMsg"></p>
  </section>

  <section id="app" class="hidden">
    <header>
      <h1>🌱 온실 보일러</h1>
      <span class="meta"><span class="dot" id="dot"></span><span id="conn">연결 중…</span></span>
    </header>

    <div class="alert" id="alert"></div>

    <div class="card">
      <div class="row">
        <div>
          <div class="label">현재 온실 온도</div>
          <div class="pv"><span id="pv">--</span><small>℃</small></div>
        </div>
        <span class="badge" id="runBadge">-</span>
      </div>
      <div class="meta" style="margin-top:10px" id="updated"></div>
    </div>

    <div class="card">
      <div class="label">설정 온도 <span class="meta" id="svNow"></span></div>
      <div class="sv">
        <button id="minus" aria-label="0.5도 내리기">−</button>
        <div class="svnum" id="svEdit">--</div>
        <button id="plus" aria-label="0.5도 올리기">+</button>
      </div>
      <button class="primary" id="apply" disabled>설정 온도 적용</button>
      <div class="meta hidden" id="pending" style="margin-top:10px;color:var(--warm)"></div>
    </div>

    <div class="card">
      <div class="row"><div class="label">온도 기록</div>
        <div class="seg" id="range">
          <button data-h="1">1시간</button><button data-h="6" class="on">6시간</button><button data-h="24">24시간</button>
        </div>
      </div>
      <svg id="chart" viewBox="0 0 400 170" preserveAspectRatio="none"></svg>
      <div class="legend"><i style="background:var(--warm)"></i>현재 온도<i style="background:var(--sub);height:0;border-top:2px dashed var(--sub)"></i>설정 온도</div>
    </div>

    <div class="card toggle hidden" id="runCard">
      <div><div class="label" style="margin:0">보일러 운전</div><div class="meta">정지하면 온도 제어를 멈춥니다</div></div>
      <button id="runBtn">-</button>
    </div>

    <div class="foot"><button id="logout">로그아웃</button></div>
  </section>
</main>
<div class="toast" id="toast"></div>

<script>
const $ = id => document.getElementById(id);
let st = null, editSv = null, hours = 6, off = 0; // off: 서버 시계와 폰 시계 차이(초). ESP32는 시계가 없어 가동 시간 기준

async function api(path, body) {
  const r = await fetch(path, body === undefined ? {} :
    {method: "POST", headers: {"Content-Type": "application/json"}, body: JSON.stringify(body)});
  const j = await r.json().catch(() => ({}));
  if (r.status === 401) { show(false); throw new Error("login"); }
  if (!r.ok) throw new Error(j.error || "오류가 발생했습니다");
  return j;
}
function toast(msg) { const t = $("toast"); t.textContent = msg; t.classList.add("show");
  clearTimeout(t._h); t._h = setTimeout(() => t.classList.remove("show"), 2500); }
function show(loggedIn) { $("login").classList.toggle("hidden", loggedIn); $("app").classList.toggle("hidden", !loggedIn); }

async function refresh() {
  try { st = await api("/api/status"); } catch (e) { return; }
  show(true);
  if (st.now != null) off = Date.now() / 1000 - st.now;
  $("dot").className = "dot " + (st.ok ? "ok" : "bad");
  $("conn").textContent = st.ok ? (st.sim ? "연결됨 (시뮬레이션)" : "연결됨") : "통신 끊김";
  $("pv").textContent = st.pv ?? "--";
  if (st.updated) $("updated").textContent = "갱신 " + new Date((st.updated + off) * 1000).toLocaleTimeString("ko-KR");
  $("svNow").textContent = st.sv != null ? `(현재 ${st.sv}℃)` : "";
  const pend = st.pending || [];
  $("pending").classList.toggle("hidden", !pend.length);
  $("pending").textContent = "⏳ 온실 장치로 전달 중: " + pend.map(p => p.type === "sv" ? `설정 ${p.value}℃` : (p.value ? "운전" : "정지")).join(", ");
  if (editSv === null && st.sv != null) editSv = st.sv;
  renderSv();

  const a = $("alert");
  a.className = "alert";
  if (!st.ok) { a.className = "alert err show"; a.textContent = "⚠️ " + (st.relay ? "" : "컨트롤러와 통신이 안 됩니다: ") + (st.error || ""); }
  else if (st.cmd_error) { a.className = "alert err show"; a.textContent = "⚠️ " + st.cmd_error; }
  else if (st.pv <= st.low_alarm) { a.className = "alert cold show"; a.textContent = `❄️ 저온 경고: ${st.low_alarm}℃ 이하입니다`; }
  else if (st.pv >= st.high_alarm) { a.className = "alert hot show"; a.textContent = `🔥 고온 경고: ${st.high_alarm}℃ 이상입니다`; }

  const b = $("runBadge");
  if (st.running === null) { b.classList.add("hidden"); }
  else { b.classList.remove("hidden"); b.textContent = st.running ? "운전 중" : "정지";
         b.className = "badge" + (st.running ? "" : " stop"); }
  $("runCard").classList.toggle("hidden", !st.has_run);
  $("runBtn").textContent = st.running ? "정지하기" : "운전하기";
  $("runBtn").className = st.running ? "danger" : "";
  loadChart();
}

function renderSv() {
  if (editSv === null) return;
  $("svEdit").textContent = editSv.toFixed(1) + "℃";
  const pendSv = st && (st.pending || []).find(p => p.type === "sv");
  const changed = st && st.sv !== editSv && !(pendSv && pendSv.value === editSv);
  $("svEdit").classList.toggle("changed", changed);
  $("apply").disabled = !changed;
}
function step(d) { if (!st || editSv === null) return;
  editSv = Math.min(st.sv_max, Math.max(st.sv_min, Math.round((editSv + d) * 2) / 2)); renderSv(); }
$("minus").onclick = () => step(-0.5);
$("plus").onclick = () => step(0.5);
$("apply").onclick = async () => {
  if (!confirm(`설정 온도를 ${editSv}℃로 바꿀까요?`)) return;
  $("apply").disabled = true;
  try { const r = await api("/api/sv", {sv: editSv}); editSv = r.sv;
        toast(r.queued ? `${r.sv}℃ 전송함 · 10초 안에 적용됩니다` : `설정 온도 ${r.sv}℃ 적용됨`); }
  catch (e) { toast(e.message); }
  refresh();
};
$("runBtn").onclick = async () => {
  const run = !st.running;
  if (!confirm(run ? "보일러 운전을 시작할까요?" : "보일러 운전을 정지할까요? 온도 제어가 멈춥니다.")) return;
  try { const r = await api("/api/run", {run});
        toast((run ? "운전 시작" : "운전 정지") + (r.queued ? " 전송함 · 10초 안에 적용됩니다" : "")); }
  catch (e) { toast(e.message); }
  refresh();
};

async function loadChart() {
  let pts; try { pts = (await api("/api/history?hours=" + hours)).points; } catch (e) { return; }
  const svg = $("chart"), W = 400, H = 170, P = 22;
  if (pts.length < 2) { svg.innerHTML = `<text x="200" y="90" text-anchor="middle" font-size="13" fill="#66746b">기록이 쌓이는 중…</text>`; return; }
  const t0 = pts[0][0], t1 = pts[pts.length - 1][0];
  const vals = pts.flatMap(p => [p[1], p[2]]);
  let lo = Math.floor(Math.min(...vals) - 1), hi = Math.ceil(Math.max(...vals) + 1);
  const x = t => P + (t - t0) / Math.max(1, t1 - t0) * (W - P - 4);
  const y = v => 6 + (hi - v) / (hi - lo) * (H - 26);
  const line = i => pts.map((p, k) => (k ? "L" : "M") + x(p[0]).toFixed(1) + " " + y(p[i]).toFixed(1)).join("");
  const fmt = t => new Date((t + off) * 1000).toLocaleTimeString("ko-KR", {hour: "2-digit", minute: "2-digit"});
  svg.innerHTML = `
    <line x1="${P}" x2="${W}" y1="${y(hi)}" y2="${y(hi)}" stroke="#e3e8e4"/>
    <line x1="${P}" x2="${W}" y1="${y(lo)}" y2="${y(lo)}" stroke="#e3e8e4"/>
    <text x="0" y="${y(hi) + 4}" font-size="10" fill="#66746b">${hi}°</text>
    <text x="0" y="${y(lo) + 4}" font-size="10" fill="#66746b">${lo}°</text>
    <text x="${P}" y="${H - 2}" font-size="10" fill="#66746b">${fmt(t0)}</text>
    <text x="${W}" y="${H - 2}" font-size="10" fill="#66746b" text-anchor="end">${fmt(t1)}</text>
    <path d="${line(2)}" fill="none" stroke="#66746b" stroke-width="1.5" stroke-dasharray="4 3" vector-effect="non-scaling-stroke"/>
    <path d="${line(1)}" fill="none" stroke="#d9622b" stroke-width="2" vector-effect="non-scaling-stroke"/>`;
}
$("range").onclick = e => { const h = e.target.dataset.h; if (!h) return; hours = +h;
  [...$("range").children].forEach(b => b.classList.toggle("on", b === e.target)); loadChart(); };

$("loginBtn").onclick = async () => {
  try { await api("/api/login", {pin: $("pin").value}); $("loginMsg").textContent = ""; refresh(); }
  catch (e) { $("loginMsg").textContent = e.message; }
};
$("pin").onkeydown = e => { if (e.key === "Enter") $("loginBtn").click(); };
$("logout").onclick = async () => { await api("/api/logout", {}); show(false); };

api("/api/status").then(() => refresh()).catch(() => show(false));
setInterval(() => { if (!$("app").classList.contains("hidden")) refresh(); }, 10000);
</script>
</body>
</html>
)rawliteral";
