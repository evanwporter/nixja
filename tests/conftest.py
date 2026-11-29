from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent


def pytest_addoption(parser):
    parser.addoption(
        "--bin-dir",
        type=Path,
        default=ROOT / "build" / "debug" / "src",
        help="directory containing compiled binaries",
    )

    parser.addoption(
        "--update",
        action="store_true",
        default=False,
        help="rewrite golden files",
    )


@pytest.fixture
def bin_dir(request):
    return request.config.getoption("--bin-dir").resolve()


@pytest.fixture
def update(request):
    return request.config.getoption("--update")
