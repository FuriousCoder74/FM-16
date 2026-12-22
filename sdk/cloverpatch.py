"""Build or inspect one raw Clover voice table, excluding the GATE trigger."""
import argparse
import json
from pathlib import Path
from struct import pack, unpack
from furyasm import regs, regions
from contract import voice_controls
from outputs import write_output
from validation import unique

FIELDS = [name[3:] for name,addr in sorted(regs.items(),key=lambda x:x[1])
          if regs['V0_FREQ_A'] <= addr <= regs['V0_CRUSH']]
EXTRA = ['FX','FX_PARAMS','FX_MIX','FX_BASE']


INDEXED = ['X_'+name for name in voice_controls]
DEFAULT = dict(zip(INDEXED,[128,128,255,255,4096,4096,0,0,0,0,2047,0,0,0,0,0,0,0]))
LIMITS = [(1,255),(1,255),(0,255),(0,255),(2048,8192),(2048,8192),(0,7),(0,7),
          (0,4410),(0,11025),(0,2047),(0,11025),(-255,255),(0,3),(0,4),(0,2000),(0,255),(0,65535)]
assert len(DEFAULT)==len(INDEXED)==len(LIMITS)


def extension(settings):
    return pack('<18H',*(settings.get(k,DEFAULT[k]) & 65535 for k in INDEXED))


def table(version):
    return FIELDS + (EXTRA if version>=2 else []) + (INDEXED if version==3 else [])


def validate(settings, version=1):
    if type(settings) is not dict or set(settings)-set(table(version)):
        raise ValueError('expected a register object with known voice fields')
    limits = dict(MIX=255, PAN=255, SUSTAIN=2047, FILTER=255 if version==1 else 65535, DRIVE=255)
    for key,value in settings.items():
        lo,hi = LIMITS[INDEXED.index(key)] if key in INDEXED else (0,limits.get(key,65535))
        if type(value) is not int or not lo <= value <= hi:
            raise ValueError(f'invalid {key} value')
    fx = settings.get('FX',0)
    if (fx & 255) > 4 or fx >> 8 not in (0,1,3):
        raise ValueError('invalid effect or sequencer mode')
    size=settings.get('X_FX_WORDS') or 4096
    if 1 <= (fx & 255) <= 3 and (size < (0,16,4096,1216)[fx&255] or settings.get('FX_BASE',0)+size>65536):
        raise ValueError('effect workspace exceeds ARAM')
    waves = settings.get('WAVES',0)
    if waves>>4 > 4 or (waves&15)>4:
        raise ValueError('WAVES requires two oscillator codes from 0 to 4')
    if settings.get('CRUSH',0)&255 > 11:
        raise ValueError('CRUSH low byte must be 0..11')
    start,end,loop = (settings.get(k,0)+(settings.get(k+'_H',0)<<16)
                      for k in ('START','END','LOOP'))
    if (start or end or loop) and not (start < end <= regions['ARAM'][1] and loop < end):
        raise ValueError('invalid PCM offsets')


def encode(source):
    obj = json.loads(source,object_pairs_hook=unique)
    if (type(obj) is not dict or set(obj) != {'version','registers'} or
            type(obj['version']) is not int or obj['version'] not in (1,2,3)):
        raise ValueError('expected patch version 1, 2 or 3 and registers')
    settings = obj['registers']
    validate(settings,obj['version'])
    fields = table(obj['version'])
    return pack(f'<{len(fields)}H',*(settings.get(key,DEFAULT.get(key,0)) & 65535 for key in fields))


def decode(raw):
    if len(raw) not in (38,46,82):
        raise ValueError('expected 38, 46 or 82 bytes')
    version = {38:1,46:2,82:3}[len(raw)]
    settings = dict(zip(table(version),unpack(f'<{len(raw)//2}H',raw)))
    if settings.get('X_F_DEPTH',0)>=32768:
        settings['X_F_DEPTH']-=65536
    validate(settings,version)
    return dict(version=version,registers=settings)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    mode = p.add_mutually_exclusive_group(required=True)
    mode.add_argument('--inspect',action='store_true')
    mode.add_argument('-o','--output',type=Path)
    args = p.parse_args()
    try:
        if args.inspect:
            print(json.dumps(decode(args.source.read_bytes()),sort_keys=True))
        else:
            write_output(args.output,encode(args.source.read_text()),{args.source.resolve()})
    except (ValueError,OSError,RecursionError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
