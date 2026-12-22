#!/usr/bin/env python3
"""Host-side monitor for the sensor node's $TLM telemetry.

Validates the CRC-16/CCITT-FALSE of every frame, detects dropped samples
from gaps in the sequence number, prints readings and optionally logs CSV.
Non-telemetry lines (CLI output, log messages) are ignored.

    pip install pyserial
    python tools/serial_monitor.py --port COM5              # Windows
    python tools/serial_monitor.py --port /dev/ttyACM0 --csv log.csv
    python tools/serial_monitor.py --file capture.txt       # offline replay

Type 'stream on' in the node's console first (or press the blue button).
"""
import argparse
import csv
import sys


def crc16_ccitt(data: bytes, crc: int = 0xFFFF) -> int:
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else (crc << 1)
            crc &= 0xFFFF
    return crc


def parse_frame(line: str):
    """Return a dict for a valid frame, None for a non-frame, raise on corruption."""
    line = line.strip()
    if not line.startswith("$TLM,"):
        return None
    body, sep, crc_text = line[1:].rpartition("*")
    if not sep or len(crc_text) != 4:
        raise ValueError(f"malformed frame: {line!r}")
    if crc16_ccitt(body.encode("ascii")) != int(crc_text, 16):
        raise ValueError(f"CRC mismatch: {line!r}")
    fields = body.split(",")
    if len(fields) != 6:
        raise ValueError(f"wrong field count: {line!r}")
    _, seq, uptime_ms, temp, press, hum = fields
    return {
        "seq": int(seq),
        "uptime_s": int(uptime_ms) / 1000.0,
        "temperature_c": int(temp) / 100.0,
        "pressure_hpa": int(press) / 100.0,
        "humidity_pct": int(hum) / 1000.0,
    }


def lines_from_serial(port: str, baud: int):
    import serial  # pyserial, only needed for live capture

    with serial.Serial(port, baud, timeout=1) as ser:
        while True:
            raw = ser.readline()
            if raw:
                yield raw.decode("ascii", errors="replace")


def lines_from_file(path: str):
    with open(path, encoding="ascii", errors="replace") as f:
        yield from f


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--port", help="serial port, e.g. COM5 or /dev/ttyACM0")
    src.add_argument("--file", help="replay a captured log file")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--csv", help="append valid samples to this CSV file")
    args = ap.parse_args()

    lines = lines_from_serial(args.port, args.baud) if args.port else lines_from_file(args.file)
    writer = None
    csv_file = None
    if args.csv:
        csv_file = open(args.csv, "a", newline="")
        writer = csv.DictWriter(csv_file, fieldnames=["seq", "uptime_s", "temperature_c", "pressure_hpa", "humidity_pct"])
        if csv_file.tell() == 0:
            writer.writeheader()

    good = bad = dropped = 0
    last_seq = None
    try:
        for line in lines:
            try:
                sample = parse_frame(line)
            except ValueError as err:
                bad += 1
                print(f"!! {err}", file=sys.stderr)
                continue
            if sample is None:
                continue
            good += 1
            if last_seq is not None and sample["seq"] != last_seq + 1:
                missed = sample["seq"] - last_seq - 1
                if missed > 0:
                    dropped += missed
                    print(f"!! {missed} sample(s) missing before #{sample['seq']}", file=sys.stderr)
            last_seq = sample["seq"]
            print(f"#{sample['seq']:<6} t={sample['uptime_s']:9.1f}s  "
                  f"{sample['temperature_c']:6.2f} C  {sample['pressure_hpa']:8.2f} hPa  "
                  f"{sample['humidity_pct']:6.2f} %RH")
            if writer:
                writer.writerow(sample)
                csv_file.flush()
    except KeyboardInterrupt:
        pass
    finally:
        if csv_file:
            csv_file.close()
        print(f"\n{good} valid, {bad} corrupted, {dropped} dropped", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
