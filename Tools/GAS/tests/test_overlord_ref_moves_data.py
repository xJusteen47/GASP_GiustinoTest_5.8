# Pure checks of Tools/GAS/overlord_ref_moves_data.py (no editor): python3 -m unittest Tools/GAS/tests/test_overlord_ref_moves_data.py
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import overlord_ref_moves_data as D  # noqa: E402


class RefMoves(unittest.TestCase):
    def test_windows_inside_the_move(self):
        for key, m in D.MOVES.items():
            self.assertLess(m['faf'], m['total'], key)
            for first, last, _path, boxes in m['windows']:
                self.assertLessEqual(first, last, key)
                self.assertLess(D.tl(last), m['faf'], f'{key}: a hitbox after the first actionable frame')
                for hit, *_ in boxes:
                    self.assertIn(hit, m['hits'], key)

    def test_centred_on_the_facing(self):
        """Owner 2026-11-25: swings centred, or precision suffers. Vertical paths stay at y 0; a horizontal swing is symmetric about the facing"""
        for key, m in D.MOVES.items():
            for window in m['windows']:
                path = window[2]
                if path[0] == 'horizontal':
                    self.assertAlmostEqual(path[2], -path[3], msg=key)
                    continue
                for _hit, _r, _half, keys in D.window_keys(window):
                    for _f, centre, _rot in keys:
                        self.assertAlmostEqual(centre[1], 0.0, places=6, msg=key)

    def test_landing_windows_tile_the_aerials(self):
        for key, m in D.MOVES.items():
            if not m['air']:
                self.assertIsNone(m['landing'], key)
                continue
            frame = 1
            for first, last, _what in m['landing']:
                self.assertEqual(first, frame, key)
                frame = (last or m['total']) + 1
            self.assertGreater(frame, m['total'], key)

    def test_charge_and_release_turn(self):
        """Owner 2026-11-30: F.S charges on Smash frame 14, turns at once on the release, at most 30 deg; aerials carry the shared charge"""
        hold, max_hold, scale, degrees, start, end = D.charge('FS')
        self.assertEqual(hold, D.tl(14))
        self.assertEqual((max_hold, scale, degrees), (60, 1.4, D.CHARGE_CONE))
        self.assertEqual((start, end), (0, hold + 3))             # from the press to the frame after the release
        rate, keys = D.release_turn_curve('FS')

        def at(frame):
            t = (frame - start) / float(end - start)
            for (t0, v0), (t1, v1) in zip(keys, keys[1:]):
                if t0 <= t <= t1:
                    return v0 + (v1 - v0) * (t - t0) / (t1 - t0)
        self.assertEqual(at(hold + 1), 1.0)                       # still the slow charge rate on the frame the stall resolves
        self.assertAlmostEqual(rate * at(hold + 2) / 60.0, 30.0)   # one 30 deg step on the release frame
        self.assertLess(end, D.tl(D.MOVES['FS']['windows'][0][0]))
        self.assertIsNone(D.charge('NS'))
        for key, m in D.MOVES.items():
            if m['air']:
                h, _mx, s, deg, st, en = D.charge(key)
                self.assertLess(h, D.tl(m['windows'][0][0]) - 2, key)
                self.assertEqual((s, deg, st, en), (1.0, 15.0, h + 2, -1), key)

    def test_fsair_is_ike_fair(self):
        m = D.MOVES['FSAir']
        self.assertEqual((m['command'], m['air'], m['total'], m['faf']), ('Command.Strong.Directional', True, 69, 51))
        self.assertEqual(D.hit_numbers('FSAir', 'Slash')['hitstop'], 14)    # floor(13 x 0.65 + 6)
        self.assertEqual(set(D.PLAYTEST_MOVES), {'FS', 'FSAir'})

    def test_smash_conversions(self):
        self.assertEqual(D.hitlag(24.0), 21)          # floor(24 x 0.65 + 6)
        self.assertEqual(D.hit_numbers('FS', 'Clean')['bkb_cms'], 61 * 22.5)


if __name__ == '__main__':
    unittest.main()
