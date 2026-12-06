# ESP32 버전 (PC 없이 ESP32가 직접 웹 페이지 제공)

보드: ESP32-WROOM-32 (ESP32 DevKit) + RS485 모듈. 연결도는 `../esp32-wiring.png`.

## 1. Arduino IDE 준비 (처음 한 번)

1. [Arduino IDE](https://www.arduino.cc/en/software) 설치
2. 파일 → 기본 설정 → "추가 보드 관리자 URL"에 입력:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. 도구 → 보드 → 보드 매니저 → `esp32` (Espressif Systems) 설치
4. 도구 → 보드 → **ESP32 Dev Module** 선택
5. ESP32를 USB로 PC에 연결 → 도구 → 포트에서 COM 번호 선택
   (포트가 안 보이면 CP210x 또는 CH340 USB 드라이버 설치)

추가 라이브러리는 필요 없습니다.

## 2. 설정 바꾸기

`greenhouse_boiler/greenhouse_boiler.ino`를 열고 맨 위 "설정" 부분만 고칩니다.

| 항목 | 내용 |
|---|---|
| `WIFI_SSID`, `WIFI_PASS` | 온실 공유기 Wi-Fi 이름과 비밀번호 |
| `LOGIN_PIN` | 웹 페이지 비밀번호 (**반드시 변경**) |
| `RS485_DE_PIN` | 자동 흐름제어 모듈은 `-1`, MAX485 모듈은 `4` |
| `DEVICE_ID`, `BAUD`, `SERIAL_CFG` | TR1D 출하값(국번 1, 9600, 8N2)이면 그대로 |
| `SV_MIN`, `SV_MAX` | 폰에서 바꿀 수 있는 설정 온도 범위 |

집 밖에서도 쓰려면 `CLOUD_URL`, `DEVICE_KEY`도 넣습니다 (`../cloudflare/README.md` 참고).

## 3. 업로드

업로드 버튼(→) 클릭. "Connecting..."에서 멈추면 보드의 **BOOT 버튼**을 누르고 있다가 업로드가 시작되면 뗍니다.

## 4. 접속 주소 확인

도구 → 시리얼 모니터 (속도 **115200**) → 보드의 EN(리셋) 버튼을 누르면:

```
접속 주소: http://192.168.0.23  (신호 세기 -62 dBm)
```

폰을 같은 공유기에 연결하고 그 주소로 접속합니다.

- 신호 세기: -70 dBm보다 좋으면(숫자가 작으면) 양호, -80 이하면 불안정
- 공유기 연결에 실패하면 ESP32가 직접 Wi-Fi(`Greenhouse-Boiler`, 비번 `boiler1234`)를 띄웁니다.
  폰으로 그 Wi-Fi에 붙고 `http://192.168.4.1`로 접속하세요.
- 공유기에서 ESP32에 **고정 IP**를 주면 주소가 바뀌지 않습니다.

## 5. 통신 오류가 날 때 (시리얼 모니터에 표시)

| 메시지 | 확인할 것 |
|---|---|
| 응답 없음 | ① 모듈 TX·RX 선 바꾸기 ② A·B 선 바꾸기 ③ TR1D 통신 설정(9600, 정지비트 2, 국번 1) |
| CRC 오류 | 노이즈. 선을 짧게, 꼬임선 사용, 전원선과 떨어뜨리기 |
| 컨트롤러 거부 ... COMW 확인 | TR1D 2그룹 2-39 `COMW`를 `EN.A`로 |

## 참고

- ESP32에는 시계가 없어서 그래프 시간은 폰 시계를 기준으로 표시합니다.
  ESP32가 재부팅되면 그래프 기록은 지워집니다. 설정 온도는 컨트롤러에 저장되므로 그대로입니다.
- 웹 화면(`../static/index.html`)을 고쳤다면 `python esp32/make_index_h.py`로 `index_html.h`를 다시 만든 뒤 업로드합니다.
- 이 펌웨어는 ESP32 컴파일러로 빌드해 보지 못했습니다(작업 환경 네트워크 제한).
  업로드 중 오류가 나면 메시지를 그대로 알려 주세요.
