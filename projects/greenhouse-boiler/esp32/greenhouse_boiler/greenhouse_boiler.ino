/*
  온실 보일러 온도조절기(Autonics TR1D) ESP32 웹 제어 펌웨어
  ------------------------------------------------------------
  보드: ESP32 DevKit (ESP32-WROOM-32)   /  Arduino IDE 보드 선택: "ESP32 Dev Module"
  추가 라이브러리: 없음 (ESP32 보드 패키지만 설치)

  배선
    ESP32 3V3        → RS485 모듈 VCC
    ESP32 GND        → RS485 모듈 GND
    ESP32 GPIO17(TX) → RS485 모듈 TXD 또는 DI
    ESP32 GPIO16(RX) → RS485 모듈 RXD 또는 RO
    (MAX485 8핀 모듈이면 DE와 RE를 묶어서 → GPIO4, 아래 RS485_DE_PIN을 4로)
    RS485 모듈 A+ → TR1D 15번,  B- → TR1D 16번

  Modbus 주소 (TR1D 통신 매뉴얼 MCT-TR1DC1 V2.4)
    PV  현재값      Input   301001 (0x03E8)
    DOT 소수점      Input   301002 (0x03E9)  0: 정수, 1: 0.0
    SV  설정값      Holding 400001 (0x0000)
    RUN/STOP        Coil    000001 (0x0000)  0: RUN, 1: STOP
*/
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "index_html.h"

// ================= 설정 (여기만 바꾸세요) =================
const char* WIFI_SSID = "공유기이름";       // 온실 공유기 Wi-Fi 이름
const char* WIFI_PASS = "공유기비밀번호";
const char* LOGIN_PIN = "1234";             // 웹 페이지 접속 비밀번호 (반드시 변경)

// 공유기 연결 실패 시 ESP32가 직접 Wi-Fi를 띄움 → 폰으로 접속 후 http://192.168.4.1
const char* AP_SSID = "Greenhouse-Boiler";
const char* AP_PASS = "boiler1234";         // 8자 이상

const uint8_t  DEVICE_ID   = 1;     // TR1D 파라미터 2-34 ADRS
const uint32_t BAUD        = 9600;  // 2-35 BPS (96 = 9600)
const uint32_t SERIAL_CFG  = SERIAL_8N2;  // 2-36 PRTY NONE, 2-37 STP 2 → 8N2
const int RS485_RX_PIN = 16;
const int RS485_TX_PIN = 17;
const int RS485_DE_PIN = -1;        // 자동 흐름제어 모듈: -1 / MAX485 모듈: 4

const float SV_MIN = 5, SV_MAX = 40;        // 폰에서 바꿀 수 있는 설정 온도 범위
const float LOW_ALARM = 8, HIGH_ALARM = 38; // 화면 경고 기준
const uint32_t POLL_MS = 5000;              // 컨트롤러 읽기 주기
const uint32_t HIST_SEC = 30;               // 그래프 기록 간격 (24시간 = 2880점)

// Cloudflare 중계 (집 밖에서 접속). 쓰지 않으면 CLOUD_URL을 "" 로
const char* CLOUD_URL  = "";                // 예: "https://greenhouse-boiler.내아이디.workers.dev"
const char* DEVICE_KEY = "";                // Cloudflare에 넣은 DEVICE_KEY와 같은 값
const uint32_t CLOUD_MS = 10000;            // 10초마다 동기화
// ==========================================================

const uint16_t REG_PV = 0x03E8, REG_DOT = 0x03E9, REG_SV = 0x0000, COIL_RUN = 0x0000;

HardwareSerial& RS485 = Serial2;
WebServer server(80);

// ---------- 상태 ----------
struct State {
  float pv = NAN, sv = NAN;
  int running = -1;          // 1 운전, 0 정지, -1 모름
  bool ok = false;
  String error = "시작 중";
  uint32_t updated = 0;      // 가동 후 초
  float scale = 1;
} st;

