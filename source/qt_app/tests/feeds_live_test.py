"""Opt-in COM5 internet test using EXISTING saved router credentials.
Temporarily uses public provider test coordinates, restores every changed
setting, and never prints SSID/password. No credentials are guessed or changed.
"""
import json
import time
import subprocess
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pc_to_clock_test import ROOT, open_port, command, state


def main():
    p = open_port()
    original = None
    report = {"pass": False}
    changed = {"netData": 1, "netAutoTZ": 0, "feedNight": 1, "feedStale": 0,
               "coinRub": 0, "night": 0, "showIp": 0, "location": "55.75,37.62",
               "place": "Provider test", "apOnly": 0, "feedRules": "100103" * 18,
               "autoB": 0, "bright": 100, "color": "ffffff"}
    try:
        before = state(p)
        assert before.get("feeds", {}).get("version") == 1, "Internet firmware not installed"
        original = before["s"]
        (ROOT / "backups" / f"internet-test-settings-{int(time.time())}.json").write_text(json.dumps(before, ensure_ascii=False, indent=2), encoding="utf-8")
        assert original.get("ssid"), "No saved router SSID; configure home Wi-Fi first"
        command(p, f"time {int(time.time())} {original['gmt']}", b"ok")
        for k, v in changed.items():
            command(p, f"set {k} {v}", b"ok")
        command(p, "save", b"ok")
        command(p, "wifi_connect", b"ok")
        # Close the controller: all fetching below must happen autonomously.
        p.close();p = None
        time.sleep(15)
        p = open_port()
        deadline = time.monotonic() + 65
        current = state(p)
        while time.monotonic() < deadline:
            if current["t"]["wifi"] == 2 and all(s["ok"] for s in current["feeds"]["sources"][:3]) and current["feeds"]["available"] == (1 << 18) - 1:
                break
            time.sleep(2)
            current = state(p)
        report.update(wifi=current["t"]["wifi"], ap=current["t"]["ap"], sources=current["feeds"]["sources"], available=current["feeds"]["available"], values=current["feeds"]["values"], tls_ms=current["feeds"]["connectMs"], min_heap=current["feeds"].get("minHeap"), tls_error=current["feeds"].get("tlsError"))
        if current["t"]["wifi"] != 2:
            report["blocked"] = "Saved router credentials did not connect; configure available 2.4 GHz Wi-Fi"
            return
        assert all(s["ok"] for s in current["feeds"]["sources"][:3]), "Provider fetch failed; see source status in report"
        assert current["feeds"]["available"] == (1 << 18) - 1, "Missing one of 18 values"
        assert len(json.dumps(current, ensure_ascii=False).encode()) < 12288
        command(p, "feed search Moscow", b"ok")
        deadline = time.monotonic() + 25
        while time.monotonic() < deadline:
            current = state(p)
            if current["feeds"]["cities"]:
                break
            time.sleep(1)
        assert current["feeds"]["cities"], "City lookup did not return results"
        command(p, "feed show 0", b"ok");time.sleep(1)
        current = state(p)
        assert current["feeds"]["active"] == 0 and current["t"]["remote"] == 0
        frame = command(p, "frame", b"FRAME ")
        assert len(frame) == 768 and set(frame) != {48}, "No autonomous info pixels"
        # Offline cache must remain valid; AP and clock must keep running.
        command(p, "set apOnly 1", b"ok");command(p, "wifi_connect", b"ok")
        offline = state(p)
        assert offline["t"]["ap"] == 1 and offline["feeds"]["status"] == "wifi_required"
        assert all(s["ok"] for s in offline["feeds"]["sources"][:3])
        assert before["art"]["names"] == offline["art"]["names"]
        assert all(original.get("grad" + str(i)) == offline["s"].get("grad" + str(i)) for i in range(8))
        command(p, "set netData 0", b"ok");command(p, "save", b"ok")
        p.close();p = None
        tool = Path(sys.executable).parent.parent / "platformio/packages/tool-esptoolpy/esptool.py"
        reset = subprocess.run([sys.executable, str(tool), "--port", "COM5", "chip_id"], capture_output=True, timeout=30)
        assert reset.returncode == 0, "Read-only reboot failed"
        p = open_port();restarted = state(p)
        # Serial state is available before the first feedsTick loads disk caches.
        cache_deadline = time.monotonic() + 8
        while not all(s["ok"] for s in restarted["feeds"]["sources"][:3]) and time.monotonic() < cache_deadline:
            time.sleep(.5)
            restarted = state(p)
        report["restart_sources"] = restarted["feeds"]["sources"][:3]
        assert all(s["ok"] for s in restarted["feeds"]["sources"][:3]), "Provider caches lost after real restart"
        assert all(s["error"] == "cached" for s in restarted["feeds"]["sources"][:3])
        report.update({"pass": True, "autonomous_without_controller": True, "all_18_values": True, "city_lookup": True, "info_frame": True, "offline_cache_and_ap": True, "actual_restart_cache_persistence": True, "drawings_gradients_unchanged": True})
    finally:
        if p is None:p = open_port()
        if original is not None:
            command(p, "set netData 0", b"ok")
            for k in changed:
                command(p, f"set {k} {original[k]}", b"ok")
            command(p, f"time {int(time.time())} {original['gmt']}", b"ok")
            command(p, "save", b"ok");command(p, "wifi_connect", b"ok")
            after = state(p)
            assert after["s"] == original, "Original settings not fully restored"
            report["settings_restored"] = True
            report["final_gmt"] = after["s"]["gmt"]
        p.close()
        (ROOT / "build" / "internet-live-results.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(json.dumps(report))


if __name__ == "__main__":
    main()
