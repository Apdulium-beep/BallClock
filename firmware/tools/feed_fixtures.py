"""Download public provider fixtures with verified TLS (no user location/data)."""
import concurrent.futures
import pathlib
import ssl
import urllib.request
import certifi

DEST = pathlib.Path(__file__).resolve().parents[1] / "test" / "feed-fixtures"
URLS = {
    "weather.json": "https://api.open-meteo.com/v1/forecast?latitude=55.75&longitude=37.62&current=temperature_2m,relative_humidity_2m,apparent_temperature,surface_pressure,wind_speed_10m,weather_code&daily=temperature_2m_min,temperature_2m_max,sunrise,sunset&forecast_days=1&timezone=auto&timeformat=unixtime&wind_speed_unit=ms",
    "fiat.json": "https://www.cbr-xml-daily.ru/latest.js",
    "crypto.json": "https://api.kraken.com/0/public/Ticker?pair=XBTUSD,ETHUSD,SOLUSD",
    "cities.json": "https://geocoding-api.open-meteo.com/v1/search?name=Moscow&count=5&language=ru&format=json",
}


def download(item):
    name, url = item
    request = urllib.request.Request(url, headers={"User-Agent": "BallClock-tests/1.9", "Accept-Encoding": "identity"})
    with urllib.request.urlopen(request, context=ssl.create_default_context(cafile=certifi.where()), timeout=25) as response:
        data = response.read(6145)
        if response.status != 200 or len(data) > 6144:
            raise RuntimeError(f"{name}: invalid/oversize response")
    (DEST / name).write_bytes(data)
    return f"{name}: {len(data)} bytes, verified TLS"


if __name__ == "__main__":
    DEST.mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for result in pool.map(download, URLS.items()):
            print(result)
