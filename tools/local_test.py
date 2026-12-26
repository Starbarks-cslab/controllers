"""Build, flash and supervise the local controller test stack on Linux/WSL."""

import argparse
import ipaddress
import json
import os
from pathlib import Path
import re
import selectors
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time
from collections.abc import Callable
import urllib.error
import urllib.request


CONTROLLERS = Path(__file__).resolve().parents[1]
WORKSPACE = CONTROLLERS.parent
STATE = CONTROLLERS / "build-local-test"
PROJECT = "cslab-local-test"
WIFI_IP = re.compile(r"Wi-Fi connected, IP:\s*(\d+\.\d+\.\d+\.\d+)(?=\s|\x1b)")


def run(command: list[str], *, cwd: Path = CONTROLLERS,
        env: dict[str, str] | None = None) -> None:
    subprocess.run(command, cwd=cwd, env=env, check=True)


def output(command: list[str]) -> str:
    return subprocess.check_output(command, text=True).strip()


def windows_path(path: Path) -> str:
    return output(["wslpath", "-w", str(path)])


def windows_python() -> list[str]:
    if not shutil.which("py.exe") or not shutil.which("wslpath"):
        raise RuntimeError("Windows interoperation requires Windows Python and wslpath")
    executable = output(["py.exe", "-3", "-c", "import sys; print(sys.executable)"])
    return [output(["wslpath", "-u", executable])]


def stop_process(process: subprocess.Popen[bytes]) -> None:
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


def mqtt_ready(address: str) -> bool:
    identifier = b"cslab-local-probe"
    body = b"\x00\x04MQTT\x04\x02\x00\x0a" + len(identifier).to_bytes(2, "big") + identifier
    with socket.create_connection((address, 1883), timeout=3) as connection:
        connection.sendall(b"\x10" + bytes([len(body)]) + body)
        response = b""
        while len(response) < 4:
            data = connection.recv(4 - len(response))
            if not data:
                raise OSError("Broker closed before MQTT CONNACK")
            response += data
        if response != b"\x20\x02\x00\x00":
            raise ValueError(f"Broker rejected MQTT probe: {response.hex()}")
        connection.sendall(b"\xe0\x00")
    return True


def mqtt_upstream(address: str) -> None:
    if os.name == "nt":
        import msvcrt
        msvcrt.setmode(sys.stdin.fileno(), os.O_BINARY)
        msvcrt.setmode(sys.stdout.fileno(), os.O_BINARY)
    failures: list[OSError] = []
    with socket.create_connection((address, 1883), timeout=5) as upstream:
        upstream.settimeout(None)

        def upload() -> None:
            try:
                while data := os.read(sys.stdin.fileno(), 65536):
                    upstream.sendall(data)
                upstream.shutdown(socket.SHUT_WR)
            except OSError as exc:
                failures.append(exc)
                print(f"MQTT upstream upload failed: {exc}", file=sys.stderr, flush=True)
                try:
                    upstream.shutdown(socket.SHUT_RDWR)
                except OSError as shutdown_error:
                    print(f"MQTT upstream shutdown failed: {shutdown_error}", file=sys.stderr, flush=True)

        threading.Thread(target=upload, daemon=True).start()
        while data := upstream.recv(65536):
            sys.stdout.buffer.write(data)
            sys.stdout.buffer.flush()
        if failures:
            raise failures[0]


