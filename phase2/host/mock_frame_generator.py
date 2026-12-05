import struct
import time
import socket
import argparse
import random
from cobs import cobs
import logging

logging.basicConfig(level=logging.INFO, format='%(asctime)s - %(name)s - %(levelname)s - %(message)s')
logger = logging.getLogger("MockGenerator")

# CRC16-CCITT-FALSE (same as STM32 brain)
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

def pack_fixed_frame(schema_id: int, seq_num: int, timestamp_ms: int, val_f: float, val_i: int, is_float: bool, flags: int) -> bytes:
    # <B B H I f B for float
    # <B B H I i B for int
    # Actually, we can just pack as bytes.
    # struct format: 
    # type (B), schema_id (B), seq_num (H), timestamp_ms (I), val (4s), flags (B)
    
    val_bytes = struct.pack('<f', val_f) if is_float else struct.pack('<i', val_i)
    
    payload = struct.pack('<BBHI', 0x01, schema_id, seq_num, timestamp_ms) + val_bytes + struct.pack('<B', flags)
    crc = crc16_ccitt_false(payload)
    
    frame = payload + struct.pack('<H', crc)
    return cobs.encode(frame) + b'\x00'

def pack_boot_frame(session_id: int) -> bytes:
    payload = struct.pack('<BH', 0xFF, session_id)
    crc = crc16_ccitt_false(payload)
    frame = payload + struct.pack('<H', crc)
    return cobs.encode(frame) + b'\x00'

def main():
    parser = argparse.ArgumentParser(description="Mock Frame Generator")
    parser.add_argument("--port", type=int, default=9999, help="TCP port to listen on")
    args = parser.parse_args()

    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(('127.0.0.1', args.port))
    server.listen(1)
    
    logger.info(f"Mock Generator listening on 127.0.0.1:{args.port}...")
    
    while True:
        try:
            conn, addr = server.accept()
            logger.info(f"Connected by {addr}")
            
            # Send boot frame
            session_id = random.randint(1, 65535)
            conn.sendall(pack_boot_frame(session_id))
            logger.info(f"Sent BOOT frame with session_id {session_id}")
            
            seq = 0
            start_time = time.time()
            
            while True:
                time.sleep(2) # simulate 2s interval
                ts = int((time.time() - start_time) * 1000)
                
                # DHT22 Temp
                temp = 25.0 + random.uniform(-1, 1)
                conn.sendall(pack_fixed_frame(0, seq, ts, temp, 0, True, 0))
                seq += 1
                
                # DHT22 Hum
                hum = 50.0 + random.uniform(-2, 2)
                conn.sendall(pack_fixed_frame(1, seq, ts, hum, 0, True, 0))
                seq += 1
                
                # LDR
                ldr = 2000 + random.randint(-100, 100)
                conn.sendall(pack_fixed_frame(2, seq, ts, 0.0, ldr, False, 0))
                seq += 1
                
        except (ConnectionResetError, BrokenPipeError):
            logger.info("Client disconnected. Waiting for new connection...")
        except KeyboardInterrupt:
            logger.info("Exiting...")
            break
        finally:
            conn.close()

if __name__ == "__main__":
    main()
