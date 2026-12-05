#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
# Run the Kidboy checks and the unchanged Felucca host suite with the real host compiler.
set -eu
repo=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec python3 - "$repo" "$@" <<'PY'
import os
from pathlib import Path
import platform
import subprocess
import sys
import tempfile
root = Path(sys.argv[1])
env = os.environ.copy()
env['CC'] = '/usr/bin/cc'
mode = env.get('CHORDBOY_HOST_SANITIZERS', 'auto')
if mode not in ('auto', 'upstream', 'undefined'):
    raise SystemExit('CHORDBOY_HOST_SANITIZERS: auto, upstream or undefined')
compat = mode == 'undefined' or (mode == 'auto' and platform.system() == 'Darwin'
                              and platform.mac_ver()[0].startswith('27.'))
with tempfile.TemporaryDirectory(prefix='kidboy-host-') as tmp:
    if compat:
        shim = Path(tmp) / 'cc'
        shim.write_text('''#!/usr/bin/env python3
import os, sys
args = []
for arg in sys.argv[1:]:
    if arg.startswith('-fsanitize='):
        kinds = [k for k in arg.split('=',1)[1].split(',') if k != 'address']
        if not kinds: kinds = ['undefined']
        arg = '-fsanitize=' + ','.join(kinds)
    args.append(arg)
os.execv('/usr/bin/cc', ['/usr/bin/cc', *args])
''')
        shim.chmod(0o755)
        env['CC'] = str(shim)
        print('macOS ASan compatibility: UBSan replaces address sanitizer; memory-safety coverage is incomplete.', flush=True)
    # The pure song player (no Felucca, no HAL) under ASan/UBSan.
    core = [env['CC'], '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-pedantic',
            'tests/kid_songs_test.c', 'firmware/chordboy/kid_songs.c']
    binary = str(Path(tmp) / 'kidboy-songs')
    subprocess.run([*core, '-o', binary], cwd=root, env=env, check=True)
    subprocess.run([binary], cwd=root, env=env, check=True)
    subprocess.run([*core, '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                    '-o', binary], cwd=root, env=env, check=True)
    subprocess.run([binary], cwd=root, env=env, check=True)
    if '--core-only' in sys.argv[2:]:
        raise SystemExit(0)
    subprocess.run(['sh', 'tools/chordboy_tests.sh'], cwd=root, env=env, check=True)
    raise SystemExit(subprocess.call(['sh', 'tests/run_tests.sh'], cwd=root, env=env))
PY
