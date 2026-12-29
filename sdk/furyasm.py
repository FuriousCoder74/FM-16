#!/usr/bin/env python3
"""FuryASM flat section assembler and disassembler."""
import argparse, ast, operator, re, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'spec'))
from contract import ops, regs, regions, boot_banks
from outputs import check_outputs, write_output
binary={ast.Add:operator.add,ast.Sub:operator.sub,ast.Mult:operator.mul,ast.BitAnd:operator.and_,
        ast.BitOr:operator.or_,ast.LShift:operator.lshift,ast.RShift:operator.rshift,ast.FloorDiv:operator.floordiv}

def evaluate(expr,symbols):
    def visit(n):
        if isinstance(n,ast.Constant) and type(n.value)==int:return n.value
        if isinstance(n,ast.Name):
            if n.id not in symbols:raise ValueError(f'undefined symbol {n.id}')
            return symbols[n.id]
        if isinstance(n,ast.UnaryOp) and isinstance(n.op,ast.USub):return -visit(n.operand)
        if isinstance(n,ast.BinOp) and type(n.op) in binary:
            a,b=visit(n.left),visit(n.right)
            if isinstance(n.op,(ast.LShift,ast.RShift)) and not 0<=b<=63:raise ValueError(expr)
            return binary[type(n.op)](a,b)
        raise ValueError(expr)
    return visit(ast.parse(expr,mode='eval').body)

def check(test, message='invalid operand, alignment or range'):
    if not test:raise ValueError(message)

def encode(name,args,pc,value):
    signed=name.endswith('.S')
    name=name.removesuffix('.S')
    if name not in ops:raise ValueError(f'unknown instruction {name}')
    f=ops[name]
    check(not pc%2, f'instruction at odd address {pc:#x}')
    check(not signed or f=='math', f'{name} does not support .S')
    layout=dict(none='',rr='ab',math='ab',reg='a',imm='aw',mem='ap',cas='apc',rel='j',
                ptr='p',signal='sw',mask='w',trap='t')[f]
    m=int(signed)
    if f=='mem' and len(args)==3:layout+='d';m=1
    if len(args)!=len(layout):raise ValueError(f'{name} expects {len(layout)} operands')
    word=list(ops).index(name)<<10|m
    ext=[]
    for kind,arg in zip(layout,args):
        if kind in 'abpc':
            if kind=='p':
                check(arg.startswith('[') and arg.endswith(']'))
                arg=arg[1:-1]
            check(re.fullmatch(r'R[0-9]+',arg), f'expected a register, got {arg}')
            r=int(arg[1:])
            check(r<16, 'register must be R0..R15')
            check(kind!='p' or r%2==0, 'address pair requires an even register')
            if kind=='c':ext.append(r)
            else:word|=r<<(6 if kind=='a' else 2)
        else:
            n=value(arg)
            if kind=='s':check(n in (0,1));word|=n<<2;continue
            if kind=='j':
                check(n%2==0 and any(base<=n<base+size for base,size in
                      (regions['ROM'],regions['PRAM'])), 'branch requires an even PRAM or ROM address')
                n=(n-pc-4)//2
                check(-32768<=n<32768, f'branch displacement {n} words exceeds signed 16 bits')
            if kind=='t':check(0<=n<240, 'INT vector must be 0..239')
            check(-32768<=n<(32768 if kind in 'jd' else 65536), f'operand {n} outside 16-bit range')
            ext.append(n&65535)
    return [word]+ext

def lines(path,parents=(),inputs=None,debug=None):
    path=path.resolve()
    check(path not in parents, f'recursive include {path}')
    if inputs is not None:inputs.add(path)
    text = path.read_text()
    if debug is not None:
        debug.source(path, text)
    for i,line in enumerate(text.splitlines(),1):
        line=re.split(r';(?=(?:[^"]*"[^"]*")*[^"]*$)',line)[0].strip()
        if line and line.split(None,1)[0].lower() in ('.include','.incbin'):
            try:
                op,tail=line.split(None,1)
                child=(path.parent/ast.literal_eval(tail)).resolve()
                if op.lower()=='.include':
                    yield from lines(child,parents+(path,),inputs,debug)
                else:
                    if inputs is not None:inputs.add(child)
                    with child.open('rb') as stream:
                        payload=stream.read(max(size for _,size in regions.values())+1)
                    if not payload:raise ValueError('empty binary include')
                    yield f'{path}:{i}',payload
            except (ValueError,TypeError,SyntaxError,OSError) as error:
                raise ValueError(f'{path}:{i}: {line}: {error}') from error
        elif line:yield f'{path}:{i}',line

