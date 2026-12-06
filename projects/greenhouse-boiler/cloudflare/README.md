# Cloudflare 중계 서버 (집 밖에서 폰으로 접속)

```
[TR1D] ─RS485─ [ESP32] ──인터넷(10초마다)──▶ [Cloudflare Worker] ◀── 폰 (어디서든)
                       ◀── 대기 중인 명령 ──
```

- ESP32가 10초마다 Cloudflare에 현재 상태를 보내고, 폰에서 남긴 명령을 받아 실행합니다.
- 그래서 폰에서 설정 온도를 바꾸면 **최대 10초 뒤** 실제로 적용됩니다.
  그 사이 화면에는 "⏳ 온실 장치로 전달 중"이 표시됩니다.
- 온실 공유기에 포트포워딩 같은 설정은 필요 없습니다. ESP32가 밖으로 연결하는 방식입니다.
- 45초 넘게 ESP32 소식이 없으면 화면에 "온실 장치 연결 끊김"이 뜹니다.
- 그래프는 7일치를 보관합니다. ESP32가 재부팅돼도 지워지지 않습니다.
- 무료 요금제로 충분합니다. 하루 약 9천 건의 요청이 쓰이고, 무료 한도는 10만 건입니다.

## 배포 (처음 한 번, PC에서)

1. **Cloudflare 가입**: https://dash.cloudflare.com/sign-up 에서 무료로 가입하고 이메일 인증을 마칩니다.
2. **Node.js 설치**: https://nodejs.org 에서 LTS 버전을 설치합니다.
3. **이 폴더 받기**: GitHub 저장소에서 Code → Download ZIP으로 받아 압축을 풉니다.
4. 명령 프롬프트(또는 터미널)에서 이 폴더로 이동합니다.
   ```
   cd projects/greenhouse-boiler/cloudflare
   npm install
   npx wrangler login
   ```
   브라우저가 열리면 **Allow**를 누릅니다.
5. **비밀값 3개**를 넣습니다. 각 명령 뒤에 값을 입력하라고 나옵니다.
   ```
   npx wrangler secret put PIN
   npx wrangler secret put DEVICE_KEY
   npx wrangler secret put SESSION_SECRET
   ```
   | 이름 | 넣을 값 |
   |---|---|
   | `PIN` | 폰 접속 비밀번호. **6자리 이상** 권장 (인터넷에 공개되는 화면이므로) |
   | `DEVICE_KEY` | ESP32 전용 비밀 키. 아무 영문·숫자 **32자 이상** (예: 키보드로 막 친 긴 문자열) |
   | `SESSION_SECRET` | 로그인 유지용. 아무 영문·숫자 32자 이상 (DEVICE_KEY와 다르게) |

   처음 실행하면 Worker를 먼저 만들지 묻습니다. `Y`를 누르세요.
6. **배포**합니다.
   ```
   npx wrangler deploy
   ```
   처음이면 workers.dev 하위 주소 이름을 정하라고 나옵니다. 끝나면 주소가 나옵니다.
   예: `https://greenhouse-boiler.내아이디.workers.dev`
7. **ESP32 설정**: `esp32/greenhouse_boiler/greenhouse_boiler.ino` 위쪽에 넣고 다시 업로드합니다.
   ```cpp
   const char* CLOUD_URL  = "https://greenhouse-boiler.내아이디.workers.dev";
   const char* DEVICE_KEY = "5번에서 넣은 DEVICE_KEY";
   ```
8. **폰에서 접속**: 6번 주소를 열고 PIN으로 로그인합니다.
   브라우저 메뉴의 **"홈 화면에 추가"**를 누르면 앱처럼 쓸 수 있습니다.

## 설정 바꾸기

`wrangler.toml`의 `[vars]`에서 바꾼 뒤 `npx wrangler deploy`를 다시 실행합니다.

| 항목 | 내용 |
|---|---|
| `SV_MIN`, `SV_MAX` | 폰에서 바꿀 수 있는 설정 온도 범위 |
| `LOW_ALARM`, `HIGH_ALARM` | 화면 경고 기준 |

ESP32 쪽에도 같은 범위 검사(`SV_MIN`, `SV_MAX`)가 있습니다. 바꿀 때는 양쪽을 맞추세요.

## 보안

- 폰 접속: PIN 로그인. 5번 틀리면 1분 동안 잠기고, 로그인은 30일 유지됩니다.
- ESP32 접속: `DEVICE_KEY`를 모르면 상태를 보내거나 명령을 받아 갈 수 없습니다.
- ESP32는 인증서 검증을 생략합니다(`setInsecure`). 온실 공유기 안에 악의적인 장치가 없다는 전제입니다.
- 보일러 자체의 과열 방지 장치는 그대로 두세요. 원격 제어는 설정값만 바꿉니다.

## 로컬 테스트 (개발용)

`.dev.vars` 파일에 비밀값을 넣고 `npx wrangler dev`를 실행합니다. 이 파일은 git에 올라가지 않습니다.
