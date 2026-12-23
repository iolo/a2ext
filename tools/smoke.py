#!/usr/bin/env python3
"""Software checks; optional ERC and clean firmware matrix. Never flashes hardware."""
import argparse
import json
import importlib.util
import os
import subprocess
import tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
os.environ["UBSAN_OPTIONS"]="halt_on_error=1"
p=argparse.ArgumentParser()
p.add_argument('--erc',action='store_true')
p.add_argument('--firmware-from',type=Path,help='Read dependency paths from an existing CMake build; build three fresh variants')
a=p.parse_args()
def run(args,log=None):
    if log:
        with log.open('w') as f:
            r=subprocess.run(list(map(str,args)),cwd=ROOT,stdout=f,stderr=subprocess.STDOUT)
        if r.returncode: raise RuntimeError(f'Command failed; see {log}')
    else: subprocess.run(list(map(str,args)),cwd=ROOT,check=True)
run(['python3','tools/pinout.py'])
with tempfile.TemporaryDirectory(prefix='a2ext-check-') as tmp:
    for name in ('capture','slot','shadow','shadow_load','shadow_block'):
        exe=Path(tmp)/name
        cmd=['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined,bounds','-Ifw/a2ext-lib/include','-Ifw/a2ext-lib',f'tests/test_{name}.c']
        if name.startswith('shadow'): cmd+=['fw/a2ext-lib/shadow.c','-pthread']
        run(cmd+['-o',exe]);run([exe])
    config = Path(tmp)/'vga_config'
    run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined,bounds',
         '-Ifw/a2ext-lib/include','-Ifw/a2ext-demo','-Ifw/a2ext-vga','-Ifw/a2ext-vga/rom',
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
         '-Ifw/a2ext-lib/include','-Ifw/a2ext-lib','-Ifw/a2ext-debug','tests/test_debug.c',
         'fw/a2ext-debug/monitor.c','fw/a2ext-debug/console.c','fw/a2ext-lib/shadow.c','-o',debug])
    run([debug])
    run(['python3','tests/test_debug.py',debug])
    mb = ROOT / 'fw/a2ext-mb/upstream'
    check = ['-DMB_CHECK=1']
    left = check + ['-DMB_SPEECH_LEFT_ONLY=1']
    compare = left + ['-DMB_COMPARE_PCM=1']
    reference = compare + ['-DMB_SPEECH_REFERENCE=1']
    for speech_flags in (['-DMB_SPEECH_LEFT_ONLY=1'], check, left, compare, reference, reference + ['-DMB_CLOCK_TEST=1'],
                         left + ['-DMB_PAD_TEST=1', '-DMB_RECOVER_SLOT=1']):
        run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined,bounds',
             '-Itests/host', *speech_flags, '-Ifw/a2ext-mb', '-Ifw/a2ext-lib/include', '-I'+str(mb/'include'), 'tests/test_mb_model.c',
             *sorted((mb/'src').glob('*.c')), '-lm', '-o', Path(tmp)/'mb'])
        run([Path(tmp)/'mb'])
run(['python3','tests/test_mb_pio.py'])
run(['python3','tests/test_response.py'])
run(['python3','-B','tests/test_rom_pio.py'])
run(['python3','tools/test_render.py'])
if a.erc: run(['python3','tools/check_schematics.py','a2ext-carrier','a2ext-vga','a2ext-dvi','a2ext-mb'])
if a.firmware_from:
    cache={}
    for line in (a.firmware_from/'CMakeCache.txt').read_text().splitlines():
        if '=' in line and ':' in line and not line.startswith(('#','//')):
            key,value=line.split('=',1);cache[key.split(':')[0]]=value
    deps=[f'-D{k}={cache[k]}' for k in ('PICO_SDK_PATH','PICO_TINYUSB_PATH','PICO_TOOLCHAIN_PATH','picotool_DIR') if k in cache]
    root=Path(tempfile.mkdtemp(prefix='verify-',dir=ROOT/'build'))
    print(f'Clean build logs/artifacts: {root}',flush=True)
    for name,opts in [('iie',[]),('iiplus',['-DA2EXT_APPLE_MODEL=IIPLUS']),('pattern',['-DA2EXT_VIDEO_TEST_PATTERN=ON'])]:
        dest=root/name
        run(['cmake','-S',ROOT,'-B',dest,'-DCMAKE_BUILD_TYPE=Release',*deps,*opts],root/f'{name}-configure.log')
        run(['cmake','--build',dest,'-j4'],root/f'{name}-build.log')
        rom = (dest/'firmware.rom').read_bytes()
        image = (dest/'a2ext-demo.bin').read_bytes()
        assert len(rom) == 4096 and rom in image
        for slot in range(1, 8):
            probe = slot * 256 + 0xa0
            assert rom[probe:probe+5] == bytes([0xa9, 0xc0+slot, 0x8d, 0xf8, 7])
            for i in range(8):
                start = probe + 5 + 9*i
                assert rom[start:start+9] == bytes([0x2c,0xff,0xcf,0xad,i,0xc8,0x20,0xda,0xfd])
            assert rom[probe+77] == 0x60
        targets = ['demo','debug','vga','dvi']
        if name != 'pattern':
            optional = ['vga-check']
            if (fonts/'iie_uk_enhanced.c').is_file():
                optional.append('dvi-rom')
            if (ROOT/'ref/AppleII-VGA/pico/textfont/textfont.c').is_file():
                optional.append('vga-rom')
            else:
                print('Skipping VGA setup ROM: ref/AppleII-VGA submodule missing')
            run(['cmake','--build',dest,'--target',*['a2ext-'+t for t in optional],'-j4'],
                root/f'{name}-optional.log')
            targets.extend(optional)
            for video in ('vga', 'dvi'):
                if f'{video}-rom' not in optional:
                    continue
                menu = dest/f'fw/a2ext-{video}/rom'/f'{video}-{name.upper()}.rom'
                data = menu.read_bytes()
                assert len(data) == 4096 and data in (dest/f'a2ext-{video}-rom.bin').read_bytes()
                assert all(data[slot*256+0xf0] == sum(data[0x800:0xe00]) % 256 for slot in range(1,8))
                if importlib.util.find_spec('py65'):
                    run(['python3','tests/test_vga_rom.py',menu] + (['--dvi'] if video == 'dvi' else []))
                else:
                    print(f'Skipping 6502 {video} menu execution: install py65 to enable')
        compiler=cache.get('PICO_TOOLCHAIN_PATH','')
        size=Path(compiler)/'bin/arm-none-eabi-size'
        run(['python3','tools/memory_report.py',dest,'--size-tool',size if size.exists() else 'arm-none-eabi-size'])
        for target in targets:
            for suffix in ('elf','uf2','elf.map'):
                assert (dest/f'a2ext-{target}.{suffix}').stat().st_size>0
        for suffix in ('elf','uf2','elf.map'):
            assert (dest/'fw/a2ext-mb'/f'a2ext-mb.{suffix}').stat().st_size > 0
        print(f'{name}: clean build and ELF/UF2/map checks passed',flush=True)
    (ROOT/'build/last-verification.json').write_text(json.dumps({'build_root':str(root),'variants':['iie','iiplus','pattern']},indent=2)+'\n')
run(['git','diff','--check'])
print('Software checks passed. See docs/VERIFICATION.md for separate hardware results.')
