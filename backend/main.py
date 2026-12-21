import os
import ssl
import json
import hmac
import logging
from contextlib import asynccontextmanager
from fastapi import Query
from pydantic import BaseModel, ConfigDict, Field as Rule
from sqlalchemy import BigInteger
from sqlalchemy.exc import SQLAlchemyError
from datetime import datetime, timezone

import paho.mqtt.client as mqtt
from fastapi import FastAPI, Security, HTTPException, status
from fastapi.security import APIKeyHeader
from sqlmodel import SQLModel, Field, create_engine, Session, select
from dotenv import load_dotenv

load_dotenv(".env")

HIVEMQ_HOST = os.getenv("HIVEMQ_HOST")
HIVEMQ_PORT = int(os.getenv("HIVEMQ_PORT", "8883"))
HIVEMQ_USERNAME = os.getenv("HIVEMQ_USERNAME")
HIVEMQ_PASSWORD = os.getenv("HIVEMQ_PASSWORD")
HIVEMQ_TOPIC = os.getenv("HIVEMQ_TOPIC")
API_KEY = os.getenv("API_KEY")


# --- Database model ---
class SensorReading(SQLModel, table=True):
    id: int | None = Field(default=None, primary_key=True)
    device: str
    temperature: float
    humidity: float
    device_ts: int = Field(sa_type=BigInteger)  # ms since ESP32 boot (resets on reboot)
    received_at: datetime    # real server-side timestamp


# engine = create_engine("sqlite:///sensors.db")
# SQLModel.metadata.create_all(engine)

DATABASE_URL = os.getenv("DATABASE_URL", "sqlite:///sensors.db")

# Render gives postgres:// but SQLAlchemy 1.4+ needs postgresql://
if DATABASE_URL.startswith("postgres://"):
    DATABASE_URL = DATABASE_URL.replace("postgres://", "postgresql+psycopg://", 1)
elif DATABASE_URL.startswith("postgresql://"):
    DATABASE_URL = DATABASE_URL.replace("postgresql://", "postgresql+psycopg://", 1)

engine = create_engine(DATABASE_URL, hide_parameters=True)
@asynccontextmanager
async def lifespan(app):
    if not API_KEY or not API_KEY.isascii() or len(API_KEY.strip()) < 32:
        raise RuntimeError("Set API_KEY to a randomly generated ASCII token of at least 32 characters")
    SQLModel.metadata.create_all(engine)
    client = start_mqtt() if HIVEMQ_HOST else None
    try:
        yield
    finally:
        if client:
            client.disconnect()
            client.loop_stop()
        engine.dispose()


# --- FastAPI app ---
app = FastAPI(title="Smart Environmental Monitor API", lifespan=lifespan)

api_key_header = APIKeyHeader(name="X-API-Key", auto_error=False)

def verify_api_key(api_key: str = Security(api_key_header)):
    if not API_KEY or not api_key or not api_key.isascii() or not hmac.compare_digest(api_key, API_KEY):
        raise HTTPException(status_code=status.HTTP_401_UNAUTHORIZED, detail="Invalid or missing API key")
    return api_key


@app.get("/readings", dependencies=[Security(verify_api_key)])
def get_readings(limit: int = Query(50, ge=1, le=200)):
    with Session(engine) as session:
        statement = select(SensorReading).order_by(SensorReading.id.desc()).limit(limit)
        results = session.exec(statement).all()
        return results


@app.get("/readings/latest", dependencies=[Security(verify_api_key)])
def get_latest_reading():
    with Session(engine) as session:
        statement = select(SensorReading).order_by(SensorReading.id.desc()).limit(1)
        result = session.exec(statement).first()
        return result


@app.get("/health")
def health_check():
    return {"status": "ok"}


# --- MQTT subscriber ---
def on_connect(client, userdata, flags, rc, properties):
    if rc == 0:

        client.subscribe(HIVEMQ_TOPIC)
    else:
        print(f"Failed to connect, return code {rc}")


class Telemetry(BaseModel):
    model_config = ConfigDict(strict=True, extra="forbid", allow_inf_nan=False)
    device: str = Rule(pattern=r"^[A-Za-z0-9_-]{1,64}$")
    temp: float = Rule(ge=-50, le=85)
    humidity: float = Rule(ge=0, le=100)
    ts: int = Rule(ge=0, le=9223372036854775807)


def on_message(client, userdata, msg):
    if len(msg.payload) > 1024 or msg.topic != HIVEMQ_TOPIC:
        return
    try:
        data = Telemetry.model_validate(json.loads(msg.payload.decode("utf-8")))
        with Session(engine) as session:
            session.add(SensorReading(
                device=data.device, temperature=data.temp, humidity=data.humidity,
                device_ts=data.ts, received_at=datetime.now(timezone.utc),
            ))
            session.commit()
    except (ValueError, RecursionError):
        logging.warning("Discarded invalid telemetry")
    except SQLAlchemyError:
        logging.error("Telemetry storage failed")


def start_mqtt():
    if not all((HIVEMQ_USERNAME, HIVEMQ_PASSWORD, HIVEMQ_TOPIC)) or any(
        c in HIVEMQ_TOPIC for c in "#+"
    ):
        raise RuntimeError("Configure MQTT credentials and an exact topic")
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
    client.username_pw_set(HIVEMQ_USERNAME, HIVEMQ_PASSWORD)
    client.tls_set_context(ssl.create_default_context())
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect_async(HIVEMQ_HOST, HIVEMQ_PORT)
    client.loop_start()
    return client
