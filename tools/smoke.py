#!/usr/bin/env python3
"""Software checks; optional ERC and clean firmware matrix. Never flashes hardware."""
import argparse
import importlib.util
import os
import subprocess
import shutil
import tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
os.environ["UBSAN_OPTIONS"]="halt_on_error=1"
p=argparse.ArgumentParser()
p.add_argument('--erc',action='store_true')
p.add_argument('--firmware-from',type=Path,help='Read dependency paths from an existing CMake build; build both Apple models')
a=p.parse_args()
cache = {}
if a.firmware_from:
    for line in (a.firmware_from/'CMakeCache.txt').read_text().splitlines():
        if '=' in line and ':' in line and not line.startswith(('#','//')):
            key,value=line.split('=',1)
            cache[key.split(':')[0]]=value
ssc_rom = cache.get('A2EXT_SSC_ROM')
def run(args,log=None):
    if log:
        with log.open('w') as f:
            r=subprocess.run(list(map(str,args)),cwd=ROOT,stdout=f,stderr=subprocess.STDOUT)
        if r.returncode: raise RuntimeError(f'Command failed; see {log}')
    else: subprocess.run(list(map(str,args)),cwd=ROOT,check=True)
run(['python3','tools/pinout.py'])
with tempfile.TemporaryDirectory(prefix='a2ext-check-') as tmp:
    for flags in ([], ['-DA2EXT_JP2=1']):
        run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', *flags, '-Ifw/a2ext-lib',
             'tests/test_jp2.c', '-o', Path(tmp)/'jp2'])
        run([Path(tmp)/'jp2'])
    for name in ('clock', 'diag'):
        exe = Path(tmp)/name
        run(['cc','-std=c11','-Wall','-Wextra','-Werror','-Itests/host','-Ifw/a2ext-lib/include',
             f'tests/test_{name}.c','-o',exe])
        run([exe])
    for name in ('host_clock','capture','slot','shadow','shadow_load','shadow_video'):
        exe=Path(tmp)/name
        cmd=['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined,bounds','-Ifw/a2ext-lib/include','-Ifw/a2ext-lib',f'tests/test_{name}.c']
        if name.startswith('shadow'): cmd+=['fw/a2ext-lib/shadow.c','-pthread']
        run(cmd+['-o',exe]);run([exe])
    config = Path(tmp)/'vga_config'
    run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined,bounds',
         '-Ifw/a2ext-lib/include','-Ifw/a2ext-diag','-Ifw/a2ext-vga','-Ifw/a2ext-vga/rom',
         '-Itests/host','tests/test_vga_config.c','fw/a2ext-lib/shadow.c','fw/a2ext-vga/buffers.c','fw/a2ext-vga/colors.c',
         'fw/a2ext-vga/textfont/iiplus_us.c','fw/a2ext-vga/textfont/iie_us_enhanced.c','-o',config])
    run([config])
    fonts = ROOT/'ref/A2DVI-Firmware/firmware/fonts'
    if (fonts/'iie_uk_enhanced.c').is_file():
        for model in ('IIE','IIPLUS'):
            run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined,bounds',
                 '-DDVI_ROM=1',f'-DAPPLE_MODEL_{model}=1','-Itests/host','-Ifw/a2ext-lib/include',
                 '-Ifw/a2ext-dvi','tests/test_dvi_config.c','fw/a2ext-dvi/applebus/buffers.c',
                 'fw/a2ext-dvi/dvi/tmds_lores.c','fw/a2ext-dvi/dvi/tmds_dhgr.c',
                 *sorted(fonts.glob(model.lower()+'_*.c')),fonts/'clone_pravetz_cyrillic.c','-o',config])
            run([config])
    debug = Path(tmp)/'debug'
    run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined,bounds',
         '-Ifw/a2ext-lib/include','-Ifw/a2ext-lib','-Ifw/a2ext-diag','tests/test_debug.c',
         'fw/a2ext-diag/monitor.c','fw/a2ext-diag/console.c','fw/a2ext-lib/shadow.c','-o',debug])
    run([debug])
    run(['python3','tests/test_debug.py',debug])
    for test in ('ssc', 'ssc_usb'):
        run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined,bounds',
             '-Ifw/a2ext-ssc', '-Ifw/a2ext-diag', '-Ifw/a2ext-lib/include', '-Ifw/a2ext-lib', '-Itests/host', f'tests/test_{test}.c', '-o', Path(tmp)/test])
        run([Path(tmp)/test])
    if shutil.which('ca65') and shutil.which('ld65') and importlib.util.find_spec('py65'):
        obj, binary, bridge = (Path(tmp)/f'checkout.{ext}' for ext in ('o', 'bin', 'so'))
        run(['ca65', 'fw/a2ext-ssc/checkout.s', '-o', obj])
        run(['ld65', '-t', 'none', '-S', '0x0c00', obj, '-o', binary])
        run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC', '-shared',
             '-Ifw/a2ext-ssc', '-Ifw/a2ext-diag', '-Ifw/a2ext-lib/include', 'tests/ssc_bridge.c', '-o', bridge])
        run(['python3', '-B', 'tests/test_ssc_checkout.py', binary, bridge] + ([ssc_rom] if ssc_rom else []))
    else:
        print('Skipping SSC checkout execution (requires ca65, ld65 and py65)')
    mb = ROOT / 'fw/a2ext-mb/upstream'
    run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined,bounds',
         '-Itests/host', '-Ifw/a2ext-mb', '-Ifw/a2ext-lib/include', '-I'+str(mb/'include'),
         'tests/test_mb_model.c', *sorted((mb/'src').glob('*.c')), '-lm', '-o', Path(tmp)/'mb'])
    run([Path(tmp)/'mb'])