def mqtt_bridge(address: str) -> None:
    command = [*windows_python(), windows_path(Path(__file__).resolve()), "--mqtt-upstream", address]
    stopping = threading.Event()
    children: set[subprocess.Popen[bytes]] = set()
    lock = threading.Lock()
    workers: list[threading.Thread] = []
    signal.signal(signal.SIGTERM, lambda *_: stopping.set())
    signal.signal(signal.SIGINT, lambda *_: stopping.set())

    def forward(client: socket.socket) -> None:
        with client:
            with lock:
                if stopping.is_set():
                    return
                upstream = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
                children.add(upstream)
            assert upstream.stdin is not None and upstream.stdout is not None
            try:
                with selectors.DefaultSelector() as streams:
                    streams.register(client, selectors.EVENT_READ)
                    streams.register(upstream.stdout, selectors.EVENT_READ)
                    while not stopping.is_set():
                        for key, _ in streams.select(timeout=0.5):
                            if key.fileobj is client:
                                data = client.recv(65536)
                                if not data:
                                    upstream.stdin.close()
                                    streams.unregister(client)
                                else:
                                    upstream.stdin.write(data)
                                    upstream.stdin.flush()
                            else:
                                data = os.read(upstream.stdout.fileno(), 65536)
                                if not data:
                                    code = upstream.wait(timeout=5)
                                    if code and not stopping.is_set():
                                        raise RuntimeError(f"Windows MQTT connection exited with status {code}")
                                    return
                                client.sendall(data)
            except (OSError, RuntimeError, subprocess.SubprocessError) as exc:
                print(f"MQTT bridge connection failed: {exc}", file=sys.stderr, flush=True)
            finally:
                stop_process(upstream)
                upstream.stdin.close()
                upstream.stdout.close()
                with lock:
                    children.discard(upstream)

    try:
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 1883))
            listener.listen()
            listener.settimeout(0.5)
            print(f"MQTT bridge listening on 127.0.0.1:1883 -> Windows {address}:1883", flush=True)
            while not stopping.is_set():
                try:
                    client, _ = listener.accept()
                except TimeoutError:
                    continue
                worker = threading.Thread(target=forward, args=(client,), daemon=True)
                workers.append(worker)
                worker.start()
    finally:
        stopping.set()
        with lock:
            active = list(children)
        for process in active:
            stop_process(process)
        for worker in workers:
            worker.join(timeout=10)


def host_ip() -> str:
    if shutil.which("powershell.exe"):
        addresses = output([
            "powershell.exe", "-NoProfile", "-Command",
            "Get-NetIPConfiguration | Where-Object { "
            "$_.IPv4DefaultGateway -and $_.NetAdapter.Status -eq 'Up' } | "
            "ForEach-Object { $_.IPv4Address.IPAddress }",
        ]).splitlines()
        if len(addresses) != 1:
            raise RuntimeError("Multiple/no host LAN addresses; set HOST_IP explicitly")
        return str(ipaddress.IPv4Address(addresses[0].strip()))
    route = json.loads(output(["ip", "-j", "route", "get", "1.1.1.1"]))
    return str(ipaddress.IPv4Address(route[0]["prefsrc"]))


def prepare_sdkconfig(project: Path, overrides: dict[str, str]) -> Path:
    source = project / "sdkconfig"
    if not source.exists():
        source = project / "sdkconfig.defaults"
    lines = source.read_text().splitlines()
    settings = re.compile(r"^(?:# )?(CONFIG_\w+)(?:=| is not set)")
    lines = [line for line in lines if not (
        (match := settings.match(line)) and match.group(1) in overrides)]
    lines.extend(f"{key}={value}" for key, value in overrides.items())
    destination = project / "build-local-test" / "sdkconfig"
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text("\n".join(lines) + "\n")
    return destination


def ipv4_from_log(text: str) -> str | None:
    match = WIFI_IP.search(text)
    return str(ipaddress.IPv4Address(match.group(1))) if match else None


def capture_ip(port: str, destination: Path, timeout: float) -> None:
    import serial
    from serial.tools import list_ports
    from esptool.reset import HardReset

    uses_usb = any(item.device == port and item.vid == 0x303A for item in list_ports.comports())
    deadline = time.monotonic() + timeout
    reset_needed = True
    while time.monotonic() < deadline:
        connection = serial.Serial(port=None, baudrate=115200, timeout=0.25)
        connection.dtr = False
        connection.rts = False
        connection.port = port
        try:
            connection.open()
            if reset_needed:
                HardReset(connection, uses_usb=uses_usb)()
                reset_needed = False
            pending = ""
            while time.monotonic() < deadline:
                data = connection.read(4096).decode("utf-8", errors="replace")
                if not data:
                    continue
                print(data, end="", flush=True)
                pending = (pending + data)[-8192:]
                address = ipv4_from_log(pending)
                if address:
                    destination.write_text(address + "\n")
                    return
        except serial.SerialException as exc:
            print(f"Boot serial connection interrupted: {exc}; retrying...", flush=True)
            time.sleep(0.25)
        finally:
            connection.close()
    raise TimeoutError(f"No Wi-Fi address from {port}; check Wi-Fi settings or set ESP_IP")


