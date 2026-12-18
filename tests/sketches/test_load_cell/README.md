# test_load_cell

Connect the HX711 to the ESP32-C3: DT to GPIO6, SCK to GPIO5.
Disconnect the maintenance display first; it uses both pins.

Run `make flash-monitor PORT=COM9` in this folder, replacing COM9 with your port.
The monitor prints raw counts (not grams) every 300 ms, or a warning if the HX711 is not ready.
