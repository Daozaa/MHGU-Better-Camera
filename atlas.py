# SPDX-License-Identifier: GPL-3.0-only
"""Regenerate the compact list from the user's offline MHGU 1.4.0 atlas."""
import sys
import sqlite3
from pathlib import Path

with sqlite3.connect(Path(sys.argv[1]).resolve().as_uri()+'?mode=ro', uri=True) as db:
    rows = list(db.execute('select distinct weapon_code,act_st,act_no from hunter_art_action_entries order by 1,2,3'))
assert sorted(a for w,g,a in rows if w=='com' and g==0x4000)==list(range(1,11))
out=['// GU 1.4.0 hunter_art_action_entries. One bit per weapon action number.',
     'static const uint32_t art_mask[15][4] = {']
for i in range(15):
    bits=sum(1 << a for w,g,a in rows if w==f'w{i:02d}' and g==16)
    assert bits.bit_length()<=128
    out.append('    {'+', '.join(f'0x{bits >> j & 0xffffffff:08x}u' for j in (0,32,64,96))+'}, // w%02d'%i)
out.append('};')
Path(__file__).with_name('arts.h').write_text('\n'.join(out)+'\n',encoding='utf8')
print(len(rows),'distinct routes')
