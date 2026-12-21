# Hardware end-to-end tests

## Prerequisites

- Flash the main controller with serial mock input and status logging enabled.
- Power the main controller and the designated BLE module.
- Start the server and any required relay; keep the controller on its login screen.
- Use a test card with a positive remaining budget. The online flavor must be
  assigned to the connected module. Optionally, configure an offline flavor
  that is assigned to the dispenser but whose module is not powered.
- Disconnect the mock GUI and any serial monitor from the main controller.
- Run Python on the OS that owns the serial port. For a Windows COM port from
  WSL, run Windows Python (`py.exe`) rather than WSL Python.

From `controllers/`, install the requirements using the same Python that will
run the tests (or use your virtual environment's Python):

```sh
py.exe -3 -m pip install -r tests/e2e/requirements.txt
# On Linux instead: python3 -m pip install -r tests/e2e/requirements.txt
```

```sh
py.exe -3 -m pytest tests/e2e -v \
  --e2e-port COM5 --e2e-card DEMO-USER-CARD \
  --e2e-module demo-module-decaf --e2e-online-flavor decaf \
  --e2e-offline-flavor espresso
```

Omit `--e2e-offline-flavor` if no offline module is expected.
