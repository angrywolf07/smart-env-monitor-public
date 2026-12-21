# Smart Environmental Monitor

An M5Stack Core ESP32 samples a DHT22 on GPIO 22 every 30 seconds and publishes JSON over MQTT with TLS. A FastAPI subscriber stores readings in SQLite or PostgreSQL. Grafana or another HTTP client can query the API.

The firmware applies a −4.5 °C correction for the original setup. Check the offset against your own reference sensor. The timestamp is milliseconds since boot.

## Backend

From the backend directory, use a fresh Python environment (tested on Python 3.14).

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install --upgrade pip
python -m pip install -r requirements.txt
cp -n .env.example .env
chmod 600 .env
python -c 'import secrets; print(secrets.token_urlsafe(32))'
```

Save the generated token privately as API_KEY in .env. Leave HIVEMQ_HOST empty for API-only operation. To ingest messages set the host name, username and password for a subscriber restricted to reading smart_monitor/weather. Use TLS on port 8883.

Run `uvicorn main:app --host 127.0.0.1` with one worker. GET /health reports process liveness only. Send the token in the X-API-Key header to GET /readings/latest or GET /readings?limit=50 (1–200, newest first). Keep tokens out of URLs and browser code.

For tests install `httpx==0.29.0` and run `python -m unittest -v` from backend. Tests use in-memory SQLite.

## Firmware

From firmware, copy src/secrets.example.h to src/secrets.h. Fill in the Wi-Fi settings, MQTT host name only and separate publish-only credentials. Use PlatformIO with ESP-IDF. Run `pio run` to compile and `pio run -t upload` with the board connected. Firmware binaries and build files contain credentials. Keep them private.

## Deployment

Use HTTPS with request throttling, broker quotas, database retention limits and private service logs. Store secrets in the hosting provider's environment settings. For PostgreSQL set DATABASE_URL with certificate verification and a trusted CA. Back up existing databases and migrate sensorreading.device_ts to BIGINT before upgrading. Table creation does not alter existing columns. A new deployment needs a fresh API key configured in authorized clients.

Before publishing, check staged changes and history for secrets. Never merge private history into this standalone snapshot. Report security issues privately to the maintainer without including credentials or sensor data.
