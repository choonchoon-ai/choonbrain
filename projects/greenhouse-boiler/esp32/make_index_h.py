"""static/index.html → esp32/greenhouse_boiler/index_html.h 로 변환 (웹 화면을 바꾼 뒤 실행)."""
from pathlib import Path
base = Path(__file__).resolve().parent
html = (base.parent / "static" / "index.html").read_text(encoding="utf-8")
assert ')rawliteral"' not in html
out = base / "greenhouse_boiler" / "index_html.h"
out.write_text('// 자동 생성 파일: esp32/make_index_h.py 로 만듦. 직접 고치지 마세요.\n#pragma once\n'
               'const char INDEX_HTML[] PROGMEM = R"rawliteral(' + html + ')rawliteral";\n', encoding="utf-8")
print("생성:", out)
