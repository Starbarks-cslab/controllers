"""Control the main controller's development serial input."""

import argparse
import codecs
import re
import tkinter as tk
from tkinter import ttk

import serial
from serial.tools import list_ports


ANSI_COLOR = re.compile(r"\x1b\[[0-9;]*m")
LOG_TAG = re.compile(r"^\s*[EWIDV]\s+\(\s*\d+\)\s+([^:\r\n]+):")


class MockGui:
    def __init__(self, root):
        self.root = root
        self.connection = None
        self.decoder = codecs.getincrementaldecoder("utf-8")(errors="replace")
        self.port = tk.StringVar()
        self.baud = tk.StringVar(value="115200")
        self.status = tk.StringVar(value="Disconnected")
        self.task_filter = tk.StringVar(value="All tasks")
        self.log_buffer = ""
        self.visible_log = ""
        self.log_tasks = set()
        self.log_prefix_task = "Untagged"

        root.title("Controller mock input")
        root.geometry("720x480")
        root.protocol("WM_DELETE_WINDOW", self.close)

        frame = ttk.Frame(root, padding=10)
        frame.pack(fill="both", expand=True)
        connection_frame = ttk.Frame(frame)
        connection_frame.pack(fill="x")
        ttk.Label(connection_frame, text="Port").pack(side="left")
        self.ports = ttk.Combobox(connection_frame, textvariable=self.port, width=22)
        self.ports.pack(side="left", padx=5)
        ttk.Button(connection_frame, text="Refresh", command=self.refresh_ports).pack(side="left")
        ttk.Label(connection_frame, text="Baud").pack(side="left", padx=(10, 5))
        ttk.Entry(connection_frame, textvariable=self.baud, width=8).pack(side="left")
        self.connect_button = ttk.Button(connection_frame, text="Connect", command=self.toggle_connection)
        self.connect_button.pack(side="left", padx=10)
        ttk.Label(frame, textvariable=self.status, wraplength=680).pack(anchor="w", pady=6)

        controls = ttk.LabelFrame(frame, text="Input", padding=8)
        controls.pack(fill="x")
        self.buttons = []
        for label, command in (
            ("Previous", "encoder -1"),
            ("Next", "encoder 1"),
            ("Start / OK", "ok"),
            ("Cancel", "cancel"),
        ):
            button = ttk.Button(controls, text=label, command=lambda cmd=command: self.send(cmd))
            button.pack(side="left", padx=4)
            self.buttons.append(button)
        card_frame = ttk.Frame(frame)
        card_frame.pack(fill="x", pady=(6, 0))
        ttk.Label(card_frame, text="Card identifier").pack(side="left")
        self.card = tk.StringVar()
        ttk.Entry(card_frame, textvariable=self.card, width=30).pack(side="left", padx=5)
        self.card_button = ttk.Button(card_frame, text="Scan card", command=self.scan_card)
        self.card_button.pack(side="left")
        self.set_connected(False)

        filter_frame = ttk.Frame(frame)
        filter_frame.pack(fill="x", pady=(10, 2))
        ttk.Label(filter_frame, text="Serial output").pack(side="left")
        ttk.Label(filter_frame, text="Task / tag").pack(side="left", padx=(15, 5))
        self.task_selector = ttk.Combobox(
            filter_frame, textvariable=self.task_filter, state="readonly",
            values=("All tasks", "Untagged"), width=30,
        )
        self.task_selector.pack(side="left")
        log_frame = ttk.Frame(frame)
        log_frame.pack(fill="both", expand=True)
        self.log = tk.Text(log_frame, state="disabled", wrap="word")
        scrollbar = ttk.Scrollbar(log_frame, command=self.log.yview)
        self.log.configure(yscrollcommand=scrollbar.set)
        self.log.pack(side="left", fill="both", expand=True)
        scrollbar.pack(side="right", fill="y")
        self.task_filter.trace_add("write", lambda *_: self.render_log())
        self.refresh_ports()
        self.root.after(50, self.poll_serial)

    def refresh_ports(self):
        ports = [port.device for port in list_ports.comports()]
        self.ports["values"] = ports
        if not self.port.get() and len(ports) == 1:
            self.port.set(ports[0])

    def set_connected(self, connected):
        self.connect_button.configure(text="Disconnect" if connected else "Connect")
        for button in self.buttons:
            button.configure(state="normal" if connected else "disabled")
        self.card_button.configure(state="normal" if connected else "disabled")

    def toggle_connection(self):
        if self.connection is not None:
            self.disconnect("Disconnected")
            return
        port = self.port.get().strip()
        try:
            baud = int(self.baud.get())
            if not port or baud <= 0:
                raise ValueError("Enter a port and a positive baud rate")
            connection = serial.Serial(port=None, baudrate=baud, timeout=0, write_timeout=0.2)
            connection.dtr = False
            connection.rts = False
            connection.port = port
            connection.open()
        except (ValueError, serial.SerialException, OSError) as exc:
            self.status.set(f"Connection failed: {exc}")
            return
        self.connection = connection
        self.decoder.reset()
        self.set_connected(True)
        self.status.set(f"Connected to {port} at {baud} baud")

    def disconnect(self, message):
        connection, self.connection = self.connection, None
        self.set_connected(False)
        if connection is not None:
            try:
                connection.close()
            except (serial.SerialException, OSError) as exc:
                message = f"{message}; close failed: {exc}"
        self.status.set(message)

    def send(self, command):
        if self.connection is None:
            self.status.set("Not connected")
            return
        data = (command + "\n").encode("utf-8")
        try:
            if self.connection.write(data) != len(data):
                raise serial.SerialException("Incomplete serial write")
        except (serial.SerialException, OSError) as exc:
            self.disconnect(f"Send failed: {exc}")

    def scan_card(self):
        card = self.card.get()
        try:
            encoded = card.encode("utf-8")
        except UnicodeEncodeError:
            self.status.set("Card identifier is not valid UTF-8")
            return
        if (not encoded or len(encoded) > 255 or card[0] == " " or card[-1] == " "
                or any(byte < 0x20 or byte == 0x7f for byte in encoded)):
            self.status.set("Card must be 1-255 UTF-8 bytes without control characters or surrounding spaces")
            return
        self.send(f"card {card}")

    def append_log(self, text):
        if not text:
            return
        self.log_buffer += text
        excess = len(self.log_buffer) - 100000
        if excess > 0:
            for line in self.log_buffer[:excess].splitlines():
                match = LOG_TAG.match(ANSI_COLOR.sub("", line))
                if match:
                    self.log_prefix_task = match.group(1).strip()
                    self.log_tasks.add(self.log_prefix_task)
            self.log_buffer = self.log_buffer[excess:]
        self.render_log()

    def render_log(self):
        selected = self.task_filter.get()
        task = self.log_prefix_task
        visible = []
        for line in self.log_buffer.splitlines(keepends=True):
            match = LOG_TAG.match(ANSI_COLOR.sub("", line))
            if match:
                task = match.group(1).strip()
                self.log_tasks.add(task)
            if selected == "All tasks" or selected == task:
                visible.append(line)
        self.task_selector["values"] = ("All tasks", "Untagged", *sorted(self.log_tasks))
        text = "".join(visible)
        if text == self.visible_log:
            return
        self.log.configure(state="normal")
        if text.startswith(self.visible_log):
            self.log.insert("end", text[len(self.visible_log):])
        else:
            self.log.delete("1.0", "end")
            self.log.insert("end", text)
        self.visible_log = text
        self.log.see("end")
        self.log.configure(state="disabled")

    def poll_serial(self):
        if self.connection is not None:
            try:
                count = min(self.connection.in_waiting, 4096)
                if count:
                    self.append_log(self.decoder.decode(self.connection.read(count)))
            except (serial.SerialException, OSError) as exc:
                self.disconnect(f"Serial read failed: {exc}")
        self.root.after(50, self.poll_serial)

    def close(self):
        self.disconnect("Disconnected")
        self.root.destroy()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="Initially selected serial port")
    parser.add_argument("--connect", action="store_true", help="Connect at startup")
    args = parser.parse_args()
    if args.connect and not args.port:
        parser.error("--connect requires --port")
    root = tk.Tk()
    gui = MockGui(root)
    if args.port:
        gui.port.set(args.port)
    if args.connect:
        gui.toggle_connection()
        if gui.connection is None:
            message = gui.status.get()
            root.destroy()
            raise RuntimeError(message)
        print(f"MockGUI ready on {args.port}", flush=True)
    root.mainloop()


if __name__ == "__main__":
    main()
