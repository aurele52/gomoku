"""Positions utilisees pour les tests de couverture."""

OPENINGS = [('empty', []),
 ('center_side', [(9, 9), (10, 9)]),
 ('center_diagonal', [(9, 9), (10, 10), (8, 9), (11, 10)]),
 ('center_flank', [(9, 9), (10, 9), (9, 10), (10, 10), (8, 9), (11, 9)]),
 ('center_vertical', [(9, 9), (9, 10)]),
 ('center_left', [(9, 9), (8, 9)]),
 ('center_diagonal_nw', [(9, 9), (8, 8)]),
 ('center_offset', [(9, 9), (11, 10)]),
 ('vertical_4', [(9, 9), (9, 10), (8, 9), (8, 10)]),
 ('offset_4', [(9, 9), (10, 9), (8, 10), (11, 10)]),
 ('spread_6', [(9, 9), (10, 9), (8, 10), (11, 10), (9, 11), (10, 11)]),
 ('pinwheel_6', [(9, 9), (10, 10), (10, 8), (8, 10), (8, 8), (11, 9)])]
