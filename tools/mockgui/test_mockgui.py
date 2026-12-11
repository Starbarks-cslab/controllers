import os
import select
import time
import tkinter as tk
import unittest
from unittest.mock import patch

import serial

from mockgui import MockGui

try:
    import pty
except ImportError:
    pty = None


@unittest.skipIf(pty is None, "Pseudo-terminal tests require POSIX")
class MockGuiTests(unittest.TestCase):
    def setUp(self):
        try:
            self.root = tk.Tk()
        except tk.TclError as exc:
            self.skipTest(f"Tk display unavailable: {exc}")
        self.root.withdraw()
        self.addCleanup(self.root.destroy)
        with patch("mockgui.list_ports.comports", return_value=[]):
            self.gui = MockGui(self.root)
        self.master, slave = pty.openpty()
        self.addCleanup(os.close, self.master)
        self.gui.port.set(os.ttyname(slave))
        os.close(slave)
        self.gui.toggle_connection()
        self.assertIsNotNone(self.gui.connection)
        self.addCleanup(self.gui.disconnect, "Disconnected")

    def test_controls_send_commands_and_show_serial_output(self):
        for button in self.gui.buttons:
            button.invoke()
        expected = b"encoder -1\nencoder 1\nok\ncancel\n"
        received = b""
        deadline = time.monotonic() + 1
        while len(received) < len(expected):
            timeout = max(0, deadline - time.monotonic())
            self.assertTrue(select.select([self.master], [], [], timeout)[0])
            received += os.read(self.master, len(expected) - len(received))
        self.assertEqual(received, expected)

        os.write(self.master, b"ready\n")
        for _ in range(10):
            if self.gui.connection.in_waiting:
                break
            select.select([], [], [], 0.01)
        self.gui.poll_serial()
        self.assertEqual(self.gui.log.get("1.0", "end-1c"), "ready\n")

    def test_write_failure_disconnects_and_disables_controls(self):
        with patch.object(self.gui.connection, "write", side_effect=serial.SerialException("unplugged")):
            self.gui.send("ok")
        self.assertIsNone(self.gui.connection)
        self.assertIn("unplugged", self.gui.status.get())
        self.assertTrue(all(str(button["state"]) == "disabled" for button in self.gui.buttons))
        self.assertEqual(str(self.gui.card_button["state"]), "disabled")

    def test_scan_card_sends_identifier(self):
        for card in ("DEMO-USER-CARD", "A" * 255, "caf\u00e9"):
            with self.subTest(card=card):
                self.gui.card.set(card)
                self.gui.card_button.invoke()
                expected = f"card {card}\n".encode("utf-8")
                received = b""
                deadline = time.monotonic() + 1
                while len(received) < len(expected):
                    timeout = max(0, deadline - time.monotonic())
                    self.assertTrue(select.select([self.master], [], [], timeout)[0])
                    received += os.read(self.master, len(expected) - len(received))
                self.assertEqual(received, expected)

    def test_scan_rejects_invalid_identifiers(self):
        for card in ("", "A" * 256, "\u00e9" * 128, " A", "A ", "a\nb", "a\x7fb"):
            with self.subTest(card=card):
                self.gui.card.set(card)
                self.gui.card_button.invoke()
                self.assertIn("Card must be", self.gui.status.get())
                self.assertFalse(select.select([self.master], [], [], 0.01)[0])

    def test_log_is_bounded_even_without_newlines(self):
        self.gui.append_log("x" * 100001)
        self.assertEqual(len(self.gui.log.get("1.0", "end-1c")), 100000)

    def test_task_filter_updates_existing_and_incoming_logs(self):
        sensors = "I (1235) C3-01 sensors: sensor read\n"
        ble = "I (3135) module_status: BLE central connected\n"
        wifi = "E (2665) wifi: Wi-Fi disconnected (reason 2)\n"
        self.gui.append_log(sensors + ble + wifi)
        for tag in ("C3-01 sensors", "module_status", "wifi"):
            self.assertIn(tag, self.gui.task_selector["values"])
        self.gui.task_filter.set("module_status")
        self.assertEqual(self.gui.log.get("1.0", "end-1c"), ble)
        subscribed = "I (4135) module_status: Status indications enabled\n"
        self.gui.append_log(sensors + subscribed)
        self.assertEqual(self.gui.log.get("1.0", "end-1c"), ble + subscribed)
        self.gui.task_filter.set("All tasks")
        self.assertEqual(self.gui.log.get("1.0", "end-1c"), sensors + ble + wifi + sensors + subscribed)

    def test_filter_handles_split_colored_headers_and_continuations(self):
        boot = "ready\n"
        self.gui.append_log(boot + "\x1b[0;32mI (2675) Nim")
        self.gui.task_filter.set("Untagged")
        self.gui.append_log("BLE: advertising\x1b[0m\n  disc_mode=2\n\n")
        self.assertEqual(self.gui.log.get("1.0", "end-1c"), boot)
        self.assertIn("NimBLE", self.gui.task_selector["values"])
        self.gui.task_filter.set("NimBLE")
        self.assertEqual(
            self.gui.log.get("1.0", "end-1c"),
            "\x1b[0;32mI (2675) NimBLE: advertising\x1b[0m\n  disc_mode=2\n\n",
        )

    def test_hidden_logs_remain_bounded_and_keep_continuation_tag(self):
        self.gui.append_log("I (1) wifi: " + "x" * 100000)
        self.gui.task_filter.set("module_status")
        self.assertEqual(self.gui.log.get("1.0", "end-1c"), "")
        self.gui.task_filter.set("wifi")
        self.assertEqual(self.gui.log.get("1.0", "end-1c"), "x" * 100000)
        self.gui.task_filter.set("All tasks")
        self.assertEqual(len(self.gui.log.get("1.0", "end-1c")), 100000)

    def test_invalid_connection_settings_are_reported(self):
        self.gui.disconnect("Disconnected")
        self.gui.baud.set("not-a-number")
        self.gui.toggle_connection()
        self.assertIsNone(self.gui.connection)
        self.assertIn("Connection failed", self.gui.status.get())


if __name__ == "__main__":
    unittest.main()