struct Point { uint32_t t; int16_t pv10, sv10; };
const int HIST_N = 24 * 3600 / HIST_SEC;
Point hist[HIST_N];
int histHead = 0, histCount = 0;
uint32_t lastHist = 0;

uint32_t nowSec() { return (uint32_t)(esp_timer_get_time() / 1000000ULL); }

// ---------- Modbus RTU ----------
String mbErr;

uint16_t crc16(const uint8_t* b, size_t n) {
  uint16_t c = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    c ^= b[i];
    for (int j = 0; j < 8; j++) c = (c & 1) ? (c >> 1) ^ 0xA001 : (c >> 1);
  }
  return c;
}

// req: 앞 6바이트 채워서 전달(CRC는 여기서 붙임). expect: 정상 응답 길이
bool mbTransact(uint8_t* req, uint8_t* resp, size_t expect) {
  uint16_t c = crc16(req, 6);
  req[6] = c & 0xFF; req[7] = c >> 8;
  while (RS485.available()) RS485.read();
  if (RS485_DE_PIN >= 0) digitalWrite(RS485_DE_PIN, HIGH);
  RS485.write(req, 8);
  RS485.flush();                                   // 송신 완료까지 대기
  if (RS485_DE_PIN >= 0) digitalWrite(RS485_DE_PIN, LOW);

  size_t n = 0;
  uint32_t t0 = millis();
  while (millis() - t0 < 300) {
    while (RS485.available() && n < expect) resp[n++] = RS485.read();
    if (n >= expect) break;
    if (n >= 5 && (resp[1] & 0x80)) break;         // 예외 응답(5바이트)
    delay(1);
  }
  if (n == 0) { mbErr = "응답 없음 (배선·통신 속도·국번 확인)"; return false; }
  if (n >= 5 && (resp[1] & 0x80)) {
    mbErr = "컨트롤러 거부 (예외 코드 " + String(resp[2]) + ")";
    if (req[1] == 0x05 || req[1] == 0x06) mbErr += " - 통신 쓰기 허가(COMW) 확인";
    return false;
  }
  if (n < expect) { mbErr = "응답이 짧음 (" + String(n) + "바이트)"; return false; }
  uint16_t rc = resp[expect - 2] | (resp[expect - 1] << 8);
  if (rc != crc16(resp, expect - 2)) { mbErr = "CRC 오류 (노이즈·A/B 배선 확인)"; return false; }
  if (resp[0] != DEVICE_ID) { mbErr = "다른 국번 응답"; return false; }
  delay(5);                                        // 프레임 간 간격
  return true;
}

bool readReg(uint8_t fc, uint16_t addr, int16_t& out) {          // fc 3 또는 4
  uint8_t q[8] = {DEVICE_ID, fc, (uint8_t)(addr >> 8), (uint8_t)addr, 0, 1}, r[7];
  if (!mbTransact(q, r, 7)) return false;
  out = (int16_t)((r[3] << 8) | r[4]);
  return true;
}
bool readCoil(uint16_t addr, bool& out) {
  uint8_t q[8] = {DEVICE_ID, 0x01, (uint8_t)(addr >> 8), (uint8_t)addr, 0, 1}, r[6];
  if (!mbTransact(q, r, 6)) return false;
  out = r[3] & 1;
  return true;
}
bool writeReg(uint16_t addr, int16_t val) {
  uint8_t q[8] = {DEVICE_ID, 0x06, (uint8_t)(addr >> 8), (uint8_t)addr, (uint8_t)((uint16_t)val >> 8), (uint8_t)val}, r[8];
  return mbTransact(q, r, 8);
}
bool writeCoil(uint16_t addr, bool on) {
  uint8_t q[8] = {DEVICE_ID, 0x05, (uint8_t)(addr >> 8), (uint8_t)addr, (uint8_t)(on ? 0xFF : 0x00), 0}, r[8];
  return mbTransact(q, r, 8);
}

