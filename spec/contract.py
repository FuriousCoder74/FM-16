"""FM-16 v0.1. Order is the six-bit opcode."""
from pathlib import Path
import sys
# Global byte ranges. Executable segment IDs follow boot_banks order (hardware §11).
regions = {
    'PRAM': (0x000000, 262144),
    'DRAM': (0x100000, 262144),
    'VRAM': (0x200000, 1048576),
    'ARAM': (0x300000, 131072),
    'LUT': (0x320000, 65536),
    'ROM': (0xf00000, 32768),
}
boot_banks = ('PRAM','DRAM','VRAM','ARAM','LUT')
ops = {}
for fmt, names in [
    ('none','NOP'), ('rr','MOV'), ('imm','LDI'), ('mem','LD ST LDB STB LPM'),
    ('rr','ADD SUB'), ('math','MUL DIV MOD'), ('reg','NEG INC DEC'),
    ('rr','AND OR XOR'), ('reg','NOT'), ('rr','SHL SHR SAR CMP TEST'),
    ('rel','JMP JZ JNZ JC JNC JL JG JLE JGE CALL'), ('none','RET'),
    ('ptr','JMPR CALLR'), ('reg','PUSH POP'), ('trap','INT'),
    ('none','IRET DI EI HALT'), ('mask','WAIT'), ('reg','COREID'),
    ('mem','XCHG'), ('cas','CAS'), ('signal','SIGNAL'),
    ('reg','SEND RECV TRYSEND TRYRECV PIPESTAT'), ('mem','LPMB')]:
    for name in names.split():
        ops[name] = fmt
assert len(ops)==56
regs = {}
def block(base, fields):
    for i, name in enumerate(fields.split()):
        if name!='-':
            assert name not in regs and base+i*2 not in regs.values()
            regs[name]=base+i*2
block(0xf20000,'MODEL REV LOCK PROTECT FAULT0 FAULT1 RTC RTC_H')
block(0xf20010,'BOOT_PC PC_H BOOT_SP SP_H CORE_CTL CORE_STATUS')
for i in range(2):
    block(0xf20020+i*8,f'PENDING{i} MASK{i} ACK{i}')
    block(0xf20030+i*8,f'TIMER{i} PERIOD_H{i} TIMER_CTL{i} TIMER_STATUS{i}')
for i in range(4):
    for base,prefix,fields in [
        (0xf20100+i*32,f'D{i}_','SRC SRC_H DST DST_H LEN LEN_H CTRL STATUS LEFT LEFT_H ERR'),
        (0xf10000+i*256,f'L{i}_','ID MAKER VER CAPS STATUS CTRL CMD IN OUT SIZE IRQ MASK DMA'),
        (0xf20540+i*48,f'V{i}_','GATE FREQ_A FREQ_B MIX PAN START START_H END END_H LOOP LOOP_H RATE ATTACK RELEASE WAVES DECAY SUSTAIN FILTER DRIVE CRUSH FX FX_PARAMS FX_MIX FX_BASE')]:
        block(base,' '.join(prefix+k for k in fields.split()))
    block(0xf10040+i*256,' '.join(f'L{i}_FD_'+k for k in
        'TYPE SECTOR_BYTES CAP_LO CAP_HI LBA_LO LBA_HI COUNT FLAGS ERROR DONE GEN_LO GEN_HI OUT_FREE'.split()))
    block(0xf10020+i*256,f'L{i}_PEAK')
    block(0xf10022+i*256,' '.join(f'L{i}_'+k for k in
        'BYTES FLAGS ERROR WIDTH HEIGHT X Y SEQ DROPS BAUD FRAMING MAC0 MAC1 MAC2 ROW'.split()))
