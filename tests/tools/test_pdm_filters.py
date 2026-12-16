"""PDM-Dezimierer (Task_35): Koeffizienten-Generator und eingecheckte Tabelle."""

import importlib.util
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
_spec = importlib.util.spec_from_file_location(
    "gen_pdm_filters", ROOT / "tools/scripts/gen_pdm_filters.py"
)
gen = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(gen)


def test_checked_in_table_matches_generator() -> None:
    assert gen.OUT.read_text(encoding="utf-8") == gen.render()


def test_sums_are_exact() -> None:
    f = gen.filters()
    for name, *_ in gen.STAGE1:
        assert sum(f[name]) == gen.STAGE1_SUM
    assert sum(f[gen.STAGE2[0]]) == gen.STAGE2_SUM
    assert all(-32768 <= x <= 32767 for x in f[gen.STAGE2[0]])


@pytest.mark.parametrize("stage", gen.STAGE1, ids=lambda s: s[0])
def test_stage1_response(stage) -> None:
    name, taps, fs, *_ = stage
    h = gen.filters()[name]
    assert taps % 8 == 0
    for f in (300, 1000, 6000, 8000):
        assert abs(gen.response_db(h, fs, f)) < 0.05
    # Alles, was bei 48 kHz nach 0 … 8 kHz spiegelt, muss weg
    for f in (40_000, 44_000, 48_000, 52_000, 56_000):
        assert gen.response_db(h, fs, f) < -75


def test_stage2_response() -> None:
    name, _, fs, *_ = gen.STAGE2
    h = gen.filters()[name]
    for f in (300, 1000, 3000, 6000, 6500):
        assert abs(gen.response_db(h, fs, f)) < 0.5
    for f in (9000, 10_000, 12_000, 20_000):
        assert gen.response_db(h, fs, f) < -65
