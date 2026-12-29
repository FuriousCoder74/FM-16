"""Build a version 1 assembly project and optionally boot it through FuryOS."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from boot import inspect_exe, pack
from disk import build_image, catalog, report, resource_name, SECTOR
from furyasm import assemble, regions, symbol_bytes
from furyld import link
from objects import Module, identifier
from validation import require, unique
from outputs import check_outputs, write_output


def string(value):
    require(isinstance(value,str) and value and '\0' not in value, 'expected nonempty string')
    return value


def project(manifest, inputs):
    inputs.add(manifest.resolve())
    config = json.loads(manifest.read_text(), object_pairs_hook=unique)
    require(type(config) is dict and type(config.get('version')) is int and config['version']==1,
            'expected a version 1 project')
    version = config.get('exe_version', 1)
    fields = set(config) - {'resources','test','version','exe_version'}
    require(fields in ({'source'},{'modules','entry'}), 'choose source or modules and entry')
    root = manifest.parent
    if 'source' in config:
        sections, symbols = assemble(root/string(config['source']), inputs)
        exe, symbol_map = pack(sections, version=version), symbol_bytes(symbols)
    else:
        modules = config['modules']
        require(type(modules) is list and modules and identifier(string(config['entry']).upper()),
                'expected ordered modules and entry symbol')
        with TemporaryDirectory() as tmp:
            paths = []
            for i, name in enumerate(modules):
                module = Module()
                sections, _ = assemble(root/string(name), inputs, module)
                path = Path(tmp)/f'{i}.fmo'
                path.write_bytes(module.serialize(sections))
                paths.append(path)
            exe, symbol_map = link(paths,config['entry'], version=version)
    resources = config.get('resources',[])
    require(type(resources) is list, 'expected an array of resources')
    sources = []
    for item in resources:
        require(type(item) is dict and set(item)-{'lba'} == {'name','path','kind'}
                and item['kind'] in ('asm','raw'), 'invalid resource specification')
        name = resource_name(string(item['name']))
        require('=' not in name, 'resource name cannot contain =')
        sources.append((f"{name}={root/string(item['path'])}",item['kind']=='raw'))
    disk = build_image(exe,sources,inputs)
    files = catalog(disk)
    for item in resources:
        entry = files[item['name'].upper()]
        if 'lba' in item:
            actual = entry.start//SECTOR
            require(type(item['lba']) is int and item['lba']==actual,
                    f"{entry.name}: expected LBA {item['lba']}, actual {actual}")
    test = config.get('test')
    if 'test' in config:
        require(type(test) is dict and set(test)=={'ticks','registers'} and type(test['ticks']) is int
                and 0 < test['ticks'] < 1<<64 and type(test['registers']) is dict
                and test['registers'], 'expected positive ticks and register checks')
        for key,value in test['registers'].items():
            require(key in {f'R{i}' for i in range(16)} and type(value) is int and 0<=value<=65535,
                    f'invalid register check: {key}')
    info = dict(executable=inspect_exe(exe), disk=report(files), sha256=hashlib.sha256(disk).hexdigest())
    return exe, symbol_map, disk, info, test


def boot_test(emulator, rom, image, test):
    result = subprocess.run([emulator,rom,str(test['ticks']),'--disk',image,'--require','pram'],
                            capture_output=True,text=True)
    require(result.returncode==0, result.stderr.strip() or 'emulator failed')
    rows = result.stdout.splitlines()
    require(len(rows)==3 and all(' fault 0 regs ' in row for row in rows[1:]),
            'guest fault or unexpected emulator output: '+result.stdout)
    values = [int(s,16) for s in rows[1].split(' regs ')[1].split()]
    require(len(values)==16, 'invalid register dump')
    for key, expected in test['registers'].items():
        actual = values[int(key[1:])]
        require(actual==expected, f'{key}: expected {expected:#x}, got {actual:#x}')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('command', choices=('build','test'))
    p.add_argument('manifest', type=Path)
    p.add_argument('-o','--output',required=True,type=Path,help='output folder')
    p.add_argument('--emulator',type=Path,default=Path('build/fm16'))
    p.add_argument('--rom',type=Path,default=Path('build/furyos.bin'))
    args = p.parse_args()
    try:
        inputs = {args.emulator.resolve(),args.rom.resolve()}
        exe, symbols, disk, info, test = project(args.manifest,inputs)
        dest = args.output
        outputs = [dest/name for name in ('BOOT.EXE','BOOT.map','disk.f32','report.json')]
        check_outputs(outputs,inputs)
        image, report_path = outputs[2:]
        if image.exists():
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            if digest != info['sha256']:
                previous = json.loads(report_path.read_text()) if report_path.exists() else {}
                require(type(previous) is dict and previous.get('sha256')==digest,
                        'disk changed outside the build, choose a new output folder')
        if args.command=='test':
            require(test, 'manifest needs a test section')
            with TemporaryDirectory() as tmp:
                candidate = Path(tmp)/'candidate.f32'
                candidate.write_bytes(disk)
                boot_test(args.emulator.resolve(),args.rom,candidate,test)
            info['passed'] = test
        dest.mkdir(parents=True,exist_ok=True)
        payloads = [exe,symbols,disk,(json.dumps(info,indent=2,sort_keys=True)+'\n').encode()]
        for path,data in zip(outputs,payloads):
            if not path.exists() or path.read_bytes()!=data:
                write_output(path,data,inputs)
        print(json.dumps(info,sort_keys=True))
    except (ValueError,OSError,RecursionError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