def pack_rows(source):
    """Pack literal eight-byte rows as byte offsets followed by a shared row table."""
    source=iter(source)
    for where,line in source:
        if not isinstance(line,str) or line.split(None,1)[0].lower()!='.packrows':
            yield where,line
            continue
        try:
            count=int(line.split(None,1)[1])
            check(1<=count<=65536)
            location,label=next(source)
            check(isinstance(label,str) and label.endswith(':'))
            yield location,label
            raw=bytearray()
            while len(raw)<8*count:
                _,words=next(source)
                check(isinstance(words,str) and words.lower().startswith('.word '))
                for word in words.split(None,1)[1].split(','):
                    raw.extend(int(word,0).to_bytes(2,'little'))
            check(len(raw)==8*count)
            rows=[bytes(raw[i:i+8]) for i in range(0,len(raw),8)]
            offsets={r:8*i for i,r in enumerate(dict.fromkeys(rows))}
            check(len(offsets)<=32,'at most 32 distinct rows')
            yield where,bytes(offsets[r] for r in rows)+b''.join(offsets)
        except (IndexError,StopIteration,ValueError,OverflowError) as error:
            raise ValueError(f'{where}: invalid .packrows data: {error}') from error

def assemble(path,inputs=None,module=None,debug=None,*,padding=None):
    src=list(pack_rows(lines(path,inputs=inputs,debug=debug)))
    symbols=regs.copy()
    for resolve in (False,True):
        section='PRAM'
        data={k:bytearray() for k in regions}
        for where,line in src:
            try:
                base,limit=regions[section]
                buf=data[section]
                pc=base+len(buf)
                mapping = resolve and debug is not None
                if mapping:
                    debug.location(where, section, pc)
                if isinstance(line,bytes):
                    if len(buf)+len(line)>limit:raise ValueError(f'binary exceeds {section}')
                    buf.extend(line)
                    if mapping:debug.emit(len(line), False)
                    continue
                def val(x):
                    if module is not None and resolve:
                        return module.operand(op, x, section, len(buf), symbols)
                    return evaluate(x,symbols)
                def define(k,n):
                    check(k.isidentifier())
                    if not resolve:check(k not in symbols);symbols[k]=n
                    else:check(symbols[k]==n)
                match=re.match(r'^(\w+):',line)
                if match:
                    name=match[1].upper()
                    if module is None:
                        define(name,pc)
                        if mapping:debug.label(name)
                    elif not resolve:
                        module.label(name,section,len(buf),symbols)
                    line=line[match.end():].strip()
                    if not line:continue
                parts=line.split(None,1)
                op=parts[0].upper()
                tail=parts[1] if len(parts)>1 else ''
                args=[x.strip().upper() for x in tail.split(',')] if tail else []
                if module is not None:
                    if op in ('.EXTERN','.GLOBAL'):
                        if not resolve:module.declare(op,args,symbols)
                        continue
                    if op=='.ORG':raise ValueError('.org requires flat assembly')
                    if op=='.EQU' and not resolve and args and module.has_name(args[0]):
                        raise ValueError('duplicate symbol')
                    if not op.startswith('.') and section!='PRAM':
                        raise ValueError('object instructions require PRAM')
                if op=='.SECTION':
                    section=tail.upper();check(section in regions);continue
                if op in ('.ORG','.EQU'):check(len(args)==(2 if op=='.EQU' else 1))
                if op in ('.BYTE','.WORD'):check(bool(args))
                if op=='.ORG':
                    size=val(args[0])-pc
                    if resolve and padding is not None and size > 0:
                        padding.append((section,pc,size))
                    check(0<=size<=limit-len(buf), f'.org must advance within {section}');buf.extend(bytes(size))
                elif op=='.EQU':
                    define(args[0],val(args[1]))
                    if mapping:debug.constant(args[0],symbols[args[0]])
                elif op=='.STRING':buf.extend(ast.literal_eval(tail).encode('ascii'))
                elif op=='.BYTE':buf.extend(val(x) if resolve else 0 for x in args)
                else:
                    v=val if resolve else lambda x:pc if ops.get(op)=='rel' else 0
                    if op=='.WORD':
                        for x in args:
                            w=v(x)
                            check(-32768<=w<=65535)
                            buf.extend((w&65535).to_bytes(2,'little'))
                        check(len(buf)<=limit, f'{section} exceeds {limit} bytes')
                        if mapping:debug.emit(len(buf)+base-pc, False)
                        continue
                    words=encode(op,args,pc,v)
                    for w in words:
                        check(-32768<=w<=65535)
                        buf.extend((w&65535).to_bytes(2,'little'))
                check(len(buf)<=limit, f'{section} exceeds {limit} bytes')
                if mapping:debug.emit(len(buf)+base-pc, not op.startswith('.'))
            except Exception as e:
                context='.incbin' if isinstance(line,bytes) else line
                raise ValueError(f'{where}: {context}: {e}') from e
    return {k:b for k,b in data.items() if b},symbols

