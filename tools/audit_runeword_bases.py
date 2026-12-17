"""Read-only completed-runeword base feasibility audit. MIT, MadMike.

This enumerates table-compatible bases; it neither creates items nor enables
stock. Native socket limits, crafting availability and finished item identity
must still be checked in the game before a candidate can become an offer.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import tomllib


def read_table(path: Path, required: tuple[str, ...]) -> tuple[list[dict], str]:
    raw = path.read_bytes()
    reader = csv.DictReader(io.StringIO(raw.decode('utf-8-sig')), delimiter='\t')
    fields = reader.fieldnames or []
    if not fields or not all(fields) or len(fields) != len(set(fields)) or set(required) - set(fields):
        raise ValueError(f'Missing or ambiguous columns: {path.name}')
    rows = list(reader)
    if any(None in row or any(value is None for value in row.values()) for row in rows):
        raise ValueError(f'Unaligned row: {path.name}')
    return rows, hashlib.sha256(raw).hexdigest()


def number(row: dict, key: str, default: int = 0) -> int:
    return int(row.get(key) or default)


def type_closures(rows: list[dict]) -> tuple[dict, dict]:
    types = {}
    for row in rows:
        code = row['Code']
        if not code:
            continue
        if code in types:
            raise ValueError(f'Duplicate item type: {code}')
        types[code] = row
    closures = {}

    def visit(code: str, pending: frozenset[str]) -> frozenset[str]:
        if code in pending:
            raise ValueError(f'Cyclic item type: {code}')
        if code not in types:
            raise ValueError(f'Unknown item type: {code}')
        if code not in closures:
            result = {code}
            for key in ('Equiv1', 'Equiv2'):
                parent = types[code][key]
                if parent:
                    result.update(visit(parent, pending | {code}))
            closures[code] = frozenset(result)
        return closures[code]

    for code in types:
        visit(code, frozenset())
    return types, closures


def socket_capacity(base: dict, item_type: dict, level: int) -> int:
    if not 1 <= level <= 99:
        raise ValueError('Audit item level must be 1..99')
    first = number(item_type, 'MaxSocketsLevelThreshold1')
    second = number(item_type, 'MaxSocketsLevelThreshold2')
    if not 1 <= first <= second <= 99:
        raise ValueError(f'Unsupported socket thresholds: {item_type["Code"]}')
    band = 1 if level <= first else 2 if level <= second else 3
    return min(number(base, 'gemsockets'), number(item_type, f'MaxSockets{band}'))


def legal_level_bands(capacities: list[dict], rune_count: int) -> list[list[int]]:
    bands = []
    for band in capacities:
        if band['max_sockets'] < rune_count:
            continue
        if bands and bands[-1][1] == band['low'] - 1:
            bands[-1][1] = band['high']
        else:
            bands.append([band['low'], band['high']])
    return bands


def matches_types(base_types: frozenset[str], allowed: list[str], excluded: list[str]) -> bool:
    return bool(base_types.intersection(allowed)) and not base_types.intersection(excluded)


def tier(base: dict) -> str:
    for key, label in (('normcode', 'normal'), ('ubercode', 'exceptional'), ('ultracode', 'elite')):
        if base.get(key) == base['code']:
            return label
    return 'unclassified'


def audit(package: Path, catalog_path: Path) -> dict:
    excel = package / 'data/global/excel'
    provenance = {}

    def table(name: str, required: tuple[str, ...]) -> list[dict]:
        rows, digest = read_table(excel / f'{name}.txt', required)
        provenance[f'{name}.txt'] = digest
        return rows

    rows = table('itemtypes', ('Code', 'Equiv1', 'Equiv2', 'MaxSockets1', 'MaxSockets2',
                              'MaxSockets3', 'MaxSocketsLevelThreshold1', 'MaxSocketsLevelThreshold2'))
    types, closures = type_closures(rows)
    if 'ques' not in types:
        raise ValueError('Missing quest item type')
    item_fields = ('code', 'name', 'type', 'type2', 'gemsockets', 'spawnable', 'quest',
                   'normcode', 'ubercode', 'ultracode', 'level', 'levelreq')
    bases = {}
    seen = set()
    for table_name in ('weapons', 'armor'):
        for row in table(table_name, item_fields):
            code = row['code']
            if not code or code == 'Expansion':
                continue
            if code in seen:
                raise ValueError(f'Duplicate base code: {code}')
            seen.add(code)
            ancestry = closures[row['type']] | (closures[row['type2']] if row['type2'] else frozenset())
            if row['spawnable'] != '1' or number(row, 'quest') or 'ques' in ancestry or number(row, 'gemsockets') <= 0:
                continue
            capacities = [socket_capacity(row, types[row['type']], level) for level in range(1, 100)]
            if not max(capacities):
                continue
            bases[code] = {
                'name': row['name'], 'table': table_name, 'tier': tier(row),
                'primary_type': row['type'], 'types': sorted(ancestry),
                'base_quality_level': number(row, 'level'), 'base_required_level': number(row, 'levelreq'),
                'base_socket_limit': number(row, 'gemsockets'),
                'socket_limits_by_item_level': [
                    {'low': low, 'high': high, 'max_sockets': capacities[low - 1]}
                    for low, high in ((1, number(types[row['type']], 'MaxSocketsLevelThreshold1')),
                                      (number(types[row['type']], 'MaxSocketsLevelThreshold1') + 1,
                                       number(types[row['type']], 'MaxSocketsLevelThreshold2')),
                                      (number(types[row['type']], 'MaxSocketsLevelThreshold2') + 1, 99))
                    if low <= high
                ],
                'staffmods': types[row['type']].get('StaffMods', ''),
            }
    recipes = table('runes', ('Name', '*Rune Name', 'complete') +
                    tuple(f'{prefix}{i}' for prefix, count in (('itype', 6), ('etype', 3), ('Rune', 6))
                          for i in range(1, count + 1)))
    catalog_raw = catalog_path.read_bytes()
    provenance['market-catalog.toml'] = hashlib.sha256(catalog_raw).hexdigest()
    entries = [entry for entry in tomllib.loads(catalog_raw.decode('utf-8'))['entries'] if entry['kind'] == 'runeword']
    by_record = {entry['runeword']: entry for entry in entries}
    if len(by_record) != len(entries):
        raise ValueError('Duplicate catalog runeword record')
    enabled = {i for i, recipe in enumerate(recipes) if recipe['complete'] == '1'}
    if enabled != set(by_record):
        raise ValueError('Enabled recipe/catalog coverage differs')
    result = []
    for record in sorted(enabled):
        recipe, entry = recipes[record], by_record[record]
        if entry['id'] != 'runeword:' + recipe['Name']:
            raise ValueError('Runeword native ordinal/key mismatch')
        runes = [recipe[f'Rune{i}'] for i in range(1, 7) if recipe[f'Rune{i}']]
        if not 2 <= len(runes) <= 6 or any(recipe[f'Rune{i}'] == '' for i in range(1, len(runes) + 1)):
            raise ValueError(f'Invalid rune sequence: {recipe["Name"]}')
        allowed = [recipe[f'itype{i}'] for i in range(1, 7) if recipe[f'itype{i}']]
        excluded = [recipe[f'etype{i}'] for i in range(1, 4) if recipe[f'etype{i}']]
        if not allowed or any(code not in types for code in allowed + excluded):
            raise ValueError(f'Unknown recipe item type: {recipe["Name"]}')
        eligible = []
        for code, base in sorted(bases.items()):
            if not matches_types(frozenset(base['types']), allowed, excluded):
                continue
            bands = legal_level_bands(base['socket_limits_by_item_level'], len(runes))
            if bands:
                eligible.append({'code': code, 'item_level_bands': bands})
        if not eligible:
            raise ValueError(f'No compatible base for {recipe["Name"]}')
        result.append({
            'record': record, 'key': recipe['Name'], 'name': entry['name'],
            'runes': runes, 'exact_sockets': len(runes), 'allowed_types': allowed, 'excluded_types': excluded,
            'crafting_gates': {key: recipe.get(key, '') for key in
                               ('disallowCraftingInLadder', 'disallowCraftingInNonLadder', 'firstLadderSeason', 'lastLadderSeason')},
            'automatic_quote': entry['automatic_quote'], 'stock_enabled': entry['offerable'],
            'compatible_bases': eligible,
        })
    return {
        'author': 'MadMike', 'license': 'MIT', 'schema': 1,
        'scope': 'Read-only table compatibility; not a native crafting or availability certification.',
        'quality_candidates': ['normal', 'superior'],
        'conditions_not_enumerated': ['ethereal legality', 'superior rolls', 'staffmods', 'native crafting/mode gates'],
        'runtime_requirements': ['getMaxSockets on actual base', 'native recipe availability',
                                 'exact socket count', 'real rune children in order', 'finished identity/roll verification'],
        'source_sha256': provenance,
        'summary': {'runewords': len(result), 'socketable_spawnable_bases': len(bases),
                    'base_recipe_pairs': sum(len(row['compatible_bases']) for row in result),
                    'stock_enabled': sum(row['stock_enabled'] for row in result)},
        'bases': dict(sorted(bases.items())), 'runewords': result,
    }


def write_audit(result: dict, output: Path) -> None:
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    with output.with_suffix('.csv').open('w', encoding='utf-8', newline='') as stream:
        writer = csv.writer(stream)
        writer.writerow(['runeword', 'record', 'runes', 'sockets', 'base_code', 'base_name', 'tier', 'table', 'item_level_bands'])
        for row in result['runewords']:
            for candidate in row['compatible_bases']:
                base = result['bases'][candidate['code']]
                writer.writerow([row['name'], row['record'], ' '.join(row['runes']), row['exact_sockets'], candidate['code'],
                                 base['name'], base['tier'], base['table'],
                                 ';'.join(f'{low}-{high}' for low, high in candidate['item_level_bands'])])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--package', required=True, type=Path)
    parser.add_argument('--catalog', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    targets = (args.output.resolve(), args.output.with_suffix('.csv').resolve())
    if args.output.suffix.lower() != '.json' or any(
            target.is_relative_to(args.package.resolve()) or target == args.catalog.resolve() for target in targets):
        parser.error('Choose a .json output outside the input package and catalog.')
    report = audit(args.package, args.catalog)
    write_audit(report, args.output)
    print(json.dumps(report['summary']))
