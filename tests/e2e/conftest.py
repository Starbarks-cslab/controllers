import re
import time
from collections import deque

import pytest
import serial


ANSI = re.compile(r"\x1b\[[0-9;]*m")


def pytest_addoption(parser):
    group = parser.getgroup("controller hardware e2e")
    group.addoption("--e2e-port", help="Main controller serial port; enables hardware tests")
    group.addoption("--e2e-card", help="Test card with a positive capsule budget")
    group.addoption("--e2e-module", help="Connected BLE module ID")
    group.addoption("--e2e-online-flavor", help="Flavor of the connected module")
    group.addoption("--e2e-offline-flavor", help="Flavor of an expected offline module")
    group.addoption("--e2e-timeout", type=float, default=45, help="Timeout in seconds (default: 45)")


class Controller:
    def __init__(self, connection, timeout):
        self.connection = connection
        self.timeout = timeout
        self.buffer = b""
        self.recent = deque(maxlen=30)

    def send(self, command):
        self.buffer = b""
        self.connection.reset_input_buffer()
        data = (command + "\n").encode("utf-8")
        if self.connection.write(data) != len(data):
            raise RuntimeError("Incomplete serial command")

    def wait_for(self, predicate, description, timeout=None):
        deadline = time.monotonic() + (self.timeout if timeout is None else timeout)
        while time.monotonic() < deadline:
            if b"\n" not in self.buffer:
                data = self.connection.read(1)
                if data:
                    self.buffer += data + self.connection.read(min(self.connection.in_waiting, 4096))
                continue
            line, self.buffer = self.buffer.split(b"\n", 1)
            text = ANSI.sub("", line.decode("utf-8", errors="replace")).strip()
            self.recent.append(text)
            if predicate(text):
                return text
        raise AssertionError(
            f"Timed out waiting for {description}. Recent controller output:\n"
            + "\n".join(self.recent)
        )

    def wait_for_status(self, phase, timeout=None):
        return self.wait_for(
            lambda line: "S3-05 status_logging:" in line and f"phase={phase}" in line,
            f"phase {phase}", timeout,
        )


@pytest.fixture(scope="session")
def settings(request):
    config = request.config
    port = config.getoption("--e2e-port")
    if not port:
        pytest.skip("Set --e2e-port to enable tests against physical hardware")
    required = ("--e2e-card", "--e2e-module", "--e2e-online-flavor")
    missing = [option for option in required if not config.getoption(option)]
    if missing:
        raise pytest.UsageError("Required with --e2e-port: " + ", ".join(missing))
    card = config.getoption("--e2e-card")
    encoded = card.encode("utf-8")
    if (not encoded or len(encoded) > 255 or card != card.strip()
            or any(byte < 0x20 or byte == 0x7f for byte in encoded)):
        raise pytest.UsageError("Invalid --e2e-card: use 1-255 bytes without control characters or surrounding spaces")
    if config.getoption("--e2e-timeout") <= 0:
        raise pytest.UsageError("--e2e-timeout must be positive")
    return config


@pytest.fixture(scope="session")
def controller(settings):
    connection = serial.Serial(port=None, baudrate=115200, timeout=0.1, write_timeout=2)
    connection.dtr = False
    connection.rts = False
    connection.port = settings.getoption("--e2e-port")
    connection.open()
    try:
        yield Controller(connection, settings.getoption("--e2e-timeout"))
    finally:
        connection.close()