void poll() {
  int16_t dot, pv, sv; bool stop;
  if (!readReg(4, REG_DOT, dot) || !readReg(4, REG_PV, pv) ||
      !readReg(3, REG_SV, sv) || !readCoil(COIL_RUN, stop)) {
    st.ok = false; st.error = mbErr;
    return;
  }
  st.scale = (dot == 1) ? 10 : 1;
  st.pv = pv / st.scale;
  st.sv = sv / st.scale;
  st.running = stop ? 0 : 1;          // 코일 0 = RUN
  st.ok = true; st.error = "";
  st.updated = nowSec();
  if (st.updated - lastHist >= HIST_SEC || histCount == 0) {
    lastHist = st.updated;
    hist[histHead] = {st.updated, (int16_t)lroundf(st.pv * 10), (int16_t)lroundf(st.sv * 10)};
    histHead = (histHead + 1) % HIST_N;
    if (histCount < HIST_N) histCount++;
  }
}

// ---------- 간단한 JSON 도우미 ----------
String num(float v, int d = 1) { return isnan(v) ? "null" : String(v, d); }
String esc(const String& s) { String o = s; o.replace("\\", "\\\\"); o.replace("\"", "\\\""); return o; }

// {"key": 값} 에서 값 문자열 추출 (따옴표 제거)
String jsonVal(const String& body, const char* key) {
  int k = body.indexOf(String("\"") + key + "\"");
  if (k < 0) return "";
  int c = body.indexOf(':', k);
  if (c < 0) return "";
  int i = c + 1;
  while (i < (int)body.length() && body[i] == ' ') i++;
  if (i < (int)body.length() && body[i] == '"') {
    int e = body.indexOf('"', i + 1);
    return e < 0 ? "" : body.substring(i + 1, e);
  }
  int e = i;
  while (e < (int)body.length() && body[e] != ',' && body[e] != '}') e++;
  String v = body.substring(i, e); v.trim();
  return v;
}

void sendJson(int code, const String& j) { server.send(code, "application/json; charset=utf-8", j); }
void sendErr(int code, const String& msg) { sendJson(code, "{\"error\":\"" + esc(msg) + "\"}"); }

// ---------- 로그인 ----------
String tokens[8]; int tokIdx = 0;
uint8_t failCount = 0; uint32_t lockUntil = 0;

String cookieTok() {
  String c = server.header("Cookie");
  int i = c.indexOf("tok=");
  if (i < 0) return "";
  int e = c.indexOf(';', i);
  return c.substring(i + 4, e < 0 ? c.length() : e);
}
bool authed() {
  String t = cookieTok();
  if (t.length() < 16) return false;
  for (auto& k : tokens) if (k == t) return true;
  return false;
}
#define NEED_AUTH() if (!authed()) { sendErr(401, "로그인이 필요합니다"); return; }

void handleLogin() {
  if (nowSec() < lockUntil) { sendErr(429, "잠시 후 다시 시도하세요"); return; }
  if (jsonVal(server.arg("plain"), "pin") != LOGIN_PIN) {
    if (++failCount >= 5) { lockUntil = nowSec() + 60; failCount = 0; }
    sendErr(403, "비밀번호가 틀렸습니다"); return;
  }
  failCount = 0;
  char t[33];
  for (int i = 0; i < 16; i++) sprintf(t + i * 2, "%02x", (uint8_t)esp_random());
  tokens[tokIdx] = t; tokIdx = (tokIdx + 1) % 8;
  server.sendHeader("Set-Cookie", String("tok=") + t + "; Path=/; HttpOnly; SameSite=Strict; Max-Age=2592000");
  sendJson(200, "{\"ok\":true}");
}

void handleLogout() {
  String t = cookieTok();
  for (auto& k : tokens) if (k == t) k = "";
  sendJson(200, "{\"ok\":true}");
}

