"""Reference model for Script::ShakeFunc waveform selector 0.

This is an analysis/golden-reference helper, not the portable game runtime.
The model follows the ARMv6/ARMv7 integer and float operations documented in
MAP_EVENT_NOTES.md. Amplitudes passed here are already mode-scaled signed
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


def _quarter_and_phase(tick: int, period: int) -> tuple[int, int]:
    """Return the clamped quarter length and native signed-remainder phase."""
    if not 1 <= period <= 0xFF:
        # The native code has no explicit zero-period guard before __modsi3.
        raise ValueError("waveform period must be a nonzero unsigned byte")
    quarter = max(1, period >> 2)
    return quarter, tick % period


def _x_waveform_value(phase: int, amplitude: int, quarter: int) -> int:
    """X branch value before *0.5; second-quarter store is handled by caller."""
    if phase <= quarter:
        return _trunc_div(amplitude * (2 * quarter - phase), quarter)
    if phase <= 2 * quarter:
        # Calculated, but native X writes this to +0x08; Y overwrites it.
        return amplitude - _trunc_div(amplitude * (phase - quarter), quarter)
    if phase <= 3 * quarter:
        return _trunc_div(amplitude * (2 * quarter - phase), quarter)
    return _trunc_div(amplitude * (phase - 3 * quarter), quarter) - amplitude


def _y_waveform_value(phase: int, amplitude: int, quarter: int) -> int:
    """Y branch value before *0.5; its first quarter differs from X."""
    if phase <= quarter:
        return _trunc_div(amplitude * phase, quarter)
    if phase <= 2 * quarter:
        return amplitude - _trunc_div(amplitude * (phase - quarter), quarter)
    if phase <= 3 * quarter:
        return _trunc_div(amplitude * (2 * quarter - phase), quarter)
    return _trunc_div(amplitude * (phase - 3 * quarter), quarter) - amplitude


def shake_waveform0_update(
    phase_counter: int,
    amplitude_x: int,
    period_x: int,
    amplitude_y: int,
    period_y: int,
    previous_x: float = 0.0,
) -> tuple[int, float, float]:
    """Model one waveform-0 update, returning (new tick, X offset, Y offset).

    The native code increments +0x178 first, then calculates X followed by Y.
    During X's second quarter (Qx < phase_x <= 2*Qx), the X calculation stores
    its temporary value into +0x08 instead of +0x04. The Y calculation then
    overwrites +0x08. Therefore X retains its previous value for that update.
    Both final offsets are multiplied by 0.5 by the native common tail.
    """
    if not -128 <= amplitude_x <= 127 or not -128 <= amplitude_y <= 127:
        raise ValueError("amplitudes must fit signed bytes")

    tick = advance_shake_phase_counter(phase_counter)
    quarter_x, phase_x = _quarter_and_phase(tick, period_x)
    quarter_y, phase_y = _quarter_and_phase(tick, period_y)

    if quarter_x < phase_x <= 2 * quarter_x:
        # The X result goes to +0x08 and is overwritten by the Y result below.
        x_before_scale = previous_x
    else:
        x_before_scale = float(
            _x_waveform_value(phase_x, amplitude_x, quarter_x)
        )

    y_before_scale = float(
        _y_waveform_value(phase_y, amplitude_y, quarter_y)
    )
    return tick, x_before_scale * 0.5, y_before_scale * 0.5
