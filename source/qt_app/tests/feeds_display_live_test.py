"""Readback parity test for autonomous info screens without needing internet."""
import ctypes
import json
import sys
import time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pc_to_clock_test import ROOT, Parameters, open_port, command, state


def main():
    p = open_port();original = None
    report = {}
    changed = {"netData": 1, "feedNight": 1, "night": 0, "autoB": 0, "bright": 80, "color": "ffffff", "feedRules": "000505" * 18}
    try:
        before = state(p);original = before["s"]
        command(p, f"time {int(time.time())} {original['gmt']}", b"ok")
        for key, value in changed.items():command(p, f"set {key} {value}", b"ok")
        command(p, "feed show 8", b"ok");time.sleep(1)
        current = state(p)
        assert current["feeds"]["active"] == 8 and current["t"]["remote"] == 0
        frame = bytes.fromhex(command(p, "frame", b"FRAME ").decode())
        assert frame != bytes(384)
        parameters = Parameters();parameters.font=original["font"];parameters.color=0xffffff;parameters.bright=current["t"]["brightness"]
        parameters.info.active=True;parameters.info.duration=10000;parameters.info.text=current["feeds"]["values"][8].encode()
        library=ctypes.CDLL(str(ROOT / "build/qt/clockengine.dll"));render=library.clock_render
        render.argtypes=[ctypes.POINTER(Parameters),ctypes.c_int,ctypes.c_int,ctypes.c_uint32,ctypes.POINTER(ctypes.c_uint8),ctypes.POINTER(ctypes.c_uint8)];render.restype=None
        raw=(ctypes.c_uint8*384)();shown=(ctypes.c_uint8*384)();match=False
        # Scrolling is quantized to integer columns. Check all possible positions,
        # not an incorrectly assumed equality of PC/device monotonic clocks.
        for elapsed in range(0,10000,20):
            parameters.info.elapsed=elapsed;render(ctypes.byref(parameters),0,0,0,raw,shown)
            if bytes(shown)==frame:match=True;break
        assert match, "Native/firmware info-screen RGB mismatch"
        command(p, "feed show 9", b"ok");time.sleep(.3);weekday=state(p);assert weekday["feeds"]["active"]==9
        weekday_frame=bytes.fromhex(command(p,"frame",b"FRAME ").decode())
        parameters.info.text=weekday["feeds"]["values"][9].encode();parameters.info.elapsed=0
        render(ctypes.byref(parameters),0,0,0,raw,shown)
        assert bytes(shown)==weekday_frame,"Native/firmware clock-style LETTER RGB mismatch"
        report={"pass":True,"autonomous_date_and_weekday":True,"exact_pc_device_info_rgb":True,"exact_weekday_letter_rgb":True,"selected_clock_font":original["font"],"pixels":128,"ap":current["t"]["ap"],"free_heap":current["t"]["freeHeap"]}
    finally:
        if original:
            command(p, "set netData 0", b"ok")
            for key in changed:command(p, f"set {key} {original[key]}", b"ok")
            command(p,"save",b"ok");after=state(p);assert after["s"]==original
            report["settings_restored"]=True
        p.close()
    (ROOT / "build/internet-display-live-results.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
    print(json.dumps(report))


if __name__ == "__main__":main()
