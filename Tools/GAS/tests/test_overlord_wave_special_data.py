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

    def test_turn_after_the_hold(self):
        for key, m in W.MOVES.items():
            self.assertGreaterEqual(W.steer(key)[0], m['hold'] + 2, f'{key}: no turn while the charge stands')


if __name__ == '__main__':
    unittest.main()
