"""Hardware-in-the-Loop: läuft nur mit Gerät, Port aus DICTULA_HIL_PORT (z. B. COM7).

Aufruf: ``$env:DICTULA_HIL_PORT='COM7'; uv run pytest tests/hil -m hil``. Nicht Teil des
Standardlaufs (``testpaths`` in pyproject.toml enthält nur tests/tools).
"""

import os

import pytest

from dictula_cli.client import UsbDevice


def pytest_configure(config: pytest.Config) -> None:
    config.addinivalue_line("markers", "hil: braucht ein echtes Gerät per USB")


@pytest.fixture(scope="session")
def device():
    port = os.environ.get("DICTULA_HIL_PORT")
    if not port:
        pytest.skip("DICTULA_HIL_PORT nicht gesetzt (kein Gerät)")
    dev = UsbDevice(port)
    yield dev
    dev.close()
