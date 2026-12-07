import unittest

from tools.shake_waveform_model import (
    MAX_PHASE_MODULUS,
    advance_shake_phase_counter,
    shake_waveform0_update,
)


class ShakeWaveformReferenceTests(unittest.TestCase):
    def test_phase_counter_increments_and_wraps_at_int_max(self):
        self.assertEqual(advance_shake_phase_counter(0), 1)
        self.assertEqual(advance_shake_phase_counter(MAX_PHASE_MODULUS - 2), 0x7FFFFFFE)
        self.assertEqual(advance_shake_phase_counter(MAX_PHASE_MODULUS - 1), 0)

    def test_x_field_holds_previous_value_during_second_quarter(self):
        # Previous counter 2 increments to tick 3; for P=8, Q=2 and Q<r<=2Q.
        tick, x, y = shake_waveform0_update(
            phase_counter=2,
            amplitude_x=4,
            period_x=8,
            amplitude_y=2,
            period_y=8,
            previous_x=6.0,
        )
        self.assertEqual(tick, 3)
        self.assertEqual(x, 3.0)  # previous X value 6.0 is halved, not replaced
        self.assertEqual(y, 0.5)  # Y second quarter: 2 - trunc(2*1/2), then *0.5

    def test_x_piecewise_values_across_full_period(self):
        # The input is the counter value before ShakeFunc increments it.
        cases = [
            (0, 3.0),   # tick 1: 4*(4-1)/2, then *0.5
            (1, 2.0),   # tick 2: 4*(4-2)/2, then *0.5
            (2, 0.0),   # tick 3: X store goes to +0x08 and is overwritten
            (3, 0.0),   # tick 4: X store goes to +0x08 and is overwritten
            (4, -1.0),  # tick 5: 4*(4-5)/2, then *0.5
            (5, -2.0),  # tick 6: 4*(4-6)/2, then *0.5
            (6, -1.0),  # tick 7: 4*(7-6)/2 - 4, then *0.5
            (7, 4.0),   # tick 8 wraps phase to 0: 4*(4-0)/2, then *0.5
        ]
        for previous_counter, expected_x in cases:
            with self.subTest(previous_counter=previous_counter):
                _, x, _ = shake_waveform0_update(
                    previous_counter, 4, 8, 2, 8, previous_x=0.0
                )
                self.assertEqual(x, expected_x)

    def test_y_piecewise_values_across_full_period(self):
        # Y first quarter is A*r/Q, unlike X's A*(2Q-r)/Q.
        expected = [0.5, 1.0, 0.5, 0.0, -0.5, -1.0, -0.5, 0.0]
        for previous_counter, expected_y in enumerate(expected):
            with self.subTest(tick=previous_counter + 1):
                _, _, y = shake_waveform0_update(
                    previous_counter, 4, 8, 2, 8, previous_x=0.0
                )
                self.assertEqual(y, expected_y)

    def test_second_quarter_uses_subtract_after_truncation(self):
        # A=5, Q=3, phase=4: 5 - trunc0(5*(4-3)/3) = 4.
        # A single trunc0(5*(6-4)/3) would be 3, so operation order matters.
        _, _, y = shake_waveform0_update(3, 0, 12, 5, 12)
        self.assertEqual(y, 2.0)

    def test_signed_division_truncates_toward_zero(self):
        # -5 - trunc0(-5/3) = -4; floor division would incorrectly give -3.
        _, _, y = shake_waveform0_update(3, 0, 12, -5, 12)
        self.assertEqual(y, -2.0)

    def test_zero_period_is_rejected_by_reference_model(self):
        with self.assertRaisesRegex(ValueError, "nonzero unsigned byte"):
            shake_waveform0_update(0, 1, 0, 1, 8)


if __name__ == "__main__":
    unittest.main()
