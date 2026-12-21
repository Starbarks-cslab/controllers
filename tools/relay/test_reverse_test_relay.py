import queue
import socket
import threading
import unittest
from unittest.mock import MagicMock, call, patch

from reverse_test_relay import main, relay_streams


class ReverseTestRelayTests(unittest.TestCase):
    def run_relay(self, response_parts):
        esp, relay = socket.socketpair()
        upstream, server = socket.socketpair()
        results = queue.Queue()

        def run():
            try:
                results.put(relay_streams(relay, upstream, b"GET / HTTP/1.1\r\n\r\n"))
            finally:
                relay.close()
                upstream.close()

        worker = threading.Thread(target=run, daemon=True)
        worker.start()
        try:
            esp.settimeout(3)
            server.settimeout(3)
            self.assertEqual(server.recv(1024), b"GET / HTTP/1.1\r\n\r\n")
            for part in response_parts:
                server.sendall(part)
                received = b""
                while len(received) < len(part):
                    chunk = esp.recv(len(part) - len(received))
                    self.assertTrue(chunk)
                    received += chunk
                self.assertEqual(received, part)
            server.shutdown(socket.SHUT_WR)
            result = results.get(timeout=3)
            worker.join(timeout=3)
            return result
        finally:
            esp.close()
            server.close()

    def test_fragmented_success_response(self):
        self.assertEqual(self.run_relay([b"HTTP/1.1 2", b"00 OK\r\n\r\n"]), 0)

    def test_unauthorized_response_fails(self):
        self.assertEqual(self.run_relay([b"HTTP/1.1 401 Unauthorized\r\n\r\n"]), 1)

    def test_closed_before_response_fails(self):
        self.assertEqual(self.run_relay([]), 1)

    @patch("reverse_test_relay.time.sleep")
    @patch("reverse_test_relay.relay_streams", side_effect=[1, 0])
    @patch("reverse_test_relay.socket.create_connection")
    def test_continues_after_failed_request(self, connect, relay_streams_mock, sleep):
        first_relay, second_relay = MagicMock(), MagicMock()
        first_relay.recv.return_value = b"first"
        second_relay.recv.return_value = b"second"
        first_upstream, second_upstream = MagicMock(), MagicMock()
        connect.side_effect = [
            ConnectionRefusedError(), first_relay, first_upstream,
            second_relay, second_upstream, KeyboardInterrupt(),
        ]
        with patch("sys.argv", ["relay", "127.0.0.1"]), self.assertRaises(KeyboardInterrupt):
            main()

        self.assertEqual(relay_streams_mock.call_args_list, [
            call(first_relay, first_upstream.__enter__(), b"first"),
            call(second_relay, second_upstream.__enter__(), b"second"),
        ])
        sleep.assert_called_once_with(0.25)

    @patch("reverse_test_relay.time.sleep")
    @patch("reverse_test_relay.relay_streams")
    @patch("reverse_test_relay.socket.create_connection")
    def test_recovers_after_upstream_connection_failure(self, connect, relay_streams_mock, sleep):
        first_relay, second_relay = MagicMock(), MagicMock()
        first_relay.recv.return_value = b"first"
        second_relay.recv.return_value = b"second"
        upstream = MagicMock()
        connect.side_effect = [first_relay, OSError("server unavailable"),
                               second_relay, upstream, KeyboardInterrupt()]
        with patch("sys.argv", ["relay", "127.0.0.1"]), self.assertRaises(KeyboardInterrupt):
            main()

        relay_streams_mock.assert_called_once_with(second_relay, upstream.__enter__(), b"second")
        sleep.assert_called_once_with(0.25)

    @patch("reverse_test_relay.time.sleep")
    @patch("reverse_test_relay.relay_streams")
    @patch("reverse_test_relay.socket.create_connection")
    def test_recovers_from_stale_connection(self, connect, relay_streams_mock, sleep):
        stale, relay, upstream = MagicMock(), MagicMock(), MagicMock()
        stale.recv.side_effect = TimeoutError("no request")
        relay.recv.return_value = b"request"
        connect.side_effect = [stale, relay, upstream, KeyboardInterrupt()]
        with patch("sys.argv", ["relay", "127.0.0.1"]), self.assertRaises(KeyboardInterrupt):
            main()

        stale.settimeout.assert_called_once_with(12)
        self.assertEqual(relay.settimeout.call_args_list, [call(12), call(None)])
        relay_streams_mock.assert_called_once_with(relay, upstream.__enter__(), b"request")
        sleep.assert_called_once_with(0.25)


if __name__ == "__main__":
    unittest.main()
