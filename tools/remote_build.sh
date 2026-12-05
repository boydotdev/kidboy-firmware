#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
# Build only. No MIDI connection or installer invocation.
set -eu
repo=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec python3 - "$repo" "$@" <<'PY'
import os
import re
from pathlib import Path
import shlex
import subprocess
import sys

root = Path(sys.argv[1])
host = os.environ.get('CHORDBOY_BUILD_HOST', '').strip()
if not host or host.startswith('-') or any(c.isspace() for c in host):
    raise SystemExit('Set CHORDBOY_BUILD_HOST (e.g. user@build-host)')
def remote(args, **kw):
    return subprocess.run(['ssh', '-o', 'BatchMode=yes', host, shlex.join(args)], **kw)
home = remote(['sh', '-c', 'printf "%s" "$HOME"'], check=True, capture_output=True, text=True).stdout
work = os.environ.get('CHORDBOY_BUILD_DIR', home + '/.cache/chordboy-firmware-builds/' + root.name)
for p in (work,):
    if (not p.startswith(home + '/.cache/chordboy-firmware-builds/') or '..' in Path(p).parts
            or not re.fullmatch(r'[A-Za-z0-9/_.-]+', p)):
        raise SystemExit('CHORDBOY_BUILD_DIR must be inside remote ~/.cache/chordboy-firmware-builds/')
toolchain = os.environ.get('CHORDBOY_REMOTE_TOOLCHAIN', home + '/.jieli/toolchain')
toolchain = remote(['realpath', toolchain], check=True, capture_output=True, text=True).stdout.strip()
sdk = os.environ.get('CHORDBOY_REMOTE_SDK', home + '/.cache/chordboy-firmware-sdk')
image = os.environ.get('CHORDBOY_BUILD_IMAGE', 'fm1-build')
remote(['test', '-x', toolchain + '/pi32v2/bin/clang'], check=True)
remote(['test', '-f', sdk + '/cpu/wl82/tools/uboot.boot'], check=True)
remote(['mkdir', '-p', work], check=True)
subprocess.run(['rsync', '-a', '--delete', '--exclude=.git', '--exclude=build/',
                '--exclude=__pycache__/', str(root) + '/', host + ':' + work + '/'], check=True)
uid = remote(['id', '-u'], check=True, capture_output=True, text=True).stdout.strip()
gid = remote(['id', '-g'], check=True, capture_output=True, text=True).stdout.strip()
cmd = ['docker', 'run', '--rm', '--platform', 'linux/amd64', '--user', uid + ':' + gid,
       '-v', work + ':/work', '-v', toolchain + ':/opt/jieli:ro', '-v', sdk + ':/opt/ac79:ro',
       '-w', '/work', '-e', 'JIELI_TOOLCHAIN=/opt/jieli', '-e', 'AC79_SDK=/opt/ac79',
       '-e', 'JIELI_DOCKER=0', '-e', 'PYTHONUNBUFFERED=1']
# Only Felucca build knobs; never forward arbitrary credentials/environment.
for key, value in os.environ.items():
    if key.startswith('FELUCCA_'):
        cmd += ['-e', key + '=' + value]
cmd += [image, './build.sh', *sys.argv[2:]]
(root / 'build').mkdir(exist_ok=True)
with (root / 'build/remote-build.log').open('w') as log:
    proc = subprocess.Popen(['ssh', '-o', 'BatchMode=yes', host, shlex.join(cmd)],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    for line in proc.stdout:
        print(line, end='', flush=True)
        log.write(line)
    rc = proc.wait()
# Fetch diagnostics even on build failure. Preserve the local orchestration log.
fetch = subprocess.run(['rsync', '-a', '--exclude=remote-build.log', host + ':' + work + '/build/',
                        str(root / 'build') + '/']).returncode
raise SystemExit(rc or fetch)
PY
