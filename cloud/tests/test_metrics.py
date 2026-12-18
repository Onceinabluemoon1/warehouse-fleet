import pytest

from fleetcloud.metrics import percentile, summarize

pytestmark = pytest.mark.ready


def test_percentile_nearest_rank():
    v = list(range(1, 101))
    assert percentile(v, 50) == 50 and percentile(v, 99) == 99 and percentile(v, 100) == 100 and percentile(v, 0) == 1


def test_percentile_of_one_sample_is_that_sample():
    assert percentile([7.5], 50) == 7.5 and percentile([7.5], 99) == 7.5


def test_percentile_does_not_need_sorted_input():
    assert percentile([5, 1, 4, 2, 3], 50) == 3


def test_percentile_rejects_empty_and_out_of_range():
    with pytest.raises(ValueError): percentile([], 50)
    with pytest.raises(ValueError): percentile([1], 101)


def test_summarize():
    s = summarize([1.0, 2.0, 3.0, 4.0])
    assert (s.count, s.p50, s.p99, s.max) == (4, 2.0, 4.0, 4.0)
