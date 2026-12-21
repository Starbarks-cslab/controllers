import re


SELECTION = re.compile(r'selected=(\d+) .*selection="Capsule: (.*?) \| (.*?)"')


def test_connected_module_reports_ble_status(controller, settings):
    module = settings.getoption("--e2e-module")
    controller.wait_for(
        lambda line: "S3-04 module_receiver:" in line and f"module={module} " in line,
        f"parsed BLE status from {module}",
    )


def test_login_selection_and_cancel(controller, settings):
    status = controller.wait_for_status("LOGIN")
    assert "machine=idle " in status and "user=no " in status, status

    controller.send("card " + settings.getoption("--e2e-card"))
    try:
        status = controller.wait_for(
            lambda line: ("S3-05 status_logging:" in line and "phase=SELECTION" in line)
            or ("machine_state:" in line and "LOADING -> LOGIN" in line),
            "selection or login failure",
        )
        assert "phase=SELECTION" in status, f"Login failed: {status}"
        assert "machine=idle " in status and "user=yes " in status, status

        expected = {settings.getoption("--e2e-online-flavor"): "online"}
        offline = settings.getoption("--e2e-offline-flavor")
        if offline:
            assert offline not in expected, "Online and offline flavors must differ"
            expected[offline] = "offline"

        for index in range(16):
            if index:
                controller.send("encoder 1")
                status = controller.wait_for(
                    lambda line: "S3-05 status_logging:" in line
                    and "phase=SELECTION" in line
                    and f"selected={index} " in line,
                    f"selection index {index}", timeout=5,
                )
            match = SELECTION.search(status)
            assert match, f"Missing capsule selection: {status}"
            flavor, availability = match.group(2), match.group(3)
            if flavor in expected:
                if expected.pop(flavor) == "online":
                    assert availability in ("Available", "Unavailable: Out of stock",
                                            "Unavailable: Stock uncertain"), status
                else:
                    assert availability == "Unavailable: Module offline", status
            if not expected:
                break
        assert not expected, f"Configured flavors were not found: {', '.join(expected)}"
    finally:
        status = controller.wait_for(
            lambda line: "S3-05 status_logging:" in line
            and ("phase=LOGIN" in line or "phase=SELECTION" in line),
            "login or selection for cleanup",
        )
        if "phase=SELECTION" in status:
            controller.send("cancel")
            status = controller.wait_for_status("LOGIN")
            assert "user=no " in status, status
