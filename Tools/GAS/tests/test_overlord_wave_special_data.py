# Pure checks of Tools/GAS/overlord_wave_special_data.py (no editor): python3 -m unittest Tools/GAS/tests/test_overlord_wave_special_data.py
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import overlord_wave_special_data as W  # noqa: E402


class WaveSpecial(unittest.TestCase):
    def test_invariants(self):
        self.assertTrue(W.check())

    def test_shapes_tell_the_two_apart(self):
        h, v = W.MOVES['H']['extent'], W.MOVES['V']['extent']
        self.assertGreater(h[1], h[2], 'horizontal: wider than tall')
        self.assertGreater(v[2], v[1], 'vertical: taller than wide')
        self.assertGreater(W.MOVES['V']['hit']['angle'], W.MOVES['H']['hit']['angle'], 'vertical launches higher')

    def test_charge_and_growth(self):
        self.assertEqual(W.size_at('V', W.LIFETIME // 2), tuple(round(e * 1.25, 2) for e in W.MOVES['V']['extent']))
        self.assertEqual(W.size_at('H', 0, 1.0), tuple(round(e * W.CHARGE_SIZE_SCALE, 2) for e in W.MOVES['H']['extent']))

    def test_switch_only_from_horizontal_startup(self):
        self.assertIsNone(W.switch_window('V'))
        first, end = W.switch_window('H')
        self.assertLessEqual(first, W.MOVES['H']['hold'])
        self.assertGreater(end, W.MOVES['H']['hold'], 'the switch works during the charge too')

    def test_carry_grace_covers_the_first_charge_frames(self):
        self.assertGreater(W.CARRY_GRACE_FRAMES, W.MOVES['H']['hold'], 'the grace reaches into the charge, not only the startup')

    def test_slow_turn_while_charging_then_one_step_on_release(self):
        for key, m in W.MOVES.items():
            start, end = W.steer(key)
            self.assertEqual(end, m['hold'] + 3, key)
            rate, keys = W.release_turn_curve(key)
            span = float(end - start)
            at = lambda f: next(v for t, v in reversed(keys) if t <= (f - start) / span)  # noqa: E731 (step lookup is enough at the keys)
            self.assertEqual(at(m['hold'] + 1), 1.0, f'{key}: hold + 1 (the frame the stalled tick resolves) stays slow')
            self.assertAlmostEqual(at(m['hold'] + 2) * rate / W.SIM_HZ_EXACT, W.CHARGE_STEER, msg=f'{key}: one 30 deg step on the release')


if __name__ == '__main__':
    unittest.main()
