"""Reference model for Script::ShakeFunc waveform selector 0.

This is an analysis/golden-reference helper, not the portable game runtime.
The model follows the ARMv6/ARMv7 integer and float operations documented in
MAP_EVENT_NOTES.md. Amplitudes passed here are the already mode-scaled signed
values from Script +0x184/+0x188.
"""
from __future__ import annotations

MAX_PHASE_MODULUS = 0x7FFFFFFF


def advance_shake_phase_counter(counter: int) -> int:
    """Advance Script +0x178 exactly as the native 31-bit counter does."""
    if not 0 <= counter < MAX_PHASE_MODULUS:
        raise ValueError(
            f"phase counter must be in 0..0x7ffffffe, got {counter}"
        )
    advanced = counter + 1
    return 0 if advanced == MAX_PHASE_MODULUS else advanced


def _trunc_div(numerator: int, denominator: int) -> int:
    """Signed integer division with ARM __divsi3/C truncation toward zero."""
    if denominator <= 0:
        raise ValueError("waveform denominator must be positive")
    magnitude = abs(numerator) // denominator
    return -magnitude if numerator < 0 else magnitude


def _waveform_value(phase: int, amplitude: int, period: int) -> int:
    """Return one native waveform-0 integer value before the final *0.5."""
    if not 1 <= period <= 0xFF:
        # The native code has no explicit zero-period guard before __modsi3.
        raise ValueError("waveform period must be a nonzero unsigned byte")
    quarter = max(1, period >> 2)
    if phase < 0 or phase >= period:
        raise ValueError("phase must be the nonnegative remainder within period")

    if phase <= 3 * quarter:
        numerator = amplitude * (2 * quarter - phase)
        return _trunc_div(numerator, quarter)

    numerator = amplitude * (phase - 3 * quarter)
    return _trunc_div(numerator, quarter) - amplitude


def shake_waveform0_update(
    phase_counter: int,
    amplitude_x: int,
    period_x: int,
    amplitude_y: int,
    period_y: int,
    previous_x: float = 0.0,
) -> tuple[int, float, float]:
    """Model one waveform-0 update and return (new counter, x offset, y offset).

    ShakeFunc increments +0x178 before calculating the waveform. The first
    (X-parameter) branch writes +0x08 only when Qx < phase_x <= 2*Qx; the
    following Y-parameter branch overwrites +0x08 unconditionally. Thus +0x04
    retains its prior value during the second quarter, then the common native
    tail multiplies both stored offsets by 0.5.
    """
    if not -128 <= amplitude_x <= 127 or not -128 <= amplitude_y <= 127:
        raise ValueError("amplitudes must fit signed bytes")
    if not 1 <= period_x <= 0xFF:
        raise ValueError("native waveform path has no zero/invalid-period guard for X")
    if not 1 <= period_y <= 0xFF:
        raise ValueError("native waveform path has no zero/invalid-period guard for Y")

    tick = advance_shake_phase_counter(phase_counter)
    phase_x = tick % period_x
    phase_y = tick % period_y

    quarter_x = max(1, period_x >> 2)
    if quarter_x < phase_x <= 2 * quarter_x:
        # X-branch's +0x08 store is overwritten by the Y branch below.
        x_before_scale = previous_x
    else:
        x_before_scale = float(
            _waveform_value(phase_x, amplitude_x, period_x)
        )

    y_before_scale = float(
        _waveform_value(phase_y, amplitude_y, period_y)
    )
    return tick, x_before_scale * 0.5, y_before_scale * 0.5
