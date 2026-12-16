# test_server

A sketch for the ESP32-S3 that answers one question: from a given Wi-Fi network, can the board reach the MQTT broker and the server's REST API?

It joins the network and then checks each target step by step (name lookup, TCP connection, then an MQTT login or a REST request), on the public path and on the address the server has on its own network. A public web site is checked first as a control, to tell a network without internet apart from an unreachable server. The result table is printed on the serial monitor and the test repeats every minute.

Success is `OVERALL: SUCCESS`: the broker and the REST API each answered on at least one path.

## Run

1. Copy `sdkconfig.local.example` to `sdkconfig.local` and set the Wi-Fi name and password. The file is not committed.
2. Optionally set `CONFIG_TEST_MQTT_PASSWORD` to the broker password of `main-controller`. With it the test logs in and publishes one message on `capsule-dispenser/v1/test-dispenser/main/status`; without it, a refused login still counts as reaching the broker.
3. In this folder:

```
make flash-monitor PORT=COM9
```

The addresses tested are settings too (`idf.py menuconfig`, under "Server reachability test"); their defaults are in `main/Kconfig.projbuild`.

## Reading a failure

| Message | Meaning |
|---|---|
| `name lookup failed` | The hostname has no public DNS record: Tailscale Funnel is not active for the Pi |
| `TCP port ... did not answer (timeout)` | The address is not routable from this network, or a firewall drops the connection |
| `TCP port ... refused the connection` | The machine was reached, but nothing listens on that port |
| `accepts TCP, but the ... handshake failed` | Reached, but TLS or the protocol failed (wrong port, or a certificate problem) |
