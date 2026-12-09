import csv
import io

from plot_trials import CENSOR_MIN, read_trials, summarise

FIXTURE = """trial,rate_mlh,syringe_ml,occlusion_ms,threshold_ms,sd2_ms,residual_ms,hard_ms,source
1,1.0,20,1200000,,1300000,1212000,,sim
2,1.0,20,1200000,,1360000,1224000,,sim
3,0.5,20,1200000,,1500000,1236000,,sim
4,0.5,20,1200000,9000000,1440000,1248000,9000000,sim
"""


def test_summarise_medians_in_minutes():
    rows = read_trials(io.StringIO(FIXTURE))
    s = summarise(rows)
    assert abs(s[(1.0, "residual")]["median"] - 0.3) < 1e-9
    assert abs(s[(1.0, "sd2")]["median"] - 13.0 / 6.0) < 1e-9
    assert s[(1.0, "residual")]["n"] == 2


def test_missing_alarm_is_censored():
    rows = read_trials(io.StringIO(FIXTURE))
    s = summarise(rows)
    assert s[(1.0, "threshold")]["median"] == CENSOR_MIN
    assert s[(1.0, "threshold")]["censored"] == 2
    # one real value (130 min) is capped at the censor limit too
    assert s[(0.5, "threshold")]["censored"] == 2


def test_source_is_kept():
    rows = read_trials(io.StringIO(FIXTURE))
    assert {r["source"] for r in rows} == {"sim"}
