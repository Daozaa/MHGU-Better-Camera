# SPDX-License-Identifier: GPL-3.0-only
"""Build a standalone Forge mod and its corresponding source archive."""
import argparse
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import sys
from zipfile import ZipFile, ZIP_DEFLATED

here = Path(__file__).resolve().parent
name = "MHGU_Better_Camera"
version = "v1.6.0"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--zig', default='zig')
parser.add_argument('--out', type=Path, default=here/'out')
args = parser.parse_args()
out = args.out.resolve()
folder = out / name
nx = folder/'romfs/nativeNX'
plugin = nx/'plugins/better_camera.nro'
subprocess.run([sys.executable, here/'build.py', '--zig', args.zig, here/'camera.c', plugin], check=True)
raw = plugin.read_bytes()
assert raw[16:20] == b'NRO0' and b'forge_onImGuiRender' in raw and b'frame %' not in raw
values = re.search(r'const Settings defaults = \{([0-9,]+)\}', (here/'motion.h').read_text('utf8'))[1]
config = nx/'better_camera/settings.bin'
config.parent.mkdir(exist_ok=True, parents=True)
config.write_bytes(struct.pack('<I13i', 0x36484B4B, *map(int, values.split(','))))
for file in ['README.md','LICENSE']:
    (folder/file).write_bytes((here/file).read_bytes())
files = [plugin, config, folder/'README.md', folder/'LICENSE']
source = [here/file for file in ('README.md','LICENSE','atlas.py','arts.h','build.py','camera.c',
                                 'menu.h','motion.h','nro.ld','package.py','test.c')]
for items, base, prefix, suffix in [(files, out, '', ''), (source, here, name+'_source/', '_source')]:
    package = out/f'{name}_{version}{suffix}.zip'
    with ZipFile(package,'w',ZIP_DEFLATED,compresslevel=9) as archive:
        for f in items:
            archive.write(f, prefix+f.relative_to(base).as_posix())
    with ZipFile(package) as archive:
        assert not archive.testzip() and len(archive.namelist()) == len(items)
        for f in items:
            assert archive.read(prefix+f.relative_to(base).as_posix()) == f.read_bytes()
    print(package.name, package.stat().st_size)
print(plugin.name, hashlib.sha256(raw).hexdigest())
