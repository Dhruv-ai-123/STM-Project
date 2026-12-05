import streamlit as st
import pandas as pd
import plotly.express as px
from db import Database
import json
import os
import time

st.set_page_config(page_title="STM32 Sensor Dashboard", layout="wide")

@st.cache_resource
def get_db():
    return Database()

@st.cache_data
def get_schema(path="schema_registry.json"):
    if os.path.exists(path):
        with open(path, "r") as f:
            return json.load(f)
    return {}

db = get_db()
schema = get_schema()

st.title("🎛️ STM32 Sensor Data Pipeline")
st.markdown("Live data streamed via UART/TCP from Phase 1+2 architecture.")

# Fetch data
readings = db.get_recent_readings(limit=1000)
latest_event = db.get_latest_event()

# Pipeline Resilience & Load Shedding Banner
if latest_event and latest_event["mode"] == "DEGRADED":
    st.error(f"🚨 **PIPELINE STATE: DEGRADED (LOAD SHEDDING ACTIVE)** — Receiver link backpressure detected! Buffer: `{latest_event['buffer_used']}/20`. Ingress has shed `{latest_event['shed_count']}` samples to prevent memory overflow.")
else:
    st.success("🟢 **PIPELINE STATE: FULL (NOMINAL)** — Normal 10:1 decimation active. Buffer health nominal.")

# Resilience KPIs
res_cols = st.columns(4)
mode_val = latest_event["mode"] if latest_event else "FULL"
buf_val = f"{latest_event['buffer_used']}/20" if latest_event else "Nominal"
shed_val = f"{latest_event['shed_count']} dropped" if latest_event else "0 dropped"

with res_cols[0]:
    st.metric(label="Ingress Mode", value=mode_val, delta="Hysteresis Controlled", delta_color="normal" if mode_val == "FULL" else "inverse")
with res_cols[1]:
    st.metric(label="Buffer Occupancy", value=buf_val, delta="Capacity: 20 slots", delta_color="off")
with res_cols[2]:
    st.metric(label="Ingress Shed Count", value=shed_val, delta="Memory Protected", delta_color="normal" if (latest_event and latest_event['shed_count'] == 0) else "inverse")
with res_cols[3]:
    st.metric(label="Hysteresis Limits", value="16 / 10", delta="Shed >=16, Recover <=10", delta_color="off")

st.divider()

if not readings:
    st.info("No data yet. Make sure receiver.py and STM32 (or mock_generator.py) are running.")
else:
    df = pd.DataFrame(readings)
    df['received_at'] = pd.to_datetime(df['received_at'])
    
    # KPI Metrics
    cols = st.columns(len(schema))
    for i, (schema_id, info) in enumerate(schema.items()):
        # Get latest reading for this schema
        schema_df = df[df['schema_id'] == int(schema_id)]
        if not schema_df.empty:
            latest = schema_df.iloc[0]
            val = latest['value_float'] if latest['is_float'] else latest['value_int']
            flag = latest['flags']
            is_degraded = bool((flag & 0x02) or not (flag & 0x01))
            status = "⚠️ Degraded" if is_degraded else "✅ Aggregated"
            
            with cols[i]:
                st.metric(
                    label=f"{info['name']} ({info['unit']})", 
                    value=f"{val:.1f}" if info['type'] == 'float' else f"{val}",
                    delta=status,
                    delta_color="inverse" if is_degraded else "normal"
                )
    
    st.divider()
    
    # Time Series Plots
    st.subheader("Live Sensor Feeds")

    
    chart_cols = st.columns(2)
    
    plot_idx = 0
    for schema_id, info in schema.items():
        schema_df = df[df['schema_id'] == int(schema_id)].copy()
        if not schema_df.empty:
            # Choose correct value column based on type
            val_col = 'value_float' if info['type'] == 'float' else 'value_int'
            
            fig = px.line(schema_df, x='received_at', y=val_col, 
                          title=f"{info['name']} Over Time",
                          labels={val_col: info['unit'], 'received_at': 'Time'},
                          markers=True)
            
            fig.update_layout(margin=dict(l=0, r=0, t=30, b=0), height=300)
            
            with chart_cols[plot_idx % 2]:
                st.plotly_chart(fig, use_container_width=True)
                
            plot_idx += 1
    
    # Raw Data Table
    with st.expander("Raw DataFrame"):
        st.dataframe(df.head(100), use_container_width=True)

# Auto-refresh smoothly every 3 seconds
time.sleep(3)
st.rerun()

