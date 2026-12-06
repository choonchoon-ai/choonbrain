# 온실 보일러 웹 제어 (Autonics TR1D-T4RR)

스마트폰 브라우저로 온실 보일러 온도조절기를 보고 조작하는 작은 웹 앱.

- 현재 온도, 설정 온도, 운전 상태를 10초마다 갱신
- 설정 온도 변경: ±0.5℃ 단위, 허용 범위(`sv_min`~`sv_max`) 밖은 거부
- 저온·고온·통신 끊김 경고, 최근 24시간 온도 그래프
- 비밀번호(PIN) 로그인: 5번 틀리면 1분 동안 잠김

## 구성

```
[TR1D 15·16번 RS485] ──꼬임선── [RS485-WiFi 변환기(EW11 등) 또는 USB-RS485 동글]
                                         │
                          [라즈베리파이/미니PC: app.py] ── 폰 브라우저
```

> GitHub Pages(위키 사이트)에는 올리지 않습니다. 온실 안 장비와 통신해야 하고,
> 보일러 제어 화면이 공개되면 위험하기 때문입니다.

## 설치·실행

```bash
pip install -r requirements.txt
cp config.example.json config.json   # 그리고 config.json 수정
python app.py                        # → http://<이 컴퓨터 IP>:8080
```

처음에는 `"mode": "sim"`(시뮬레이션)으로 화면을 확인하고, 장비를 연결한 뒤 `tcp`나 `serial`로 바꿉니다.

## 꼭 확인할 설정 (config.json)

| 항목 | 내용 |
|---|---|
| `pin` | 접속 비밀번호. 기본값 1234는 반드시 바꾸세요 |
| `mode` | `tcp`: Wi-Fi 변환기 / `serial`: USB 동글 |
| `device_id` | 컨트롤러 통신 국번 |
| `registers` | PV·SV·RUN 주소. TR1D 통신 매뉴얼(MCT-TR1DC1 V2.4) 기준으로 설정됨 (아래 표) |
| `scale` | `auto`면 컨트롤러 소수점 설정을 읽어 자동 결정 |
| `sv_min`/`sv_max` | 폰에서 바꿀 수 있는 설정 온도 범위 |

TR1D 통신 출하값(설치 매뉴얼 기준): **Modbus RTU, 국번 1~127, 9600bps, 데이터 8bit, 패리티 None, 정지비트 2bit, 응답 대기 20ms**.
변환기(EW11 등)도 이 값에 맞춥니다. 특히 정지비트가 2bit인 점에 주의하세요.

> 설정값은 EEPROM에 저장되며 쓰기 수명이 약 100만 회입니다. 앱은 버튼을 누를 때만 쓰므로 문제없지만,
> 자동화로 설정 온도를 자주 바꾸는 기능은 만들지 마세요.

컨트롤러 쪽 파라미터 (제품 매뉴얼 기준, 파라미터 2그룹):

| 번호 | 표시 | 내용 | 출하값 |
|---|---|---|---|
| 2-33 | PRCL | 통신 프로토콜 | RTU |
| 2-34 | ADRS | 통신 국번 (1~99) | 1 |
| 2-35 | BPS | 통신 속도 (×100bps) | 96 |
| 2-36 | PRTY | 패리티 | NONE |
| 2-37 | STP | 스톱 비트 | 2 |
| 2-38 | RSWT | 응답 대기 (ms) | 20 |
| 2-39 | COMW | **통신 쓰기 허가** (EN.A / DIS.A) | EN.A |

- 진입: 운전 모드에서 [M] 키 2초 이상 → [▲][▼]로 파라미터 2그룹 선택 → [M]
- 1-1 LOCK(잠금)이 LOC1 이상이면 2그룹을 바꿀 수 없습니다.

## Modbus 주소 (TR1D 통신 매뉴얼 V2.4)

| 항목 | 번지 (주소) | Function | 비고 |
|---|---|---|---|
| 현재값 PV | 301001 (0x03E8) | 04 읽기 | -1999~9999 |
| 소수점 DOT | 301002 (0x03E9) | 04 읽기 | 0: 정수, 1: 0.0 |
| 설정값 SV | 400001 (0x0000) | 03 읽기 / 06 쓰기 | L-SV ~ H-SV 범위 |
| 운전/정지 | 000001 (0x0000) | 01 읽기 / 05 쓰기 | 0: RUN, 1: STOP |
| 잠금 LOCK | 400051 (0x0032) | 03 / 06 | 0: OFF ~ 3: LOC3 |

## 밖에서 접속하기

공유기 포트포워딩으로 직접 여는 방식은 권하지 않습니다. 대신:

- **Tailscale**(추천): 라즈베리파이와 폰에 설치 → 폰에서 `http://<tailscale IP>:8080`
- 또는 Cloudflare Tunnel (HTTPS 주소 발급)

## 안전 수칙

- 보일러 자체의 과열 방지 장치와 컨트롤러 AL1 알람은 그대로 둡니다
- 통신이 끊겨도 컨트롤러는 마지막 설정값으로 계속 제어합니다
- 220V 배선 작업은 전원을 차단하고 하거나 전기 기사에게 맡깁니다

## 자동 시작 (라즈베리파이)

`/etc/systemd/system/greenhouse.service`:

```ini
[Unit]
Description=Greenhouse boiler web
After=network-online.target

[Service]
WorkingDirectory=/home/pi/greenhouse-boiler
ExecStart=/usr/bin/python3 app.py
Restart=always
User=pi

[Install]
WantedBy=multi-user.target
```

`sudo systemctl enable --now greenhouse`