run(['python3','tests/test_mb_pio.py'])
run(['python3','tests/test_response.py'])
run(['python3','-B','tests/test_rom_pio.py'])
run(['python3','tools/test_render.py'])
if a.erc: run(['python3','tools/check_schematics.py','a2ext-carrier','a2ext-vga','a2ext-dvi','a2ext-mb','a2ext-ssc'])
if a.firmware_from:
    deps=[f'-D{k}={cache[k]}' for k in ('PICO_SDK_PATH','PICO_TINYUSB_PATH','PICO_TOOLCHAIN_PATH','picotool_DIR') if k in cache]
    logs=ROOT/'build/verification'
    logs.mkdir(parents=True, exist_ok=True)
    print(f'Clean build logs: {logs}',flush=True)
    diag_uf2 = None
    for model in ('IIE', 'IIPLUS'):
        name=model.lower()
        with tempfile.TemporaryDirectory(prefix='a2ext-firmware-') as tmp:
            dest=Path(tmp)
            # Keep the default matrix; check both SSC variants separately below.
            run(['cmake','-S',ROOT,'-B',dest,'-DCMAKE_BUILD_TYPE=Release',*deps,f'-DA2EXT_APPLE_MODEL={model}'],logs/f'{name}-configure.log')
            run(['cmake','--build',dest,'-j4'],logs/f'{name}-build.log')
            universal = (dest/'a2ext-diag.uf2').read_bytes()
            if diag_uf2 is not None:
                assert universal == diag_uf2, 'Diagnostic UF2 depends on video model'
            diag_uf2 = universal
            rom = (dest/'firmware.rom').read_bytes()
            image = (dest/'a2ext-diag.bin').read_bytes()
            assert len(rom) == 4096 and rom in image
            for credit in (b'Copyright (c) 2026 Dongsu Jang', b'Copyright (c) 2022 Oliver Schmidt'):
                assert credit.upper() in rom and credit in image
            if importlib.util.find_spec('py65'):
                run(['python3','tests/test_demo_rom.py',dest/'firmware.rom'])
            for slot in range(1, 8):
                probe = slot * 256 + 0xa0
                assert rom[probe:probe+5] == bytes([0xa9, 0xc0+slot, 0x8d, 0xf8, 7])
                for i in range(8):
                    start = probe + 5 + 9*i
                    assert rom[start:start+9] == bytes([0x2c,0xff,0xcf,0xad,i,0xc8,0x20,0xda,0xfd])
                assert rom[probe+77] == 0x60
            targets = ['diag','mb']
            for video, font in [('vga', ROOT/'ref/AppleII-VGA/pico/textfont/textfont.c'),
                                ('dvi', fonts/'iie_uk_enhanced.c')]:
                if not font.is_file():
                    print(f'Skipping {video} ROM: missing {font}')
                    continue
                targets.append(f'{video}-rom')
                menu = dest/f'fw/a2ext-{video}/rom'/f'{video}-{model}.rom'
                data = menu.read_bytes()
                assert len(data) == 4096 and data in (dest/f'a2ext-{video}-rom.bin').read_bytes()
                assert all(data[slot*256+0xf0] == sum(data[0x800:0xe00]) % 256 for slot in range(1,8))
                if importlib.util.find_spec('py65'):
                    run(['python3','tests/test_vga_rom.py',menu] + (['--dvi'] if video == 'dvi' else []))
                else:
                    print(f'Skipping 6502 {video} menu execution: install py65 to enable')
            run(['python3', 'tests/test_usb_descriptors.py', *sorted(dest.glob('a2ext-*.bin'))])
            expected = {dest/f'a2ext-{target}.uf2' for target in targets}
            assert set(dest.rglob('*.uf2')) == expected, 'Unexpected or missing firmware images'
            compiler=cache.get('PICO_TOOLCHAIN_PATH','')
            size=Path(compiler)/'bin/arm-none-eabi-size'
            run(['python3','tools/memory_report.py',dest,'--size-tool',size if size.exists() else 'arm-none-eabi-size'])
            for target in targets:
                for suffix in ('elf','elf.map','bin','hex','dis','uf2'):
                    assert (dest/f'a2ext-{target}.{suffix}').stat().st_size>0
            if ssc_rom and model == 'IIE':
                images = []
                for loop in ('OFF', 'ON'):
                    run(['cmake', '-S', ROOT, '-B', dest, f'-DA2EXT_SSC_ROM={ssc_rom}',
                         f'-DA2EXT_SSC_LOOPBACK={loop}'], logs/f'ssc-{loop}-configure.log')
                    run(['cmake', '--build', dest, '--target', 'a2ext-ssc', '-j4'], logs/f'ssc-{loop}-build.log')
                    assert Path(ssc_rom).read_bytes() in (dest/'a2ext-ssc.bin').read_bytes()
                    assert (dest/'ssc-checkout.bin').stat().st_size < 1024
                    run(['python3', 'tests/test_usb_descriptors.py', dest/'a2ext-ssc.bin'])
                    images.append((dest/'a2ext-ssc.uf2').read_bytes())
                assert all(images) and images[0] != images[1]
                print('SSC: verified embedded ROM and distinct data/loopback images')
            print(f'{name}: clean build and ELF/UF2/map checks passed',flush=True)
run(['git','diff','--check'])
print('Software checks passed. See docs/VERIFICATION.md for separate hardware results.')