block(0xf20200,'MEDIA LBA SECTORS SECTORS_H TARGET TARGET_H DISK DISK_STATUS FIFO DISK_ERR CHANNEL MEDIA_GEN FIFO_STATUS')
block(0xf20300,'JOY JOY2 KEY KEYS KEY_INDEX KEY_DOWN MX MY BUTTONS DX DY KEY_OVERFLOW')
block(0xf20400,'MODE FRONT FRONT_H BACK BACK_H FLIP LINE SCAN VIDEO_ERR STRIDE RASTER RASTER_H RASTER_SLOTS')
block(0xf20420,'PAL COLOR SPRITES SPRITES_H SPRITE_COUNT TILES TILES_H TILE_COUNT')
block(0xf20440,'LIST LIST_H WORDS SUBMIT GPU')
block(0xf20460,'LUT_INDEX LUT_DATA TILE0_STRIDE TILE1_STRIDE TILE0_KEY TILE1_KEY')
block(0xf20480,'CURSOR CX CY HOT TOKEN CUR_INDEX CUR_DATA ICON_INDEX ICON_DATA ICON_X ICON_Y CUR_PAL CUR_COLOR ICON_PAL ICON_COLOR')
block(0xf20500,'MASTER SAMPLES SAMPLES_H SEQ SEQ_H PLAY SOUND_ERR OUTPUT_MODE X_INDEX X_DATA PROGRAM_ID PROGRAM_CMD SEQ_TEMPO SEQ_RESERVE SEQ_ACTIVE')
voice_controls = 'PW_A PW_B GAIN_A GAIN_B TUNE_A TUNE_B SYNTH FILTER_MODE F_ATTACK F_DECAY F_SUSTAIN F_RELEASE F_DEPTH LFO_WAVE LFO_TARGET LFO_RATE LFO_DEPTH FX_WORDS'.split()
# Index is the Prism opcode. Offsets and coefficients occupy two words, low first.
copy_fields = 'src32, source pitch'
prism_commands = [
    ('END', 2, 'header only'),
    ('FILL', 10, 'byte, unused, unused'),
    ('COPY', 10, copy_fields),
    ('COMBINE', 10, copy_fields),
    ('AND', 10, copy_fields),
    ('OR', 10, copy_fields),
    ('XOR', 10, copy_fields),
    ('TRANSPARENT', 10, copy_fields),
    ('MASKED', 13, copy_fields + ', mask32, mask pitch'),
    ('AFFINE', 24, copy_fields + ', source width, source height, six s16.16 coefficients, optional wrap word'),
    ('LINE', 12, 'byte, x0, y0, x1, y1'),
    ('TRIANGLE', 14, 'byte, x0, y0, x1, y1, x2, y2'),
    ('RECT', 12, 'byte, left, top, right exclusive, bottom exclusive'),
]
# Host metadata only. Keep generated debugger identities independent of line endings.
def contract_digest():
    import hashlib
    return hashlib.sha256(Path(__file__).read_text(encoding='utf-8').encode()).hexdigest()


if __name__=='__main__':
    names=', '.join(ops)
    mnemonics=', '.join('"'+name+'"' for name in ops)
    formats=', '.join(sorted(set(ops.values())))
    table=', '.join('Format::'+s for s in ops.values())
    ranges=', '.join('{'+hex(base)+', '+hex(base+size)+'}' for base,size in regions.values())
    mmio=',\n'.join(f'{k}=0x{v:x}' for k,v in regs.items())
    lengths = ', '.join(str(n) for _,n,_ in prism_commands)
    prism_names = ', '.join('"'+label+'"' for label,_,_ in prism_commands)
    controls = ", ".join("X_"+k for k in voice_controls)
    Path(sys.argv[1]).write_text(f'''#pragma once
#include <cstdint>
namespace fm {{
inline constexpr const char contractDigest[] = "{contract_digest()}";
inline constexpr const char *regionNames[] = {{ {', '.join('"'+name+'"' for name in regions)} }};
inline constexpr std::uint32_t memoryRegions[][2] = {{ {ranges} }};
enum Op {{ {names} }};
inline constexpr const char *mnemonics[]={{ {mnemonics} }};
enum class Format {{ {formats} }};
inline constexpr Format formats[]={{ {table} }};
inline constexpr const char *prismNames[] = {{ {prism_names} }};
inline constexpr unsigned prismWords[] = {{ {lengths} }};
enum VoiceControl : unsigned {{ {controls}, X_COUNT }};
enum Register : std::uint32_t {{ {mmio} }};
}}
''')
    doc='# FM-16 0.1 generated reference\n\nSee [decisions](Decisions.md) for operand rules and register semantics.\n\n|Hex|Instruction|Form|\n|---|---|---|\n'
    doc+=''.join(f'|{i:02X}|{n}|{f}|\n' for i,(n,f) in enumerate(ops.items()))
    doc+='\n|Address|Symbol|\n|---|---|\n'+''.join(f'|{v:06X}|{k}|\n' for k,v in sorted(regs.items(),key=lambda kv:kv[1]))
    doc+='\n|Region|Start|Bytes|Boot ID|\n|---|---|---|---|\n'
    for bank,(base,size) in regions.items():
        kind = boot_banks.index(bank) if bank in boot_banks else '—'
        doc+=f'|{bank}|{base:06X}|{size}|{kind}|\n'
    doc+='\n|X_INDEX low byte|Voice control|\n|---|---|\n'
    doc+=''.join(f'|{i}|X_{name}|\n' for i,name in enumerate(voice_controls))
    doc+='\nPrism commands begin with opcode and total word count. Except for END, follow with destination offset low/high, width in bytes, height and byte pitch. Coordinates are signed. AFFINE accepts 25 words with wrap.\n'
    doc+='\n|Opcode|Command|Words|Remaining fields|\n|---|---|---|---|\n'
    doc+=''.join(f'|{i}|{name}|{n}|{fields}|\n' for i,(name,n,fields) in enumerate(prism_commands))
    Path(sys.argv[2]).write_bytes(doc.encode('utf-8'))