void handleStatus() {
  NEED_AUTH();
  String j = "{";
  j += "\"ok\":" + String(st.ok ? "true" : "false");
  if (st.error.length()) j += ",\"error\":\"" + esc(st.error) + "\"";
  else j += ",\"error\":null";
  j += ",\"pv\":" + num(st.pv) + ",\"sv\":" + num(st.sv);
  j += ",\"running\":" + String(st.running < 0 ? "null" : (st.running ? "true" : "false"));
  j += ",\"updated\":" + String(st.updated ? String(st.updated) : String("null"));
  j += ",\"now\":" + String(nowSec());
  j += ",\"sv_min\":" + num(SV_MIN) + ",\"sv_max\":" + num(SV_MAX);
  j += ",\"low_alarm\":" + num(LOW_ALARM) + ",\"high_alarm\":" + num(HIGH_ALARM);
  j += ",\"has_run\":true,\"sim\":false}";
  sendJson(200, j);
}

void handleHistory() {
  NEED_AUTH();
  float hours = server.hasArg("hours") ? server.arg("hours").toFloat() : 6;
  uint32_t now = nowSec(), span = (uint32_t)(hours * 3600);
  uint32_t since = now > span ? now - span : 0;
  int start = (histHead - histCount + HIST_N) % HIST_N, sel = 0;
  for (int i = 0; i < histCount; i++) if (hist[(start + i) % HIST_N].t >= since) sel++;
  int step = max(1, sel / 300);
  String j; j.reserve(8000);
  j = "{\"now\":" + String(now) + ",\"points\":[";
  int k = 0; bool first = true;
  for (int i = 0; i < histCount; i++) {
    const Point& p = hist[(start + i) % HIST_N];
    if (p.t < since) continue;
    if (k++ % step) continue;
    if (!first) j += ',';
    first = false;
    j += "[" + String(p.t) + "," + String(p.pv10 / 10.0, 1) + "," + String(p.sv10 / 10.0, 1) + "]";
  }
  j += "]}";
  sendJson(200, j);
}

void handleSv() {
  NEED_AUTH();
  String v = jsonVal(server.arg("plain"), "sv");
  float sv = v.toFloat();
  if (v.length() == 0 || isnan(sv)) { sendErr(400, "숫자를 입력하세요"); return; }
  if (sv < SV_MIN || sv > SV_MAX) { sendErr(400, String((int)SV_MIN) + "~" + String((int)SV_MAX) + "℃ 범위만 설정할 수 있습니다"); return; }
  if (st.updated == 0) { sendErr(502, "컨트롤러와 아직 통신하지 못했습니다"); return; }
  if (!writeReg(REG_SV, (int16_t)lroundf(sv * st.scale))) { sendErr(502, "설정 실패: " + mbErr); return; }
  poll();
  sendJson(200, "{\"ok\":true,\"sv\":" + num(st.sv) + "}");
}

void handleRun() {
  NEED_AUTH();
  bool run = jsonVal(server.arg("plain"), "run") == "true";
  if (!writeCoil(COIL_RUN, !run)) { sendErr(502, "변경 실패: " + mbErr); return; }   // 코일 1 = STOP
  poll();
  sendJson(200, "{\"ok\":true,\"running\":" + String(st.running == 1 ? "true" : "false") + "}");
}

// ---------- Cloudflare 중계 ----------
String cloudAcks;            // 다음 동기화 때 보낼 명령 처리 결과
bool cloudSoon = false;      // 명령 처리 직후 곧바로 다시 보고

