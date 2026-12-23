#!/usr/bin/env python3
"""Build cod2map.exe (Call of Duty: World at War mod tools) from src with the Visual C++ 2005 (VC8) tool chain.

    python -I build/build.py --out <empty folder> --vc <VC8 SP1 VC folder> --vc-rtm <VC8 RTM VC folder>
                             --sdk <Platform SDK folder> --dxsdk <DirectX SDK folder> --dxsdk-lib <folder of d3dx9.lib>
                             [--identical]

The folders can also come from the environment (COD2MAP_VC, COD2MAP_VC_RTM, COD2MAP_SDK, COD2MAP_DXSDK,
COD2MAP_DXSDK_LIB).  Everything is described by build/cod2map.json: the compile units in
link order with their compiler and flags, the link flags and libraries, and the link-time stamp values of the original
image.  The tool-chain files are checked against their SHA-256 first.  The result is cod2map.exe as the linker and
mt.exe write it; its time stamps, CodeView GUID and age and its checksum differ from the original's by design.
--identical also writes cod2map_identical.exe with the original's COFF and debug-directory time stamps and CodeView GUID
and age (they cannot come from a new link) and the checksum computed again, and compares that file with the original.
The program that is built is never run.  Needs only the Python standard library.
"""
import argparse
import hashlib
import json
import os
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
HIDDEN = 0x08000000 if os.name == 'nt' else 0


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def fail(message):
    print('ERROR: ' + message, file=sys.stderr)
    sys.exit(1)


def verify(root, files, what):
    for name, expected in files.items():
        path = root / name
        if not path.is_file():
            fail('%s: missing %s' % (what, path))
        if sha256(path) != expected:
            fail('%s: %s is not the expected version' % (what, path))


def run(command, cwd, env, log):
    done = subprocess.run([str(c) for c in command], cwd=str(cwd), env=env, stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, creationflags=HIDDEN, timeout=1200)
    text = done.stdout.decode('mbcs' if os.name == 'nt' else 'utf-8', 'replace')
    log.write_text(' '.join(str(c) for c in command) + '\n' + text, encoding='utf-8')
    return done.returncode, text


def sections(img):
    pe = struct.unpack_from('<I', img, 0x3C)[0]
    n = struct.unpack_from('<H', img, pe + 6)[0]
    first = pe + 24 + struct.unpack_from('<H', img, pe + 20)[0]
    return [struct.unpack_from('<IIII', img, first + 40 * i + 8) for i in range(n)]


def pe_checksum(data):
    """The checksum Windows computes for an image whose CheckSum field is zero (the linker's value is over the
    unstamped image, so it is computed again after stamping)."""
    total = 0
    padded = data + b'\0' * (len(data) & 1)
    for (word,) in struct.iter_unpack('<H', padded):
        total += word
        total = (total & 0xFFFF) + (total >> 16)
    total = (total & 0xFFFF) + (total >> 16)
    return (total + len(data)) & 0xFFFFFFFF


