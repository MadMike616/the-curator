"""Header-mapped table and town-preset merge primitives. MIT, MadMike."""
from pathlib import Path
import argparse
import csv
import ctypes
import hashlib
import io
import json
import re
import shutil
import struct
from datetime import datetime, timezone

SOURCE = Path(__file__).resolve().parents[1]
NPC = 'madmike_test_merchant'
NAME = 'MadMikeTestMerchantName'
EXCEL = Path('data/global/excel')


def sha(data):
    return hashlib.sha256(data).hexdigest()


def table(raw):
    rows = list(csv.reader(io.StringIO(raw.decode('utf-8-sig')), delimiter='\t'))
    header = rows[0]
    if not all(header) or len(set(header)) != len(header):
        raise ValueError('Table header is empty or ambiguous')
    return header, [dict(zip(header, row + [''] * (len(header)-len(row)))) for row in rows[1:] if row]


def append_row(raw, values):
    header, _ = table(raw)
    missing = {k:v for k,v in values.items() if k not in header and v and k != '*Creator'}
    if missing:
        raise ValueError(f'Cannot map nonempty source columns: {list(missing)}')
    values = dict(values)
    if '*Creator' in header:
        values['*Creator'] = 'MadMike'
    newline = b'\r\n' if b'\r\n' in raw else b'\n'
    row = '\t'.join(str(values.get(k, '')) for k in header).encode('utf-8')
    return raw + (b'' if raw.endswith(b'\n') else newline) + row + newline


def ds1_objects(raw):
    version,w,h,act,tags,count = struct.unpack_from('<6I',raw)
    if version != 18 or tags != 0:
        raise ValueError('Only the reviewed version-18 town presets are supported')
    offset = 24
    for _ in range(count):
        offset = raw.index(0,offset)+1
    walls,floors = struct.unpack_from('<2I',raw,offset)
    offset += 8 + (w+1)*(h+1)*4*(2*walls+floors+1)
    count, = struct.unpack_from('<I',raw,offset)
    rows = [struct.unpack_from('<5I',raw,offset+4+i*20) for i in range(count)]
    if any(t not in (1,2) or x>5*(w+1) or y>5*(h+1) for t,_,x,y,_ in rows):
        raise ValueError('Town object table failed validation')
    return offset,rows


