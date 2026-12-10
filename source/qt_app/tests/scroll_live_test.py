"""Opt-in COM5 scroll/TLS regression. Restores every temporary setting."""
import json
import sys
import time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pc_to_clock_test import open_port, command, state, ROOT


def main():
    p = open_port()
    original = None
    report = {'pass': False}
    changed = {'netData': 1, 'autoB': 0, 'bright': 100, 'night': 0,
               'showIp': 0, 'feedNight': 1, 'coinRub': 0, 'color': 'ffffff',
               'netAutoTZ': 0, 'location': '55.75,37.62',
               'feedRules': '100105' + '000505' * 14 + '100105' + '000505' * 2}
    try:
        before = state(p)
        original = before['s']
        (ROOT/'backups'/f'before-scroll-test-{int(time.time())}.json').write_text(json.dumps(before, ensure_ascii=False, indent=2), encoding='utf-8')
        for key, value in changed.items():
            command(p, f'set {key} {value}', b'ok')
        deadline = time.monotonic() + 75
        current = state(p)
        while (not current['feeds']['available'] & (1 << 15) or current['feeds']['busy'] >= 0) and time.monotonic() < deadline:
            time.sleep(.5)
            current = state(p)
        assert current['feeds']['available'] & (1 << 15), 'Crypto cache unavailable'
        command(p, 'feed show 15', b'ok')
        # Invalidate an enabled source DURING the preview. Without the display
        # gate this starts a real 10+ second weather TLS handshake immediately.
        command(p, 'set location 55.76,37.63', b'ok')
        command(p, 'feed refresh', b'ok')  # Explicit update must also wait until scrolling ends.
        samples = []
        start = time.monotonic()
        while time.monotonic() - start < 8:
            tick = time.monotonic()
            current = state(p)
            assert current['feeds']['active'] == 15, 'BTC preview interrupted'
            assert current['feeds']['busy'] == -1, 'HTTPS started during scrolling'
            frame = bytes(command(p, 'frame', b'FRAME '))
            assert len(frame) == 768, 'Incomplete device frame'
            samples.append((time.monotonic(), frame))
            time.sleep(max(0, .12 - (time.monotonic() - tick)))
        same_since = samples[0][0]
        previous = samples[0][1]
        longest_same = 0
        for stamp, frame in samples[1:]:
            if frame != previous:
                same_since = stamp
            longest_same = max(longest_same, stamp - same_since)
            previous = frame
        report.update(samples=len(samples), distinct_frames=len({frame for _, frame in samples}),
                      max_request_gap_ms=round(max(b[0]-a[0] for a, b in zip(samples, samples[1:]))*1000),
                      longest_unchanged_ms=round(longest_same*1000), no_tls_during_scroll=True)
        assert report['distinct_frames'] >= 25, 'Scrolling did not advance'
        assert report['max_request_gap_ms'] < 800 and report['longest_unchanged_ms'] < 800, 'Scroll stalled'
        assert not current['feeds']['sources'][0]['ok'], 'Weather source was not invalidated for fetch-deferral test'
        assert current['t']['ap'] == 1, 'AP lost'
        report['pass'] = True
    finally:
        if original is not None:
            for key in changed:
                command(p, f'set {key} {original[key]}', b'ok')
            command(p, 'save', b'ok')
            after = state(p)
            assert after['s'] == original, 'Original settings not restored'
            assert after.get('art') == before.get('art'), 'Drawing changed'
            report['settings_restored'] = True
        p.close()
        (ROOT/'build/scroll-live-results.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        print(json.dumps(report))


if __name__ == '__main__':
    main()