def stamp(image, values):
    """Writes the original link time stamps and CodeView GUID/age into the image's own header fields."""
    data = bytearray(image)
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    data[pe + 8:pe + 12] = bytes.fromhex(values['coff_time_date_stamp'])
    secs = sections(data)

    def off(rva):
        for vsize, va, rsize, rptr in secs:
            if va <= rva < va + max(vsize, rsize):
                return rva - va + rptr
        return rva
    rva, size = struct.unpack_from('<II', data, pe + 24 + 96 + 6 * 8)
    stamps = values['debug_time_date_stamps']
    if size // 28 != len(stamps):
        fail('the image has %d debug directory entries, the original %d' % (size // 28, len(stamps)))
    for i, raw in enumerate(stamps):
        e = off(rva) + 28 * i
        data[e + 4:e + 8] = bytes.fromhex(raw)
        if struct.unpack_from('<I', data, e + 12)[0] == 2:
            p = struct.unpack_from('<I', data, e + 24)[0]
            if data[p:p + 4] != b'RSDS':
                fail('no CodeView RSDS record in the image')
            data[p + 4:p + 24] = bytes.fromhex(values['codeview_guid_age'])
    at = pe + 24 + 64
    data[at:at + 4] = b'\0\0\0\0'
    data[at:at + 4] = struct.pack('<I', pe_checksum(bytes(data)))
    return bytes(data)


def main():
    env_or = lambda name, default: os.environ.get(name, default)
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', type=Path, required=True, help='output folder; must be empty or not exist')
    ap.add_argument('--vc', type=Path, default=env_or('COD2MAP_VC', 'C:/Program Files/Microsoft Visual Studio 8/VC'),
                    help='VC folder of Visual C++ 2005 SP1 (bin, include, lib)')
    ap.add_argument('--vc-rtm', type=Path, default=env_or('COD2MAP_VC_RTM', ''),
                    help='VC folder of Visual C++ 2005 RTM (compiles the qhull units)')
    ap.add_argument('--sdk', type=Path, default=env_or('COD2MAP_SDK', 'C:/Program Files/Microsoft Platform SDK'),
                    help='Windows Platform SDK 2003 R2 folder (Include, Lib, Bin/mt.exe)')
    ap.add_argument('--dxsdk', type=Path, default=env_or('COD2MAP_DXSDK', 'C:/Program Files/Microsoft DirectX SDK (August 2007)'),
                    help='DirectX SDK folder whose Include has d3dx9.h')
    ap.add_argument('--dxsdk-lib', type=Path, default=env_or('COD2MAP_DXSDK_LIB', ''),
                    help='folder that holds the d3dx9.lib of the DirectX SDK (March 2008)')
    ap.add_argument('--no-verify', action='store_true', help='skip the check of the tool-chain files')
    ap.add_argument('--jobs', type=int, default=3, help='parallel compiles (default 3)')
    ap.add_argument('--force-unresolved', action='store_true',
                    help='link with /FORCE:UNRESOLVED (measuring an incomplete source tree only)')
    ap.add_argument('--identical', action='store_true',
                    help="also write cod2map_identical.exe with the original's link-time stamps and compare it")
    args = ap.parse_args()

    manifest = json.loads((HERE / 'cod2map.json').read_text(encoding='utf-8'))
    if not str(args.vc_rtm) or str(args.vc_rtm) == '.':
        fail('--vc-rtm (or COD2MAP_VC_RTM) is required')
    if not str(args.dxsdk_lib) or str(args.dxsdk_lib) == '.':
        fail('--dxsdk-lib (or COD2MAP_DXSDK_LIB) is required')
    vc, vc_rtm, sdk, dxsdk, dxlib = (p.resolve() for p in (args.vc, args.vc_rtm, args.sdk, args.dxsdk, args.dxsdk_lib))
    ide = vc.parent / 'Common7/IDE'
    if not args.no_verify:
        tc = manifest['toolchain']
        verify(vc, tc['vc'], 'Visual C++ 2005 SP1')
        verify(vc_rtm, tc['vc_rtm'], 'Visual C++ 2005 RTM')
        verify(ide, tc['ide'], 'Visual C++ IDE')
        verify(sdk, tc['sdk'], 'Platform SDK')
        verify(dxsdk / 'Include', tc['dxsdk_include'], 'DirectX SDK headers')
        verify(dxlib, tc['dxsdk_lib'], 'DirectX SDK library')

    out = args.out.resolve()
    if out.exists() and any(out.iterdir()):
        fail('%s is not empty' % out)
    obj, work = out / 'obj', out / 'work'
    for folder in (obj, work):
        folder.mkdir(parents=True, exist_ok=True)
    src = ROOT / 'src'
    values = {'src': str(src)}
    compilers = {'sp1': vc, 'rtm': vc_rtm}

    def environment(compiler, folder):
        e = {k: v for k, v in os.environ.items() if k.upper() not in ('INCLUDE', 'LIB', 'CL', '_CL_', 'LINK', '_LINK_')}
        e['INCLUDE'] = os.pathsep.join([str(compiler / 'include'), str(sdk / 'Include'), str(dxsdk / 'Include')])
        e['LIB'] = os.pathsep.join([str(vc / 'lib'), str(sdk / 'Lib')])
        e['PATH'] = os.pathsep.join([str(compiler / 'bin'), str(ide), e.get('PATH', '')])
        e['TMP'] = e['TEMP'] = str(folder)
        return e

    units = manifest['units']
    started = time.monotonic()

    def compile_unit(unit):
        folder = work / unit['obj']
        folder.mkdir(parents=True, exist_ok=True)
        compiler = compilers[unit['compiler']]
        command = [compiler / 'bin/cl.exe', *unit['flags']]
        command += ['/I' + i.replace('{src}', values['src']).replace('/', '\\') for i in unit['include']]
        command += ['/Fo' + str(obj / (unit['obj'] + '.obj')), '/Fd' + str(folder / 'compiler.pdb'),
                    unit['file'].replace('{src}', values['src'])]
        rc, text = run(command, src / unit['cwd'], environment(compiler, folder), folder / 'compile.log')
        return unit, rc, text

    with ThreadPoolExecutor(max(1, args.jobs)) as pool:
        results = list(pool.map(compile_unit, units))
    failed = [(u, text) for u, rc, text in results if rc]
    for u, text in failed:
        print('compile failed: %s\n%s' % (u['source'], text[-2000:]), file=sys.stderr)
    if failed:
        fail('%d of %d units did not compile' % (len(failed), len(units)))
    print('compiled %d units' % len(units), flush=True)

    link_env = environment(vc, work)
    # units marked with a "library" go into that static library (qhull.lib), which is searched at its place in the
    # library list like the original's
    libraries = []
    for lib in manifest['link']['libraries']:
        members = [u for u in units if u.get('library') == lib]
        if members:
            path = obj / lib
            rc, text = run([vc / 'bin/lib.exe', '/NOLOGO', '/OUT:' + str(path)] +
                           [str(obj / (u['obj'] + '.obj')) for u in members], out, link_env, out / ('%s.log' % lib))
            if rc:
                fail('lib failed for %s, see %s\n%s' % (lib, out / ('%s.log' % lib), text[-3000:]))
            lib = str(path)
        libraries.append(lib.replace('{dxsdk_lib}', str(dxlib)))

    image = out / 'cod2map_unstamped.exe'
    response = list(manifest['link']['flags'])
    if args.force_unresolved:
        response.append('/FORCE:UNRESOLVED')
    response += ['/OUT:' + str(image), '/PDB:' + str(out / 'cod2map.pdb'), '/MAP:' + str(out / 'cod2map.map')]
    response += [str(obj / (u['obj'] + '.obj')) for u in units if not u.get('library')]
    response += libraries
    rsp = out / 'link.rsp'
    rsp.write_text('\n'.join('"%s"' % r if ' ' in r else r for r in response) + '\n', encoding='ascii')
    rc, text = run([vc / 'bin/link.exe', '@' + str(rsp)], out, link_env, out / 'link.log')
    if rc and not (args.force_unresolved and image.exists()):
        fail('link failed, see %s\n%s' % (out / 'link.log', text[-3000:]))
    rc, text = run([sdk / 'Bin/mt.exe', '-nologo', '-manifest', ROOT / manifest['link']['manifest'],
                    '-outputresource:%s;1' % image], out, link_env, out / 'manifest.log')
    if rc:
        fail('mt failed, see %s\n%s' % (out / 'manifest.log', text[-3000:]))

    final = out / 'cod2map.exe'
    final.write_bytes(image.read_bytes())
    print('%s  %s  (%.0f s)' % (sha256(final), final, time.monotonic() - started))
    if not args.identical:
        print('built; run with --identical to write the original link-time stamps and compare with the original')
        return 0
    stamped = out / 'cod2map_identical.exe'
    stamped.write_bytes(stamp(image.read_bytes(), manifest['stamp']))
    digest = sha256(stamped)
    print('%s  %s' % (digest, stamped))
    if digest == manifest['original_sha256']:
        print('IDENTICAL to the original image')
        return 0
    print('DIFFERENT from the original image (expected %s)' % manifest['original_sha256'])
    return 1


if __name__ == '__main__':
    sys.exit(main())