def decode(word,ext,pc):
    check(0<=word<=65535 and 0<=ext<=65535 and word>>10<len(ops), 'invalid or reserved opcode')
    op=list(ops)[word>>10]
    a,b,m=word>>6&15,word>>2&15,word&3
    signed=ext-65536 if ext>=32768 else ext
    r,p=f'R{a}',f'[R{b}]'
    f=ops[op]
    args=dict(none=[],reg=[r],rr=[r,f'R{b}'],math=[r,f'R{b}'],imm=[r,str(ext)],
              ptr=[p],mem=[r,p]+([str(signed)] if m else []),cas=[r,p,f'R{ext}'],
              rel=[hex(pc+4+2*signed)],trap=[str(ext)],mask=[str(ext)],signal=[str(b),str(ext)])[f]
    if f=='math' and m:op+='.S'
    words=encode(op,args,pc,lambda x:int(x,0))
    check(words[0]==word, 'reserved bits set')
    return (op+' '+', '.join(args)).strip(),len(words)

def disassemble(raw, base=0, strict=False):
    """Yield byte address and source, preserving data even at a truncated tail."""
    if base < 0 or base + len(raw) > 1 << 24 or base % 2:
        raise ValueError('expected a word-aligned range in the 24-bit address space')
    i = 0
    while i < len(raw):
        pc = base + i
        if len(raw) - i == 1:
            if strict:
                raise ValueError(f'{pc:06x}: incomplete word')
            yield pc, f'.byte {raw[i]:#04x}'
            return
        word = int.from_bytes(raw[i:i+2], 'little')
        ext = int.from_bytes(raw[i+2:i+4], 'little')
        try:
            label, n = decode(word, ext, pc)
            if i + n * 2 > len(raw):
                raise ValueError('missing extension word')
        except ValueError as error:
            if strict:
                raise ValueError(f'{pc:06x}: {word:#06x}: {error}') from error
            label, n = f'.word {word:#06x}', 1
        yield pc, label
        i += 2 * n


def listing(path, base, source, strict):
    with path.open('rb') as stream:
        raw = stream.read((1 << 24) + 1)
    if not raw:
        raise ValueError('empty binary')
    if source:
        for section in ('PRAM', 'ROM'):
            start, size = regions[section]
            if base == start and len(raw) <= size:
                print('.section', section)
                break
        else:
            raise ValueError('source mode requires a complete PRAM or ROM range starting at its base')
    for pc, label in disassemble(raw, base, strict):
        print(label if source else f'{pc:06x}  {label}')


def symbol_bytes(symbols):
    return ''.join(f'{n:06x} {k}\n' for k,n in symbols.items() if k not in regs).encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('-d', '--disassemble', action='store_true', help='list binary with optional base')
    parser.add_argument('--source', action='store_true', help='print reassemblable source with -d')
    parser.add_argument('--strict', action='store_true', help='reject data or partial instructions with -d')
    parser.add_argument('-c', '--object', action='store_true', help='emit a relocatable FM16OBJ file')
    parser.add_argument('input', type=Path)
    parser.add_argument('output_or_base', nargs='?')
    args = parser.parse_args()
    try:
        if args.object:
            if args.disassemble or args.source or args.strict or not args.output_or_base:
                parser.error('expected -c input.asm output.fmo')
            from objects import Module
            module = Module()
            inputs = set()
            sections, _ = assemble(args.input, inputs, module)
            write_output(Path(args.output_or_base), module.serialize(sections), inputs)
            return
        if args.disassemble:
            listing(args.input, int(args.output_or_base or '0', 0), args.source, args.strict)
            return
        if not args.output_or_base or args.source or args.strict:
            parser.error('expected input.asm output.bin, or -d binary [base]')
        inputs = set()
        data, symbols = assemble(args.input, inputs)
        if len(data) != 1:
            raise ValueError('flat output needs exactly one nonempty section')
        out = Path(args.output_or_base)
        symbol_path = out.with_suffix('.map')
        check_outputs([out, symbol_path], inputs)
        write_output(out, next(iter(data.values())), inputs)
        write_output(symbol_path, symbol_bytes(symbols), inputs)
    except (OSError, ValueError, SyntaxError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
