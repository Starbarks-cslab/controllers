import queue
import socket
import threading
import unittest

from reverse_test_relay import relay_streams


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


if __name__ == "__main__":
    unittest.main()
