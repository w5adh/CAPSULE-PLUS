#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 Capsule+ (W5ADH)
"""Build Capsule+ for a radio.

    python3 tools/build.py [--board dm32] [--version 0.1] [--jobs N] [--tree build/rf] [--out dist]

1. Fetches the base firmware source at the commit pinned in base.lock into --tree (a dedicated directory, reset to
   that commit on every build, so the image is the pin plus Capsule+ and nothing else).
2. Copies Capsule+'s own files (src/) over it and applies its patches (patches/*.patch, in name order).
3. Writes the release number into core/ui/capsule_plus_version.h.
4. Builds two images with make (csky-elf-gcc on PATH: the C-SKY build image, see .github/workflows/build.yml): the main
   one in English, and the Spanish one (make VARIANT=es, src/config/variants/es.mk).
5. Packages the codec-less image and its manifest into --out as capsule-plus-<board>-<version>.bin / .json, with
   SHA256SUMS and the license texts. Flashing it keeps the radio's own codec.

Never opens a serial port and never touches a radio.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def run(*args, cwd=None):
    print('+', ' '.join(str(a) for a in args), flush=True)
    subprocess.run([str(a) for a in args], check=True, cwd=cwd)


def out(*args, cwd=None):
    return subprocess.run([str(a) for a in args], check=True, cwd=cwd, capture_output=True, text=True).stdout.strip()


def lock():
    values = {}
    for line in (ROOT / 'base.lock').read_text().splitlines():
        line = line.strip()
        if line and not line.startswith('#') and '=' in line:
            k, v = line.split('=', 1)
            values[k.strip()] = v.strip()
    return values['url'], values['commit']


def prepare(tree, version, board):
    url, pin = lock()
    if not (tree / '.git').exists():
        tree.mkdir(parents=True, exist_ok=True)
        if any(tree.iterdir()):
            sys.exit(f'{tree} is not empty: choose a separate build tree')
        run('git', 'init', '-q', tree)
        run('git', 'config', 'core.autocrlf', 'false', cwd=tree)
        run('git', 'remote', 'add', 'origin', url, cwd=tree)
        run('git', 'fetch', '-q', '--depth=1', 'origin', pin, cwd=tree)
        run('git', 'checkout', '-q', '--detach', pin, cwd=tree)
    if out('git', 'rev-parse', 'HEAD', cwd=tree) != pin:
        sys.exit(f'{tree} is not at {pin}: remove it and build again')
    run('git', 'reset', '-q', '--hard', pin, cwd=tree)
    run('git', 'clean', '-q', '-fdx', '-e', 'build/', cwd=tree)
    # Capsule+'s own files, then its changes to the base's
    shutil.copytree(ROOT / 'src', tree, dirs_exist_ok=True)
    for patch in sorted((ROOT / 'patches').glob('*.patch')):
        run('git', 'apply', '--binary', patch, cwd=tree)
    hdr = tree / 'core/ui/capsule_plus_version.h'
    hdr.write_text(hdr.read_text().replace('#define CAPSULE_PLUS_VERSION "dev"',
                                           '#define CAPSULE_PLUS_VERSION "%s"' % version))
    mods = ['third_party/FreeRTOS-Kernel']
    if board != 'dm32':		# the TYT radios are STM32F4 with TinyUSB
        mods += ['third_party/stm32f4xx-hal-driver', 'third_party/cmsis-device-f4', 'third_party/cmsis-core',
                 'third_party/tinyusb']
    run('git', 'submodule', 'update', '--init', '--depth=1', *mods, cwd=tree)


# The images a release carries: the main one (English) and the Spanish one (src/config/variants/es.mk)
VARIANTS = ('', 'es')


BUILD_OPTION = {'md380': 'BAND=uhf', 'mduv380': 'POWER=5w'}


# DM-32UV: VFO AUTO mode is in, and link time optimization makes the room for it. The modem files stay out of it:
# platform/hrc7000/common.ld places them in RAM by object file name.
BOARD_MAKE = {'dm32': ['CONFIG_MONITOR_SCAN=y', 'LTO=1', 'LTO_EXCLUDE=platform/hrc7000/dmr_glue.c '
                       'drivers/modem/hrc7000/hrc7000_dmr.c drivers/modem/hrc7000/hrc7000_bs.c']}


def package(tree, board, version, dist, variant, sums):
    dist.mkdir(parents=True, exist_ok=True)
    tmp = tree / 'build' / 'release'
    if tmp.exists():
        shutil.rmtree(tmp)
    commit = out('git', 'rev-parse', 'HEAD', cwd=ROOT) if (ROOT / '.git').exists() else out('git', 'rev-parse', 'HEAD', cwd=tree)
    bdir = board + ('-' + variant if variant else '')
    extra = ['--variant', variant] if variant else []
    # the TYT radios' default builds (UHF, 5 W) say so in the manifest: the flasher installs an image only when it
    # declares the build its radio entry asks for (radios.json fixed_options)
    if board in BUILD_OPTION:
        extra += ['--build-option', BUILD_OPTION[board]]
    run('python3', 'tools/release.py', '--board', board, '--version', 'v' + version, '--git', commit, *extra,
        '--bin', f'build/{bdir}/rfoundry_{board}.bin', '--out', tmp, cwd=tree)
    stem = 'capsule-plus-%s-%s' % (bdir, version)
    for src in sorted(tmp.iterdir()):
        if src.name == 'SHA256SUMS':
            continue
        name = stem + src.suffix
        data = src.read_bytes()
        if src.suffix == '.json':
            man = json.loads(data)
            old_bin = next((p.name for p in tmp.iterdir() if p.suffix == '.bin'), None)
            text = json.dumps(man, indent=1)
            if old_bin:
                text = text.replace(old_bin, stem + '.bin')
            data = (text + '\n').encode()
        (dist / name).write_bytes(data)
        sums.append('%s  %s\n' % (hashlib.sha256(data).hexdigest(), name))


def finish(tree, dist, sums):
    (dist / 'SHA256SUMS').write_text(''.join(sums))
    # the license texts go with the image: Capsule+'s (GPL-3.0-or-later, with NOTICE naming every author), the base
    # firmware's (MIT, its copyright notice), Codec 2's (LGPL-2.1, M17 voice) and the fonts'
    shutil.copy(ROOT / 'LICENSE', dist / 'LICENSE-Capsule-Plus.txt')
    shutil.copy(ROOT / 'NOTICE', dist / 'NOTICE.txt')
    shutil.copy(tree / 'LICENSES' / 'LGPL-2.1-only.txt', dist / 'LICENSE-Codec2-LGPL.txt')
    shutil.copy(tree / 'LICENSE', dist / 'LICENSE-base-firmware.txt')
    shutil.copy(ROOT / 'fonts' / 'OFL.txt', dist / 'LICENSE-Michroma-OFL.txt')
    # the Bubble look's Saira Semi Condensed Bold (src/core/ui/fonts/saira_bold.inc): the same license, its own notice
    ofl = (tree / 'LICENSES' / 'OFL-1.1.txt').read_text().split('\n', 1)[1]
    (dist / 'LICENSE-Saira-OFL.txt').write_text('Copyright 2018 The Saira Project Authors (https://github.com/Omnibus-Type/Saira)\n' + ofl)
    for f in sorted(dist.iterdir()):
        print('  %-44s %8d' % (f.name, f.stat().st_size))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--board', default='dm32', help='the radio (dm32: Baofeng DM-32UV)')
    ap.add_argument('--version', default='dev', help='the release number, e.g. 0.1 (default: dev, a test build)')
    ap.add_argument('--tree', type=Path, default=ROOT / 'build' / 'rf', help='dedicated build directory')
    ap.add_argument('--out', type=Path, default=ROOT / 'dist')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 2)
    ap.add_argument('--prepare-only', action='store_true', help='set up the source tree, build nothing')
    args = ap.parse_args()
    if not re.fullmatch(r'dev|[0-9]+\.[0-9]+(\.[0-9]+)?(-[a-z0-9]+)?', args.version):
        ap.error('--version: a release number like 0.1 or 0.1.2')
    tree = args.tree.resolve()
    prepare(tree, args.version, args.board)
    if args.prepare_only:
        return
    dist, sums = args.out.resolve(), []
    if args.board != 'dm32':
        run('bash', 'tools/install-arm-toolchain.sh', cwd=tree)	# the TYT radios' Arm compiler, pinned by the base
    for variant in (VARIANTS if args.board == 'dm32' else ('',)):
        extra = ['VARIANT=' + variant] if variant else []
        extra += BOARD_MAKE.get(args.board, [])
        run('make', '-j%d' % args.jobs, 'BOARD=' + args.board, *extra, 'all', 'stack-check', cwd=tree)
        package(tree, args.board, args.version, dist, variant, sums)
    finish(tree, dist, sums)


if __name__ == '__main__':
    main()
