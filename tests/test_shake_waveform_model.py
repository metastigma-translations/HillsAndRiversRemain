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
        tick, x, y = shake_waveform0_update(
            phase_counter=0,
            amplitude_x=4,
            period_x=8,
            amplitude_y=2,
            period_y=8,
            previous_x=6.0,
        )
        self.assertEqual(tick, 1)
        self.assertEqual(x, 3.0)
        self.assertEqual(y, 1.5)

    def test_x_piecewise_values_across_full_period(self):
        # The input is the counter value before ShakeFunc increments it.
        cases = [
            (0, 3.0),   # tick 1: (4 - 1) * 4 / 2, then *0.5
            (1, 2.0),   # tick 2: (4 - 2) * 4 / 2, then *0.5
            (2, 0.0),   # tick 3: X store goes to +0x08 and is overwritten
            (3, 0.0),   # tick 4: X store goes to +0x08 and is overwritten
            (4, -1.0),  # tick 5: (4 - 5) * 4 / 2, then *0.5
            (5, -2.0),  # tick 6: (4 - 6) * 4 / 2, then *0.5
            (6, -1.0),  # tick 7: ((7 - 6) * 4 / 2 - 4), then *0.5
            (7, 4.0),   # tick 8 wraps phase to 0: (4 * 4 / 2), then *0.5
        ]
        for previous_counter, expected_x in cases:
            with self.subTest(previous_counter=previous_counter):
                _, x, _ = shake_waveform0_update(
                    previous_counter, 4, 8, 2, 8, previous_x=0.0
                )
                self.assertEqual(x, expected_x)

    def test_y_piecewise_values_across_full_period(self):
        expected = [1.5, 1.0, 0.5, 0.0, -0.5, -1.0, -0.5, 2.0]
        for previous_counter, expected_y in enumerate(expected):
            with self.subTest(tick=previous_counter + 1):
                _, _, y = shake_waveform0_update(
                    previous_counter, 4, 8, 2, 8, previous_x=0.0
                )
                self.assertEqual(y, expected_y)

    def test_signed_division_truncates_toward_zero(self):
        # At tick 3, -3 * (4 - 3) / 2 truncates to -1, then scales to -0.5.
        _, _, y = shake_waveform0_update(2, 0, 8, -3, 8)
        self.assertEqual(y, -0.5)

    def test_zero_period_is_rejected_by_reference_model(self):
        with self.assertRaisesRegex(ValueError, "zero/invalid-period"):
            shake_waveform0_update(0, 1, 0, 1, 8)


if __name__ == "__main__":
    unittest.main()
