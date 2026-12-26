#!/usr/bin/env python3
"""Relay ESP HTTP requests to the server on this computer."""

import argparse
from datetime import datetime, timezone
import ipaddress
import json
import select
import socket
import sys
import time
import urllib.error
import urllib.request


REQUEST_TIMEOUT = 12


def trace(message: str) -> None:
    print(f"{datetime.now(timezone.utc).isoformat(timespec='milliseconds')} {message}", flush=True)


def relay_streams(relay: socket.socket, upstream: socket.socket, first: bytes) -> int:
    started = time.monotonic()
    upstream.sendall(first)
    trace(f"First {len(first)} request bytes sent to server in {(time.monotonic() - started) * 1000:.0f} ms")
    status_line = b""
    status_code = None
    while True:
        readable, _, _ = select.select([relay, upstream], [], [], REQUEST_TIMEOUT)
        if not readable:
            raise TimeoutError("No tunnel traffic before the request deadline")
        for source in readable:
            data = source.recv(4096)
            if not data:
                if status_code is None:
                    print("Relay closed before an HTTP response.", file=sys.stderr)
                    return 1
                print("Relay request closed.", flush=True)
                return 0 if 200 <= status_code < 300 else 1
            trace(f"{'ESP -> server' if source is relay else 'Server -> ESP'}: "
                  f"{len(data)} bytes after {(time.monotonic() - started) * 1000:.0f} ms")
            if source is upstream and status_code is None:
                status_line += data[:256 - len(status_line)]
                if b"\r\n" in status_line:
                    line = status_line.split(b"\r\n", 1)[0]
                    print("Server response: " + line.decode("ascii", "replace"), flush=True)
                    parts = line.split()
                    if len(parts) < 2 or not parts[0].startswith(b"HTTP/") or not parts[1].isdigit():
                        print("Invalid HTTP status line.", file=sys.stderr)
                        return 1
                    status_code = int(parts[1])
                elif len(status_line) == 256:
                    print("HTTP status line is too long.", file=sys.stderr)
                    return 1
            (upstream if source is relay else relay).sendall(data)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("esp_ip", type=ipaddress.IPv4Address,
                        help="ESP IPv4 address shown in its Wi-Fi log")
    args = parser.parse_args()

    try:
        with urllib.request.urlopen("http://127.0.0.1:18080/health", timeout=5) as response:
            if json.load(response).get("ready") is not True:
                raise ValueError("Server health check is not ready")
    except (OSError, ValueError, urllib.error.URLError) as exc:
        print(f"Relay cannot reach the local server: {exc}", file=sys.stderr, flush=True)
        return 1
    print("Relay ready: local server health check passed.", flush=True)
    print("Waiting for ESP tunnel; leave this running for subsequent requests.", flush=True)
    deadline = time.monotonic() + 120
    while True:
        try:
            relay = socket.create_connection((str(args.esp_ip), 18082), timeout=2)
        except OSError as exc:
            if time.monotonic() >= deadline:
                print(f"Still waiting for ESP tunnel: {exc}", file=sys.stderr)
                deadline = time.monotonic() + 120
            time.sleep(0.25)
            continue

        deadline = time.monotonic() + 120
        with relay:
            try:
                # The firmware keeps its listener open between HTTP requests.
                relay.settimeout(None)
                print("ESP connected; waiting for its request.", flush=True)
                first = relay.recv(4096)
                if not first:
                    print("ESP closed the tunnel without sending a request.", file=sys.stderr)
                    continue
                trace(f"Received first {len(first)} request bytes from ESP")
                relay.settimeout(REQUEST_TIMEOUT)
                connecting = time.monotonic()
                with socket.create_connection(("127.0.0.1", 18080), timeout=5) as upstream:
                    trace(f"Server TCP connected in {(time.monotonic() - connecting) * 1000:.0f} ms")
                    upstream.settimeout(REQUEST_TIMEOUT)
                    relay_streams(relay, upstream, first)
            except OSError as exc:
                print(f"Relay request failed: {exc}", file=sys.stderr)
                time.sleep(0.25)


if __name__ == "__main__":
    raise SystemExit(main())
