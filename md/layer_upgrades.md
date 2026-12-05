# Per-Layer Upgrade Options — If the Panel Isn't Intrigued

Rule before you touch any of this: pick **one, maybe two** of these, not all six. Adding one upgrade to every layer turns a tight pitch into six half-finished stretch goals — the opposite of what convinced anyone the first time. Each row below is baseline (what's already built) → the specific thing to add if that exact layer feels thin.

| Layer | Baseline (current) | Add This If Panel Isn't Intrigued | Effort |
|---|---|---|---|
| **Ingestion** | Single driver per sensor, DHT22/LDR (or BME280/BH1750) | Live demo of adding a **second sensor type on stage** — plug in a spare I2C sensor, show it slot into the same driver interface with zero changes to validation/aggregation/framing. Proves the "sensor-agnostic" claim isn't theoretical. | Low — you already designed the interface for this; just rehearse doing it live. |
| **Validation** | Static range check (is this value physically possible) | **Rate-of-change validation** — reject not just impossible values, but impossible *jumps* (temperature can't swing 20°C in one sample interval). Catches a whole class of subtle sensor glitches static range-checking misses. Also: **stuck-sensor detection** — flag N identical consecutive readings as a frozen/disconnected sensor, not real data. | Low-medium — a few lines of comparison logic against the previous reading, no new architecture. |
| **Aggregation** | Rolling window (mean/min/max over N samples) | **Add variance/standard deviation** to the aggregated output — turns "here's the average" into "here's the average and how noisy it's been," a genuinely richer signal a data engineer would actually want. | Low — same window, one more computed field. |
| **Framing** | Fixed struct + CRC16 | **Sequence numbers** — add a monotonically increasing frame counter. Lets the receiver detect *lost or reordered* frames, not just *corrupted* ones — a gap CRC alone doesn't cover, and ties directly into Project C's ARQ concept without merging the projects. Also cheap: **schema version byte**, so the struct format can evolve without breaking old receivers. | Low — 1-2 extra bytes in the struct, a check on the receiver side. |
| **Buffering** | RAM store-and-forward ring buffer | **Self-telemetry** — expose buffer occupancy and dropped-frame counters as a periodic status frame. This is a real observability story ("the pipeline can report its own health"), and it mirrors the PSI drift-detection instinct from KisanAI. | Low-medium — a few counters plus one new frame type. |
| **Transmission** | One-way UART push, host validates on arrival | **Single-hop ACK** — host sends a lightweight acknowledgment back after successful CRC validation; if the MCU doesn't get an ACK within a timeout, it knows to keep that frame buffered rather than assuming delivery. This is a *small*, one-hop version of the same idea Project C does at full scale — a legitimate "if this small feature earns its place, the full ARQ project is the natural next depth" narrative bridge. | Medium — needs a receive-and-check step on the MCU side; the most involved of these six. |

## If you can only add one

**Sequence numbers in the framing layer.** Reasoning: it's the cheapest of the six (a couple bytes), it closes a real, already-identified gap (you named "dedup" as a known limitation back when discussing Project C), and it's the one most likely to survive a follow-up question — "what about frames that arrive out of order or don't arrive at all" is a natural next question after your fault-injection slide, and right now you don't have an answer beyond CRC. This gives you one.

## If you have more runway (two additions max)

Sequence numbers **+** the live second-sensor demo. Together they answer "does this actually detect loss/reordering" and "is the sensor-agnostic claim real or just a slide" — the two most likely follow-up doubts after a panel sees the fault-injection table.

## What NOT to reach for here, even under pressure

RTOS, multi-sensor concurrency, flash write-ahead buffering, the A+B merge, anything from the "future scope" list — none of these are layer-level fixes, they're new scope, and none of them are what "isn't intrigued" is actually asking you to solve.
