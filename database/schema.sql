-- IoT-Based Warehouse Safety Monitoring : PostgreSQL schema
-- Run once:  psql -U <user> -d iot -f database/schema.sql

CREATE TABLE IF NOT EXISTS warehouse_readings (
    id          BIGSERIAL PRIMARY KEY,
    device_id   TEXT        NOT NULL,
    ts          TIMESTAMPTZ NOT NULL DEFAULT now(),
    temp_c      NUMERIC(5,1),            -- NULL when the SHT31 read failed
    humidity    NUMERIC(5,1),
    air_raw     INTEGER     NOT NULL,    -- MQ-135 ADC counts (relative air-quality value)
    door_open   BOOLEAN     NOT NULL,
    motion      BOOLEAN     NOT NULL,
    fan         BOOLEAN     NOT NULL,
    alarm       BOOLEAN     NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_wh_readings_dev_ts ON warehouse_readings (device_id, ts DESC);

CREATE TABLE IF NOT EXISTS warehouse_alerts (
    id          BIGSERIAL PRIMARY KEY,
    device_id   TEXT        NOT NULL,
    ts          TIMESTAMPTZ NOT NULL DEFAULT now(),
    alert_type  TEXT        NOT NULL,    -- TEMP_HIGH / HUMIDITY_HIGH / AIR_QUALITY / DOOR_OPEN_LONG
    message     TEXT        NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_wh_alerts_dev_ts ON warehouse_alerts (device_id, ts DESC);

-- Useful queries ------------------------------------------------------------
--   Last 20 alerts:       SELECT * FROM warehouse_alerts ORDER BY ts DESC LIMIT 20;
--   Hourly averages:      SELECT date_trunc('hour', ts) h, round(avg(temp_c),1) t, round(avg(humidity),1) rh
--                         FROM warehouse_readings GROUP BY 1 ORDER BY 1 DESC LIMIT 24;
