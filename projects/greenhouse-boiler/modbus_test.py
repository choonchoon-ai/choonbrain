"""TR1D 통신 테스트 (웹 앱 없이 한 번에 확인).

사용법
  읽기만:        python modbus_test.py /dev/ttyUSB0
  쓰기 테스트:   python modbus_test.py /dev/ttyUSB0 --write-test
  다른 설정:     python modbus_test.py /dev/ttyUSB0 --baud 9600 --parity N --stopbits 2 --id 1
  (개발용) TCP:  python modbus_test.py tcp:127.0.0.1:5020

--write-test 는 설정 온도를 0.5℃(또는 1℃) 올렸다가 5초 뒤 원래 값으로 되돌립니다.
"""
import argparse
import sys
import time

from pymodbus.client import ModbusSerialClient, ModbusTcpClient

PV, DOT, SV_IN, SV, RUN_COIL = 0x03E8, 0x03E9, 0x03EB, 0x0000, 0x0000


def s16(v):
    return v - 65536 if v > 32767 else v


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", help="/dev/ttyUSB0, COM3, 또는 tcp:호스트:포트")
    ap.add_argument("--baud", type=int, default=9600)
    ap.add_argument("--parity", default="N", choices=["N", "E", "O"])
    ap.add_argument("--stopbits", type=int, default=2, choices=[1, 2])
    ap.add_argument("--id", type=int, default=1, help="TR1D 국번 (ADRS)")
    ap.add_argument("--write-test", action="store_true")
    a = ap.parse_args()

    if a.port.startswith("tcp:"):
        _, host, port = a.port.split(":")
        c = ModbusTcpClient(host, port=int(port), timeout=2)
    else:
        c = ModbusSerialClient(port=a.port, baudrate=a.baud, parity=a.parity,
                               stopbits=a.stopbits, bytesize=8, timeout=1)
    print(f"연결: {a.port}  {a.baud}bps 8{a.parity}{a.stopbits}  국번 {a.id}")
    if not c.connect():
        sys.exit("❌ 포트를 열 수 없습니다. 포트 이름, 권한(dialout 그룹), 케이블을 확인하세요.")

    def rd(fn, addr, name):
        r = fn(addr, count=1, device_id=a.id)
        if r.isError():
            sys.exit(f"❌ {name} 읽기 실패: {r}\n"
                     "   → ① A·B 선 바꾸기 ② 변환기 RS485 모드 ③ TR1D 통신 설정(속도·패리티·정지비트·국번) 확인")
        return r

    dot = rd(c.read_input_registers, DOT, "소수점").registers[0]
    scale = 10 if dot == 1 else 1
    pv = s16(rd(c.read_input_registers, PV, "현재값").registers[0]) / scale
    sv = s16(rd(c.read_holding_registers, SV, "설정값").registers[0]) / scale
    stop = rd(c.read_coils, RUN_COIL, "운전 상태").bits[0]
    print("✅ 통신 성공")
    print(f"   현재 온도 PV : {pv}℃")
    print(f"   설정 온도 SV : {sv}℃")
    print(f"   소수점       : {'0.0' if dot == 1 else '정수'}")
    print(f"   운전 상태    : {'정지(STOP)' if stop else '운전(RUN)'}")
    print("   → 컨트롤러 화면의 값과 같은지 확인하세요.")

    if a.write_test:
        step = 0.5 if scale == 10 else 1
        new = sv + step
        print(f"\n쓰기 테스트: 설정 온도 {sv} → {new}℃")
        r = c.write_register(SV, int(round(new * scale)) & 0xFFFF, device_id=a.id)
        if r.isError():
            sys.exit(f"❌ 쓰기 실패: {r}\n   → TR1D 파라미터 2-39 COMW 가 EN.A 인지, 1-1 LOCK 이 OFF 인지 확인")
        now = s16(rd(c.read_holding_registers, SV, "설정값").registers[0]) / scale
        print(f"   읽어 보니 {now}℃ ({'✅ 반영됨' if now == new else '❌ 반영 안 됨'}) - 컨트롤러 화면도 확인하세요")
        time.sleep(5)
        c.write_register(SV, int(round(sv * scale)) & 0xFFFF, device_id=a.id)
        back = s16(rd(c.read_holding_registers, SV, "설정값").registers[0]) / scale
        print(f"   원래 값으로 복구: {back}℃ {'✅' if back == sv else '❌ 화면에서 직접 확인·복구하세요!'}")
    c.close()


if __name__ == "__main__":
    main()
