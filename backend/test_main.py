import os
import json
import secrets
import unittest
from types import SimpleNamespace
from unittest.mock import patch
from fastapi.testclient import TestClient
from sqlalchemy.pool import StaticPool
from sqlmodel import create_engine

token = secrets.token_urlsafe(32)
with patch.dict(os.environ, API_KEY=token, DATABASE_URL="sqlite://", HIVEMQ_HOST="",
                HIVEMQ_TOPIC="test", PYTHON_DOTENV_DISABLED="1"):
    import main


class Backend(unittest.TestCase):
    def test_missing_key(self):
        with patch.object(main, "API_KEY", None), self.assertRaises(RuntimeError):
            with TestClient(main.app):
                pass

    def test_api_and_messages(self):
        engine = create_engine("sqlite://", poolclass=StaticPool,
                               connect_args={"check_same_thread": False})
        with patch.object(main, "engine", engine), TestClient(main.app) as api:
            self.assertEqual(api.get("/health").status_code, 200)
            for path in ("/readings", "/readings/latest"):
                self.assertEqual(api.get(path).status_code, 401)
                self.assertEqual(api.get(path, headers={"X-API-Key": "wrong"}).status_code, 401)
            api.headers.update({"X-API-Key": token})
            for limit in (-1, 0, 201):
                self.assertEqual(api.get(f"/readings?limit={limit}").status_code, 422)
            data = dict(device="esp32", temp=23.4, humidity=54, ts=3000000000)
            def send(payload, topic="test"):
                main.on_message(None, None, SimpleNamespace(payload=payload, topic=topic))
            valid = json.dumps(data).encode()
            send(valid, "other")
            for bad in (b"[]", b"{}", b"\\xff", b" " * 1024 + valid):
                send(bad)
            for change in (dict(temp=float("nan")), dict(humidity=101), dict(ts=-1),
                           dict(device="bad\\nname"), dict(temp=True)):
                send(json.dumps(data | change).encode())
            self.assertEqual(api.get("/readings").json(), [])
            send(valid)
            self.assertEqual(api.get("/readings/latest").json()["device_ts"], data["ts"])
            self.assertEqual(len(api.get("/readings?limit=1").json()), 1)
