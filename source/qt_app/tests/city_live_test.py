"""Explicit COM5 geocoding regression; uses saved Wi-Fi and changes no settings."""
import json
import sys
import time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pc_to_clock_test import open_port, command, state, ROOT


def main():
    p = open_port()
    try:
        before = state(p)
        connect_deadline = time.monotonic() + 35
        while (before['t']['wifi'] != 2 or not before['t'].get('synced')) and time.monotonic() < connect_deadline:
            time.sleep(1)
            before = state(p)
        assert before['t']['wifi'] == 2, 'Router connection required'
        command(p, 'feed search Красноярск', b'ok')
        deadline = time.monotonic() + 45
        current = state(p)
        while time.monotonic() < deadline:
            source = current['feeds']['sources'][3]
            if source['ok'] or source['error'] not in ('not_loaded', 'queued', 'loading'):
                break
            time.sleep(.8)
            current = state(p)
        report = {k: current['feeds'].get(k) for k in ('busy', 'connectMs', 'minHeap', 'tlsError', 'searchId', 'cities', 'sources')}
        report.update(heap=current['t'].get('freeHeap'), wifi=current['t']['wifi'], ap=current['t']['ap'], settings_unchanged=before['s']==current['s'])
        (ROOT/'build/city-live-results.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
        print(json.dumps(report, ensure_ascii=True))
        assert before['s']==current['s'], 'Search changed settings'
        assert current['t']['ap']==1, 'AP lost'
        assert current['feeds']['sources'][3]['ok'] and current['feeds']['cities'], 'Clock HTTPS city lookup failed'
        assert any('Красноярск' in c['name'] for c in current['feeds']['cities']), 'Unexpected city results'
    finally:
        p.close()


if __name__ == '__main__':
    main()
