# 인계 문서: 온실 보일러 원격 제어 (다른 Claude 세션용)

이 파일 하나로 지금까지의 맥락을 파악할 수 있게 정리했습니다. 2026-12-10 기준.

## 목표
온실 보일러 온도조절기 **Autonics TR1D-T4RR**를 스마트폰으로 보고 제어하기.

## 현장 상황
- TR1D는 금속 제어함의 DIN 레일에 설치. 화면 기준 현재 약 15℃, OUT1(가열) 동작 중.
- 덕트에 "히트펌프 TIC" 라벨이 있음. 보일러용인지 히트펌프용인지 **사용자 확인 필요**.
- 통신 단자 15(A+)·16(B−)은 비어 있는 것으로 보임 (사진상, 미확정).
- 환경제어 PC가 있는 건물과 약 50m 떨어져 있음. 온실 공유기에 인터넷 있음.
- 사용자는 Debian 12 리눅스 노트북에 Claude Code CLI 설치 완료.

## TR1D 통신 (매뉴얼로 확정)
- RS485, Modbus RTU. 출하값: 국번 1, **9600bps, 8bit, 패리티 None, 정지비트 2**, 응답 대기 20ms
- 파라미터 2그룹: 2-33 PRCL, 2-34 ADRS, 2-35 BPS, 2-36 PRTY, 2-37 STP, 2-38 RSWT, **2-39 COMW(통신 쓰기, 출하값 EN.A)**
- 1-1 LOCK이 걸려 있으면 2그룹 변경 불가
- EEPROM 쓰기 수명 약 100만 회 → 설정값을 자동으로 자주 쓰지 말 것

| 항목 | 번지 (0부터 센 주소) | Function |
|---|---|---|
| PV 현재값 | 301001 (0x03E8) | 04 |
| DOT 소수점 | 301002 (0x03E9) | 04 (0: 정수, 1: 0.0) |
| SV 설정값 | 400001 (0x0000) | 03 / 06 |
| RUN/STOP | 코일 000001 (0x0000) | 01 / 05 (0: RUN, 1: STOP) |
| LOCK | 400051 (0x0032) | 03 / 06 |

## 만들어 둔 것 (이 폴더)
| 경로 | 내용 | 검증 상태 |
|---|---|---|
| `app.py`, `static/index.html`, `config.example.json` | Python(Flask + pymodbus) 웹 앱. sim / tcp / serial 모드 | 시뮬레이션, 가짜 Modbus 장치로 읽기·쓰기 확인. **실물 미검증** |
| `esp32/greenhouse_boiler/` | ESP32(WROOM-32) 펌웨어. 직접 웹 화면 제공 + Cloudflare 동기화 | **컴파일 미검증** (이전 환경에서 툴체인 다운로드 불가) |
| `cloudflare/` | Cloudflare Worker + Durable Object 중계 서버 | wrangler dev로 가짜 ESP32와 전체 흐름 확인. **실배포 안 함** |
| `esp32-wiring.png`, `power-wiring.png` | 연결 그림 | |

## 진행 계획 (사용자 합의)
1. **지금**: 리눅스 노트북 + USB-RS485 변환기(쿠팡 Coms JA397 추천, RS485 스위치 위치 주의)로 통신 테스트
2. 성공하면 제어함 안 Wi-Fi 신호 확인
3. 상시 설치는 **ESP32 + 절연형 RS485 모듈(Waveshare TTL TO RS485 (C) 등) + Cloudflare** 방식이 추천안. Wi-Fi가 약하면 외장 안테나 보드(ESP32-WROOM-32U) 또는 PC까지 유선(SCM-US48I + 서지보호기) 검토

## 노트북 테스트 방법
```bash
sudo usermod -aG dialout $USER        # 다시 로그인 필요
ls /dev/ttyUSB*                       # 안 보이면: sudo apt remove brltty
cd projects/greenhouse-boiler
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
cp config.example.json config.json    # mode: "serial", port: "/dev/ttyUSB0", pin 변경
.venv/bin/python app.py               # http://localhost:8080
```
- 배선: 변환기 A+ → TR1D 15번, B− → 16번. 작업은 TR1D 전원 차단 후. 7·8번은 220V.
- 안 되면: A·B 바꾸기 → 컨트롤러 통신 설정 확인 → COMW 확인
- 쓰기 테스트는 설정 온도를 0.5℃만 바꿨다가 원래대로 되돌릴 것

## 안전 원칙
- 보일러 자체 과열 방지 장치와 AL1 알람은 그대로 둔다. 원격 제어는 설정값만 바꾼다.
- 폰에서 바꿀 수 있는 설정 범위는 5~40℃로 제한되어 있음 (`sv_min`/`sv_max`).
