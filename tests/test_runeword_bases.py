"""Offline base-audit edge cases. MIT, MadMike."""
import hashlib
from pathlib import Path
import sys
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import audit_runeword_bases as audit


class RunewordBaseTests(unittest.TestCase):
    def test_inheritance_second_parent_and_exclusions(self):
        types = [dict(Code=c, Equiv1=a, Equiv2=b) for c, a, b in
                 [('weap', '', ''), ('spea', 'weap', ''), ('amaz', '', ''), ('aspe', 'spea', 'amaz')]]
        _, closures = audit.type_closures(types)
        self.assertTrue(audit.matches_types(closures['aspe'], ['spea'], []))
        self.assertTrue(audit.matches_types(closures['aspe'], ['amaz'], []))
        self.assertFalse(audit.matches_types(closures['aspe'], ['weap'], ['amaz']))
        self.assertFalse(audit.matches_types(closures['aspe'], ['axe'], []))

    def test_cyclic_missing_and_duplicate_types_are_rejected(self):
        cases = [[dict(Code='a', Equiv1='a', Equiv2='')],
                 [dict(Code='a', Equiv1='missing', Equiv2='')],
                 [dict(Code='a', Equiv1='', Equiv2='')] * 2]
        for rows in cases:
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                audit.type_closures(rows)

    def test_socket_threshold_edges_and_item_cap(self):
        row = dict(Code='swor', MaxSocketsLevelThreshold1='25', MaxSocketsLevelThreshold2='40',
                   MaxSockets1='3', MaxSockets2='4', MaxSockets3='6')
        base = dict(gemsockets='5')
        self.assertEqual([audit.socket_capacity(base, row, level) for level in (1, 25, 26, 40, 41, 99)],
                         [3, 3, 4, 4, 5, 5])
        row['MaxSocketsLevelThreshold1'], row['MaxSocketsLevelThreshold2'] = '15', '60'
        self.assertEqual([audit.socket_capacity(base, row, level) for level in (15, 16, 60, 61)], [3, 4, 4, 5])
        row['MaxSocketsLevelThreshold2'] = '10'
        with self.assertRaises(ValueError):
            audit.socket_capacity(base, row, 30)

    def test_exact_socket_requirement_keeps_nonperfect_bases(self):
        bands = [dict(low=1, high=25, max_sockets=3), dict(low=26, high=40, max_sockets=4),
                 dict(low=41, high=99, max_sockets=6)]
        self.assertEqual(audit.legal_level_bands(bands, 4), [[26, 99]])
        self.assertEqual(audit.legal_level_bands(bands, 5), [[41, 99]])
        self.assertEqual(audit.legal_level_bands(bands, 2), [[1, 99]])
        self.assertEqual(audit.legal_level_bands(bands, 7), [])

    def test_headers_are_mapped_by_name_and_invalid_tables_rejected(self):
        path = Path('fixture.txt')
        raw = b'name\tcode\nBase\tcrs\n'
        with mock.patch.object(Path, 'read_bytes', return_value=raw):
            rows, digest = audit.read_table(path, ('code', 'name'))
            self.assertEqual(rows[0]['code'], 'crs')
            self.assertEqual(digest, hashlib.sha256(raw).hexdigest())
        for raw in (b'code\tcode\ncrs\tcrs\n', b'code\t\ncrs\tBase\n',
                    b'name\nBase\n', b'code\tname\ncrs\n', b'code\ncrs\tBase\n'):
            with self.subTest(raw=raw), mock.patch.object(Path, 'read_bytes', return_value=raw), self.assertRaises(ValueError):
                audit.read_table(path, ('code',))


if __name__ == '__main__':
    unittest.main()
