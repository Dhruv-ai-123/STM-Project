import struct
import time
import socket
import argparse
import logging
from cobs import cobs
from cobs.cobs import DecodeError
import serial
from db import Database
import json
import os

logging.basicConfig(level=logging.INFO, format='%(asctime)s - %(name)s - %(levelname)s - %(message)s')
logger = logging.getLogger("Receiver")

def crc16_ccitt_false(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= (byte << 8)
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc & 0xFFFF

class Receiver:
    def __init__(self, db: Database, schema_path: str = "schema_registry.json"):
        self.db = db
        self.buffer = bytearray()
        self.session_id = None
        self.schema = self._load_schema(schema_path)

    def _load_schema(self, path: str):
        if not os.path.exists(path):
            logger.warning(f"Schema file {path} not found.")
            return {}
        with open(path, "r") as f:
            return json.load(f)

    def process_data(self, data: bytes):
        self.buffer.extend(data)
        
        while b'\x00' in self.buffer:
            idx = self.buffer.index(b'\x00')
            frame_cobs = self.buffer[:idx]
            self.buffer = self.buffer[idx+1:]
            
            if not frame_cobs:
                continue
                
            try:
                frame_data = cobs.decode(frame_cobs)
                self._parse_frame(frame_data)
            except DecodeError:
                logger.error("COBS decode error")

    def _parse_frame(self, frame: bytes):
        if len(frame) < 3:
            logger.error("Frame too short")
            return
            
        payload = frame[:-2]
        crc_received = struct.unpack('<H', frame[-2:])[0]
        crc_calc = crc16_ccitt_false(payload)
        
        if crc_received != crc_calc:
            logger.error(f"CRC mismatch. Calc: {crc_calc:04X}, Recv: {crc_received:04X}")
            return
            
        frame_type = payload[0]
        
        if frame_type == 0xFF:
            # Boot frame: type(1) + session_id(2)
            if len(payload) != 3:
                logger.error("Invalid boot frame length")
                return
            self.session_id = struct.unpack('<H', payload[1:3])[0]
            logger.info(f"BOOT frame received. Session ID: 0x{self.session_id:04X}")
            
        elif frame_type == 0x01:
            # Data frame: type(1) + schema_id(1) + seq_num(2) + ts(4) + val(4) + flags(1)
            if len(payload) != 13:
                logger.error(f"Invalid data frame length: {len(payload)}")
                return
                
            schema_id, seq_num, ts, val_bytes, flags = struct.unpack('<B H I 4s B', payload[1:])
            
            schema_info = self.schema.get(str(schema_id))
            is_float = True
            if schema_info:
                is_float = (schema_info.get("type") == "float")
            else:
                logger.warning(f"Unknown schema ID {schema_id}, assuming float")
                
            if is_float:
                val_f = struct.unpack('<f', val_bytes)[0]
                val_i = 0
            else:
                val_f = 0.0
                val_i = struct.unpack('<i', val_bytes)[0]
                
            logger.debug(f"DATA: schema={schema_id} seq={seq_num} ts={ts} val_f={val_f} val_i={val_i} flags={flags}")
            
            try:
                self.db.insert_reading(ts, schema_id, seq_num, val_f, val_i, is_float, flags)
            except Exception as e:
                logger.error(f"Failed to insert reading: {e}")
        else:
            logger.error(f"Unknown frame type: {frame_type}")


def main():
    parser = argparse.ArgumentParser(description="Host Receiver")
    parser.add_argument("--mock", action="store_true", help="Connect to mock generator via TCP")
    parser.add_argument("--host", type=str, default="127.0.0.1", help="Mock generator host")
    parser.add_argument("--port", type=int, default=9999, help="Mock generator port")
    parser.add_argument("--serial", type=str, help="Serial port (e.g. COM3 or /dev/ttyUSB0)")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate")
    args = parser.parse_args()

    db = Database()
    receiver = Receiver(db)

    if args.mock:
        logger.info(f"Connecting to TCP {args.host}:{args.port}...")
        while True:
            try:
                with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
                    s.connect((args.host, args.port))
                    logger.info("Connected to mock generator.")
                    while True:
                        data = s.recv(1024)
                        if not data:
                            break
                        receiver.process_data(data)
            except ConnectionRefusedError:
                logger.warning("Connection refused. Retrying in 2s...")
                time.sleep(2)
            except Exception as e:
                logger.error(f"Socket error: {e}")
                time.sleep(2)
    elif args.serial:
        logger.info(f"Connecting to Serial {args.serial} at {args.baud} baud...")
        while True:
            try:
                with serial.Serial(args.serial, args.baud, timeout=1.0) as ser:
                    while True:
                        data = ser.read(max(1, ser.in_waiting))
                        if data:
                            receiver.process_data(data)
            except serial.SerialException as e:
                logger.error(f"Serial error: {e}")
                time.sleep(2)
    else:
        logger.error("Must specify either --mock or --serial")

if __name__ == "__main__":
    main()