void runCloudCmd(long id, const String& type, float v) {
  bool ok = false; String e;
  if (st.updated == 0) e = "컨트롤러와 아직 통신하지 못함";
  else if (type == "sv") {
    if (v < SV_MIN || v > SV_MAX) e = "허용 범위 밖";
    else if (!(ok = writeReg(REG_SV, (int16_t)lroundf(v * st.scale)))) e = mbErr;
  } else if (type == "run") {
    if (!(ok = writeCoil(COIL_RUN, v < 0.5))) e = mbErr;            // 코일 1 = STOP
  } else e = "알 수 없는 명령";
  Serial.printf("원격 명령 #%ld %s %.1f → %s\n", id, type.c_str(), v, ok ? "성공" : e.c_str());
  if (cloudAcks.length()) cloudAcks += ',';
  cloudAcks += "{\"id\":" + String(id) + ",\"ok\":" + (ok ? "true" : "false");
  if (!ok) cloudAcks += ",\"error\":\"" + esc(e) + "\"";
  cloudAcks += "}";
}

void cloudSync() {
  if (!strlen(CLOUD_URL) || WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure tls;
  tls.setInsecure();                 // 인증서 검증 생략 (DEVICE_KEY로 보호)
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(tls, String(CLOUD_URL) + "/device/sync")) return;
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Key", DEVICE_KEY);
  String b = "{\"ok\":" + String(st.ok ? "true" : "false");
  b += ",\"pv\":" + num(st.pv) + ",\"sv\":" + num(st.sv);
  b += ",\"running\":" + String(st.running < 0 ? "null" : (st.running ? "true" : "false"));
  if (st.error.length()) b += ",\"error\":\"" + esc(st.error) + "\"";
  b += ",\"acks\":[" + cloudAcks + "]}";
  int code = http.POST(b);
  if (code != 200) {
    Serial.printf("클라우드 동기화 실패: %d %s\n", code, code < 0 ? http.errorToString(code).c_str() : "");
    http.end();
    return;
  }
  cloudAcks = "";
  String r = http.getString();
  http.end();
  int done = 0, pos = 0;
  while (pos < (int)r.length()) {                 // "cmd <id> <type> <값>" 줄 단위
    int e = r.indexOf('\n', pos); if (e < 0) e = r.length();
    String line = r.substring(pos, e); pos = e + 1;
    long id; char type[8]; float v;
    if (sscanf(line.c_str(), "cmd %ld %7s %f", &id, type, &v) == 3) { runCloudCmd(id, type, v); done++; }
  }
  if (done) { poll(); cloudSoon = true; }
}

// ---------- 시작 ----------
void setup() {
  Serial.begin(115200);
  if (RS485_DE_PIN >= 0) { pinMode(RS485_DE_PIN, OUTPUT); digitalWrite(RS485_DE_PIN, LOW); }
  RS485.begin(BAUD, SERIAL_CFG, RS485_RX_PIN, RS485_TX_PIN);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("공유기 연결 중");
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { delay(500); Serial.print('.'); }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n접속 주소: http://%s  (신호 세기 %d dBm)\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.printf("\n공유기 연결 실패 → ESP32 자체 Wi-Fi '%s' 시작. 접속 주소: http://%s\n",
                  AP_SSID, WiFi.softAPIP().toString().c_str());
  }

  const char* hdrs[] = {"Cookie"};
  server.collectHeaders(hdrs, 1);
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", INDEX_HTML); });
  server.on("/api/login", HTTP_POST, handleLogin);
  server.on("/api/logout", HTTP_POST, handleLogout);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/history", HTTP_GET, handleHistory);
  server.on("/api/sv", HTTP_POST, handleSv);
  server.on("/api/run", HTTP_POST, handleRun);
  server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
  server.begin();
  poll();
}

uint32_t lastPoll = 0, lastCloud = 0;
void loop() {
  server.handleClient();
  if (millis() - lastPoll >= POLL_MS) {
    lastPoll = millis();
    poll();
    if (!st.ok) Serial.println("통신 오류: " + st.error);
  }
  if (cloudSoon || millis() - lastCloud >= CLOUD_MS) {
    cloudSoon = false;
    lastCloud = millis();
    cloudSync();
  }
}