class LocalTest:
    def __init__(self, args: argparse.Namespace):
        self.args = args
        self.processes: list[tuple[str, subprocess.Popen[bytes], Path]] = []
        self.docker: list[str] = []
        self.env = os.environ.copy()
        forwarded = self.env.get("WSLENV", "").split(":")
        if not any(item.split("/")[0] == "MQTT_BIND_ADDRESS" for item in forwarded):
            self.env["WSLENV"] = ":".join(filter(None, [*forwarded, "MQTT_BIND_ADDRESS/w"]))
        self.owns_broker = False

    def start(self, name: str, command: list[str], cwd: Path = CONTROLLERS) -> None:
        log = STATE / f"{name}.log"
        with log.open("wb") as stream:
            process = subprocess.Popen(command, cwd=cwd, stdout=stream, stderr=subprocess.STDOUT)
        self.processes.append((name, process, log))
        print(f"{name}: started (log: {log})", flush=True)

    def check_processes(self) -> None:
        for name, process, log in self.processes:
            code = process.poll()
            if code is not None:
                raise RuntimeError(f"{name} exited with status {code}; see {log}")

    def wait(self, description: str, ready: Callable[[], bool], timeout: float = 60) -> None:
        deadline = time.monotonic() + timeout
        last_error = "not ready"
        while time.monotonic() < deadline:
            self.check_processes()
            try:
                if ready():
                    print(f"{description}: ready", flush=True)
                    return
            except (OSError, ValueError, urllib.error.URLError) as exc:
                last_error = str(exc)
            time.sleep(0.25)
        raise TimeoutError(f"{description} did not become ready: {last_error}")

    def compose(self, *args: str) -> list[str]:
        compose_file = WORKSPACE / "mqtt" / "compose.yaml"
        path = windows_path(compose_file) if self.docker[0].endswith(".exe") else str(compose_file)
        return [*self.docker, "compose", "-p", PROJECT, "-f", path, *args]

    def ensure_docker(self) -> None:
        for executable in ("docker", "docker.exe"):
            if shutil.which(executable):
                result = subprocess.run([executable, "info"], stdout=subprocess.DEVNULL,
                                        stderr=subprocess.DEVNULL)
                if result.returncode == 0:
                    self.docker = [executable]
                    break
        if not self.docker:
            if not shutil.which("docker.exe") or not shutil.which("powershell.exe"):
                raise RuntimeError("Start Docker and install Docker Compose before running local-test")
            print("Starting Docker Desktop; waiting for its Linux engine...", flush=True)
            run(["powershell.exe", "-NoProfile", "-Command",
                 "$app = Join-Path $env:ProgramFiles 'Docker\\Docker\\Docker Desktop.exe'; "
                 "if (!(Test-Path $app)) { throw 'Docker Desktop is not installed' }; "
                 "Start-Process -FilePath $app"])
            self.docker = ["docker.exe"]
            self.wait("Docker Desktop", lambda: subprocess.run(
                [*self.docker, "info"], stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL).returncode == 0, timeout=180)
        run(self.compose("config", "--quiet"), env=self.env)
        existing = subprocess.check_output(self.compose("ps", "-aq"), env=self.env, text=True).strip()
        if existing:
            raise RuntimeError(f"Compose project {PROJECT} already exists; stop it before retrying")

    def serial_python(self, port: str) -> list[str]:
        if re.fullmatch(r"COM\d+", port, re.IGNORECASE):
            return windows_python()
        return ["bash", str(CONTROLLERS / "tools" / "idf.sh"), "python"]

    def flash(self, project: Path, port: str, chip: str, python: list[str]) -> None:
        build = project / "build-local-test"
        if re.fullmatch(r"COM\d+", port, re.IGNORECASE):
            run([*python, "-m", "esptool", "--chip", chip, "--port", port,
                 "--before", "default-reset", "--after", "hard-reset",
                 "write-flash", "@flash_args"], cwd=build)
        else:
            run(["bash", str(CONTROLLERS / "tools" / "idf.sh"),
                 "-B", "build-local-test", "-p", port, "flash"], cwd=project)

    def build(self, address: str) -> None:
        main = CONTROLLERS / "main-controller"
        module = CONTROLLERS / "module-controller"
        main_config = prepare_sdkconfig(main, {
            "CONFIG_MACHINE_MQTT_BROKER_URI": json.dumps(f"mqtt://{address}:1883"),
            "CONFIG_MACHINE_ALLOW_INSECURE_HTTP": "y",
            "CONFIG_LWIP_SO_REUSE": "y",
            "CONFIG_MACHINE_REVERSE_TEST_TUNNEL": "y",
            "CONFIG_MACHINE_MOCK_INPUT": "y",
            "CONFIG_MACHINE_ILI9488_DISPLAY": "y",
            "CONFIG_LV_USE_BUILTIN_MALLOC": "n",
            "CONFIG_LV_USE_CLIB_MALLOC": "y",
            "CONFIG_PARTITION_TABLE_SINGLE_APP_LARGE": "n",
            "CONFIG_PARTITION_TABLE_CUSTOM": "y",
            "CONFIG_PARTITION_TABLE_CUSTOM_FILENAME": json.dumps(
                str(CONTROLLERS / "tools" / "local_test_partitions.csv")),
            "CONFIG_ESP_CONSOLE_UART_DEFAULT": "n",
            "CONFIG_ESP_CONSOLE_UART_CUSTOM": "n",
            "CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG": "y",
        })
        module_config = prepare_sdkconfig(module, {})
        for project, config in ((module, module_config), (main, main_config)):
            print(f"Building {project.name}...", flush=True)
            run(["bash", str(CONTROLLERS / "tools" / "idf.sh"), "-B", "build-local-test",
                 "-D", f"SDKCONFIG={config}", "build"], cwd=project)
        server = WORKSPACE / "server"
        run(["cmake", "-S", str(server), "-B", str(server / "build"), "-DBUILD_TESTING=ON",
             f"-DFETCHCONTENT_SOURCE_DIR_DISPENSER_COMMON={WORKSPACE / 'common'}"])
        run(["cmake", "--build", str(server / "build"), "--target", "auth_server", "-j2"])

    def startup(self) -> None:
        address = str(self.args.host_ip) if self.args.host_ip else host_ip()
        if ipaddress.IPv4Address(address).is_loopback:
            raise ValueError("HOST_IP must be reachable by the controllers, not loopback")
        print(f"Broker host: {address}; main: {self.args.main_port}; module: {self.args.module_port}",
              flush=True)
        main_python = self.serial_python(self.args.main_port)
        module_python = self.serial_python(self.args.module_port)
        for python in (main_python, module_python):
            run([*python, "-c", "import serial, esptool"])
        gui_python = main_python if re.fullmatch(
            r"COM\d+", self.args.main_port, re.IGNORECASE) else [sys.executable]
        run([*gui_python, "-c", "import serial, tkinter"])
        windows_relay = bool(shutil.which("powershell.exe"))
        relay_python = windows_python() if windows_relay else [sys.executable]
        relay = CONTROLLERS / "tools/relay/reverse_test_relay.py"
        self.env["MQTT_BIND_ADDRESS"] = address
        self.ensure_docker()
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 18080))
        self.build(address)
        main = CONTROLLERS / "main-controller"
        module = CONTROLLERS / "module-controller"
        server = WORKSPACE / "server"

        self.owns_broker = True
        run(self.compose("up", "-d", "mqtt"), env=self.env)
        broker_address = address
        if shutil.which("powershell.exe"):
            self.start("mqtt-bridge", [sys.executable, str(Path(__file__).resolve()),
                                      "--mqtt-bridge", address])
            broker_address = "127.0.0.1"
        self.wait("MQTT broker", lambda: mqtt_ready(broker_address))
        run(self.compose("exec", "-T", "mqtt", "mosquitto_pub", "-h", "127.0.0.1",
                         "-t", "local-test/probe", "-m", "ready"), env=self.env)
        config = STATE / "server.ini"
        config.write_text(
            f"[database]\npath = {STATE / 'users.sqlite3'}\nbootstrap = true\n"
            f"[server]\nport = 18080\n[mqtt]\nenabled = true\nhost = {broker_address}\n"
            "port = 1883\nclient_id = cslab-local-test-server\n")
        self.start("server", [str(server / "build" / "bin" / "auth_server"), "--config", str(config)], server)
        def server_ready() -> bool:
            with urllib.request.urlopen("http://127.0.0.1:18080/health", timeout=1) as response:
                return json.load(response).get("ready") is True
        self.wait("Server", server_ready)

        self.flash(module, self.args.module_port, "esp32c3", module_python)
        self.flash(main, self.args.main_port, "esp32s3", main_python)
        if self.args.esp_ip:
            esp_ip = str(self.args.esp_ip)
        else:
            destination = STATE / "esp-ip.txt"
            destination.unlink(missing_ok=True)
            script = Path(__file__).resolve()
            windows = re.fullmatch(r"COM\d+", self.args.main_port, re.IGNORECASE)
            self.start("main-boot", [*main_python, windows_path(script) if windows else str(script),
                                   "--capture-ip", self.args.main_port, "--ip-output",
                                   windows_path(destination) if windows else str(destination)])
            boot = self.processes[-1]
            code = boot[1].wait(timeout=100)
            self.processes.remove(boot)
            if code != 0:
                raise RuntimeError(f"IP discovery failed; see {boot[2]} or set ESP_IP")
            esp_ip = str(ipaddress.IPv4Address(destination.read_text().strip()))
        print(f"Main controller IP: {esp_ip}", flush=True)
        self.start("relay", [*relay_python, windows_path(relay) if windows_relay else str(relay), esp_ip])
        self.wait("Relay server connection", lambda: "Relay ready:" in (STATE / "relay.log").read_text())
        self.wait(f"Relay connection to ESP {esp_ip}", lambda: "ESP connected; waiting for its request."
                  in (STATE / "relay.log").read_text())
        gui = CONTROLLERS / "tools/mockgui/mockgui.py"
        windows = re.fullmatch(r"COM\d+", self.args.main_port, re.IGNORECASE)
        self.start("mockgui", [*gui_python, windows_path(gui) if windows else str(gui),
                               "--port", self.args.main_port, "--connect"])
        self.wait("MockGUI", lambda: "MockGUI ready on" in (STATE / "mockgui.log").read_text())
        print("Local tests ready. Scan DEMO-USER-CARD in MockGUI. Ctrl+C stops the stack.\n"
              "CAUTION: confirming a capsule can move the physical servo.", flush=True)
        gui_process = self.processes[-1][1]
        next_broker_check = time.monotonic() + 10
        while True:
            if gui_process.poll() == 0:
                print("MockGUI closed; stopping local tests.", flush=True)
                return
            self.check_processes()
            if time.monotonic() >= next_broker_check:
                running = subprocess.check_output(self.compose(
                    "ps", "--status", "running", "-q", "mqtt"), env=self.env, text=True).strip()
                if not running:
                    raise RuntimeError("MQTT broker stopped unexpectedly")
                next_broker_check = time.monotonic() + 10
            time.sleep(0.5)

    def close(self) -> None:
        for name, process, log in reversed(self.processes):
            stop_process(process)
            print(f"{name}: stopped (log: {log})", flush=True)
        if self.owns_broker:
            run(self.compose("down"), env=self.env)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--main-port", default="COM5")
    parser.add_argument("--module-port", default="COM9")
    parser.add_argument("--host-ip", type=ipaddress.IPv4Address)
    parser.add_argument("--esp-ip", type=ipaddress.IPv4Address)
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--capture-ip", metavar="PORT")
    parser.add_argument("--ip-output", type=Path)
    parser.add_argument("--mqtt-bridge", type=ipaddress.IPv4Address, help=argparse.SUPPRESS)
    parser.add_argument("--mqtt-upstream", type=ipaddress.IPv4Address, help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.mqtt_bridge:
        mqtt_bridge(str(args.mqtt_bridge))
        return 0
    if args.mqtt_upstream:
        mqtt_upstream(str(args.mqtt_upstream))
        return 0
    if args.capture_ip:
        if not args.ip_output:
            parser.error("--capture-ip requires --ip-output")
        capture_ip(args.capture_ip, args.ip_output, 90)
        return 0
    if not args.main_port or not args.module_port or args.main_port.upper() == args.module_port.upper():
        parser.error("Specify two distinct, nonempty serial ports")
    if args.dry_run:
        print(f"1. Detect host LAN IPv4 ({args.host_ip or 'automatic'}) and check Docker/Python\n"
              "2. Build isolated main firmware (LCD, mock input, relay) and module firmware\n"
              "3. Build server; start dedicated MQTT Compose project and isolated demo database\n"
              f"4. Flash module {args.module_port}, then main {args.main_port}\n"
              f"5. Read main IP ({args.esp_ip or 'boot logs'}) and start relay\n"
              f"6. Open MockGUI on {args.main_port}; supervise until Ctrl+C or service exit")
        return 0
    STATE.mkdir(parents=True, exist_ok=True)
    import fcntl

    with (STATE / "run.lock").open("w") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as exc:
            raise RuntimeError("Another local-test target is already running") from exc
        stack = LocalTest(args)
        try:
            stack.startup()
        except KeyboardInterrupt:
            print("\nStopping local tests...", flush=True)
        finally:
            stack.close()
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        print(f"Local tests failed: {error}", file=sys.stderr)
        raise SystemExit(1)
