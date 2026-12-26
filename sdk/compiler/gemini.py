"""Lower the supported, scalar subset of Clang's opaque-pointer IR to FuryASM.

Near pointers are offsets in DRAM bank 16. Keep values in frame slots across
edges and calls. Each function has a private label namespace and each edge
performs parallel phi assignments before jumping.
"""
import re


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def bits(t):
    if t=='ptr':
        return 16
    m = re.fullmatch(r'i([1-9][0-9]?)',t)
    require(m and int(m[1])<=32, 'unsupported scalar '+t)
    return int(m[1])


def scalar(t):
    """Frame and calling convention size. Even a single bit takes a word."""
    return 2 if bits(t)<=16 else 4


def storage(t):
    """Bytes touched by an LLVM load or store, before ABI alignment padding."""
    return (bits(t)+7)//8


def fields(s):
    return [] if not s else s.split(', ')


def operand(s):
    return s.split()[-1]


def literal(s):
    if s in ('false','null','zeroinitializer'):
        return 0
    return 1 if s=='true' else int(s)


def decode(s):
    return re.sub(r'\\([A-Fa-f0-9]{2})',lambda m:chr(int(m[1],16)),
                  s.replace('\\\\',r'\5C')).encode('latin1')


def byte_lines(data):
    return ['.byte '+','.join(map(str,data[i:i+32])) for i in range(0,len(data),32)]


class Module:
    def __init__(self, ir):
        self.functions = {}
        self.types = {}
        self.address = {}
        self.strings = {}
        self.data = bytearray(1024)
        self.ctors = []
        lines = iter(ir.splitlines())
        for raw in lines:
            line = raw.strip()
            if line.startswith('define '):
                m = re.search(r'(\w+) @([\w.$]+)\((.*)\) [^{}]*\{$',line)
                require(m,'bad definition '+line)
                ret,name,args = m.groups()
                body = []
                for stmt in lines:
                    if stmt=='}':
                        break
                    stmt = re.split(r';|, !',stmt)[0].strip()
                    if stmt:
                        body.append(stmt)
                self.functions[name] = (ret,fields(args),body)
            elif line.startswith('%'):
                m = re.fullmatch(r'(\S+) = type \{ (.+) \}',line)
                require(m,'unsupported type '+line)
                self.types[m[1]] = fields(m[2])
            elif line.startswith('@llvm.global_ctors'):
                self.ctors = sorted((int(n),f) for n,f in re.findall(
                    r'i32 (\d+), ptr @([\w.$]+), ptr null',line))
                require(self.ctors and len(self.ctors)==line.count('ptr @'),'unsupported constructors')
            elif line.startswith('@'):
                self.global_var(line)
            elif line.startswith(('module asm','target datalayout')):
                require('p:16:16' in line,'expected 16-bit near pointers and no inline asm')
        self.labels = {name:'fn'+str(i) for i,name in enumerate(self.functions)}

    def alignment(self,t):
        if t in self.types:
            return max(self.alignment(item) for item in self.types[t])
        if t.startswith('['):
            return self.alignment(t.split(' x ',1)[1][:-1])
        return 1 if storage(t)==1 else 2

    def layout(self,t):
        if t in self.types:
            offsets = []
            size = 0
            for item in self.types[t]:
                n = self.size(item)
                if self.alignment(item)==2:
                    size += size%2
                offsets.append(size)
                size += n
            if self.alignment(t)==2:
                size += size%2
            return size,offsets
        m = re.fullmatch(r'\[(\d+) x (.+)\]',t)
        if m:
            return int(m[1])*self.size(m[2]),[]
        # i17..i24 occupy three bytes but have four-byte array stride.
        return (1 if storage(t)==1 else scalar(t)),[]

    def size(self,t):
        return self.layout(t)[0]

    def global_var(self,line):
        m = re.fullmatch(r'(@[\w.$]+) = .*?\b(global|constant) (\[\d+ x \w+\]|%?[\w.$]+) (.*?), align (\d+)',line)
        require(m,'unsupported global '+line)
        name,kind,t,value,align = m.groups()
        require(int(align)<=2 and 'thread_local' not in line,'unsupported alignment or TLS')
        n = self.size(t)
        require(0<n<=31744,'global exceeds near data budget')
        if value=='zeroinitializer':
            data = bytes(n)
        elif value.startswith('c"'):
            data = decode(value[2:-1])
            if kind=='constant' and data.endswith(b'\0'):
                self.strings[name] = ('str'+str(len(self.strings)),data)
        else:
            items = fields(value[1:-1]) if t.startswith('[') else [value]
            item = t.split()[-1].rstrip(']')
            width = self.size(item)
            mask = (1<<bits(item))-1
            data = b''.join((literal(operand(v)) & mask).to_bytes(width,'little') for v in items)
        require(len(data)==n,'unexpected initializer for '+name)
        if len(self.data)%2:
            self.data.append(0)
        self.address[name] = len(self.data)
        self.data.extend(data)

    def emit(self):
        require(len(self.data)<=32768,'static data overlaps frame space')
        entries = [n for n in ('fm_main','main','_Z4mainv') if n in self.functions]
        require(len(entries)==1 and self.functions[entries[0]][:2]==('i16',[]),
                'define one int fm_main(void) or int main(void) entry')
        entry = entries[0]
        out = ['.section PRAM','ldi r12,0','ldi r13,242','ldi r14,64512','ldi r15,19',
               'ldi r6,65534','ldi r7,16']
        for _,name in self.ctors:
            out.append('call '+self.labels[name])
        out += ['call '+self.labels[entry],'mov r7,r0','int 1','frame_overflow:','ldi r7,0xbad0','int 1']
        if 'fm_worker' in self.functions:
            require(self.functions['fm_worker'][:2]==('void',[]),'expected void fm_worker(void)')
            out += ['worker_start:','ldi r12,0','ldi r13,242','ldi r6,49152','ldi r7,16',
                    'call '+self.labels['fm_worker'],'int 1']
        for name,definition in self.functions.items():
            out.extend(Function(self,name,*definition).emit())
        for label,data in self.strings.values():
            out += [label+':']+byte_lines(data)
        out += ['.section DRAM','.org 0x100400']+byte_lines(self.data[1024:])
        return '\n'.join(out)+'\n'


class Function:
    def __init__(self,module,name,ret,args,body):
        self.module,self.name,self.ret,self.args,self.body = module,name,ret,args,body
        self.prefix = module.labels[name]
        self.lines,self.slots,self.blocks,self.phis = [],{},{},{}
        self.frame = 0
        self.serial = 0
        self.block = '%entry'

    def code(self,*lines):
        self.lines.extend(lines)

    def label(self):
        self.serial += 1
        return self.prefix+'_L'+str(self.serial)

    def reserve(self,n):
        base = self.frame
        self.frame += n+n%2
        require(self.frame<=8192,'frame too large')
        return base

    def load(self,v,r=0,hi=0,t=None):
        if v.startswith('%'):
            self.code(f'ld r{r},[r6],{self.slots[v]+hi*2}')
        else:
            val = self.module.address[v] if v.startswith('@') else literal(v)
            if t:
                val &= (1<<bits(t))-1
            self.code(f'ldi r{r},{(val>>(16*hi))&65535}')

    def mask(self,t,*regs,scratch=4):
        # SSA values are zero-padded in their last word. Reconstruct a
        # signed operand only for instructions that interpret the sign bit.
        high,n = divmod(bits(t),16)
        if n:
            self.code(f'ldi r{scratch},{(1<<n)-1}')
            for r in regs:
                self.code(f'and r{r+high},r{scratch}')

    def store(self,v,t,r=0):
        self.mask(t,r,scratch=5)
        for h in range(scalar(t)//2):
            self.code(f'st r{r+h},[r6],{self.slots[v]+h*2}')

    def edge(self,target):
        moves = self.phis.get(target,[])
        for dest,t,options in moves:
            for h in range(scalar(t)//2):
                self.load(options[self.block],0,h,t)
                self.code('push r0')
        for dest,t,_ in reversed(moves):
            for h in reversed(range(scalar(t)//2)):
                self.code('pop r0',f'st r0,[r6],{self.slots[dest]+h*2}')
        self.code('jmp '+self.blocks[target])

    def emit(self):
        # Near frame limits differ by core. A guard exits with R7=0xBAD0.
        ok = self.label()
        self.code(self.prefix+':','push r6','ldi r11,FRAME','sub r6,r11',
                  'coreid r11','test r11,r11','ldi r11,49152','jz '+ok,
                  'ldi r11,32768',ok+':','cmp r6,r11','jnc frame_overflow')
        reg = 0
        for arg in self.args:
            t,v = arg.split()[0],operand(arg)
            require('byval' not in arg and 'sret' not in arg and '...' not in arg,'aggregate or variadic argument')
            self.slots[v] = self.reserve(scalar(t))
            require(reg+scalar(t)//2<=4,'more than four argument words')
            self.store(v,t,reg)
            reg += scalar(t)//2
        block = '%entry'
        for stmt in self.body:
            if stmt.endswith(':'):
                block = '%'+stmt[:-1]
                self.blocks[block] = self.label()
            elif ' = ' in stmt:
                v,op = stmt.split(' = ',1)
                self.slots[v] = self.reserve(4)
                if op.startswith('phi '):
                    t = op.split()[1]
                    options = {b:a for a,b in re.findall(r'\[ (\S+), (\S+) \]',op)}
                    self.phis.setdefault(block,[]).append((v,t,options))
        for stmt in self.body:
            try:
                self.instruction(stmt)
            except (ValueError,KeyError,IndexError) as e:
                raise ValueError(f'{self.name}: {stmt} ({e})') from e
        self.lines[2] = 'ldi r11,'+str(self.frame)
        return self.lines

    def instruction(self,stmt):
        if stmt.endswith(':'):
            self.block = '%'+stmt[:-1]
            self.code(self.blocks[self.block]+':')
            return
        v,_,op = stmt.rpartition(' = ')
        if op.startswith('phi '):
            return
        if op.startswith('ret '):
            if self.ret!='void':
                for h in range(scalar(self.ret)//2):
                    self.load(operand(op),h,h,self.ret)
            self.code('pop r6','ret')
            return
        if op.startswith('br '):
            parts = fields(op)
            if len(parts)>1:
                skip = self.label()
                self.load(operand(parts[0]))
                self.code('test r0,r0','jz '+skip)
                self.edge(operand(parts[1]))
                self.code(skip+':')
            self.edge(operand(parts[-1]))
            return
        m = re.fullmatch(r'alloca (.+), align ([12])',op)
        if m:
            self.code('mov r0,r6','ldi r1,'+str(self.reserve(self.module.size(m[1]))),'add r0,r1')
            self.store(v,'ptr')
            return
        if op.startswith('getelementptr '):
            t,base,*indexes = fields(re.sub(r'^getelementptr (?:(?:inbounds|nuw|nusw) )*','',op))
            self.load(operand(base))
            for i,index in enumerate(indexes):
                if i and t in self.module.types:
                    field = int(operand(index))
                    self.code('ldi r1,'+str(self.module.layout(t)[1][field]),'add r0,r1')
                    t = self.module.types[t][field]
                else:
                    if i:
                        require(t.startswith('['),'bad array index')
                        t = t.split(' x ',1)[1][:-1]
                    self.load(operand(index),1)
                    # GEP sign-extends or truncates each index to pointer width.
                    index_type = index.split()[0]
                    if bits(index_type)<16:
                        self.sign(index_type,1)
                    self.code('ldi r2,'+str(self.module.size(t)),'mul r1,r2','add r0,r1')
            self.store(v,'ptr')
            return
        m = re.fullmatch(r'(load|store) (?:volatile )?(\w+)(?: ([^,]+))?, ptr (\S+), align (\d+)',op)
        if m:
            kind,t,val,addr,align = m.groups()
            size = storage(t)
            require(size==1 or int(align)>=2,'unaligned word')
            self.load(addr,4)
            self.code('ldi r5,16')
            for h in range(scalar(t)//2):
                suffix = 'b' if size-2*h==1 else ''
                if kind=='store':
                    self.load(val,h,h,t)
                    self.code(f'st{suffix} r{h},[r4],{2*h}')
                else:
                    self.code(f'ld{suffix} r{h},[r4],{2*h}')
            if kind=='load':
                self.store(v,t)
            return
        m = re.fullmatch(r'(?:tail )?call (.*?)@([\w.$]+)\((.*)\)(?: #\d+)?',op)
        if m:
            self.call(v,operand(m[1]),m[2],fields(m[3]))
            return
        m = re.fullmatch(r'(trunc|zext|sext|ptrtoint|inttoptr) (?:(?:nneg|nsw|nuw) )*(\w+) (\S+) to (\w+)',op)
        if m:
            kind,t,a,dest = m.groups()
            if dest=='i64' and t=='i1' and not any(re.search(re.escape(v)+r'(?![\w.])',line)
                                                      for line in self.body if line!=stmt):
                return
            # Form the extended register pair, then truncate at the destination.
            self.load(a)
            wide = scalar(t)==4
            if wide:
                self.load(a,1,1)
            if kind in ('zext','inttoptr'):
                self.mask(t,0)
            if kind=='sext':
                self.sign(t,0)
            if not wide:
                if kind=='sext':
                    self.code('mov r1,r0','ldi r2,15','sar r1,r2')
                else:
                    self.code('ldi r1,0')
            self.store(v,dest)
            return
        if op.startswith('select i1 '):
            cond,a,b = fields(op)
            t = a.split()[0]
            skip,end = self.label(),self.label()
            self.load(operand(cond))
            self.code('test r0,r0','jz '+skip)
            for h in range(scalar(t)//2):
                self.load(operand(a),h,h)
            self.code('jmp '+end,skip+':')
            for h in range(scalar(t)//2):
                self.load(operand(b),h,h)
            self.code(end+':')
            self.store(v,t)
            return
        m = re.fullmatch(r'(?:icmp (?:samesign )?)?(\w+) (?:(?:nuw|nsw|exact|disjoint) )*(i\d+|ptr) (\S+), (\S+)',op)
        require(m,'unsupported IR')
        self.binary(v,*m.groups())

    def sign(self,t,r):
        shift = (-bits(t))%16
        if shift:
            r += scalar(t)//2-1
            self.code(f'ldi r4,{shift}',f'shl r{r},r4',f'sar r{r},r4')

    def binary(self,v,op,t,a,b):
        wide = scalar(t)==4
        for h in range(1+wide):
            self.load(a,h,h)
            self.load(b,2+h,h)
        # LLVM writes high-bit constants as negative decimal values.
        self.mask(t,0,2)
        if op in ('slt','sle','sgt','sge','sdiv','srem','ashr'):
            self.sign(t,0)
            if op!='ashr':
                self.sign(t,2)
        branches = {'eq':'jz','ne':'jnz','slt':'jl','sge':'jge','sgt':'jg','sle':'jle',
                    'ult':'jnc','uge':'jc','ugt':'jnc','ule':'jc'}
        if op in branches:
            yes,end = self.label(),self.label()
            if wide:
                require(op in ('eq','ne'),'wide ordering')
                self.code('xor r0,r2','xor r1,r3','or r0,r1')
            else:
                self.code('cmp r2,r0' if op in ('ugt','ule') else 'cmp r0,r2')
            self.code(branches[op]+' '+yes,'ldi r0,0','jmp '+end,yes+':','ldi r0,1',end+':')
            self.store(v,'i1')
            return
        names = {'udiv':'div','urem':'mod','sdiv':'div.s','srem':'mod.s',
                 'lshr':'shr','ashr':'sar','shl':'shl','mul':'mul'}
        simple = ('add','sub','or','and','xor')
        require(op in simple or (not wide and op in names),'unsupported arithmetic')
        self.code(names.get(op,op)+' r0,r2')
        if wide:
            if op in ('add','sub'):
                skip = self.label()
                self.code(('jnc ' if op=='add' else 'jc ')+skip,
                          'inc r1' if op=='add' else 'dec r1',skip+':')
            self.code(op+' r1,r3')
        self.store(v,t)

    def call(self,v,t,name,args):
        if name.startswith(('llvm.lifetime.start','llvm.lifetime.end')):
            return
        if name=='fm_puts':
            require(len(args)==1 and operand(args[0]) in self.module.strings,
                    'fm_puts requires a constant NUL-terminated literal')
            label,_ = self.module.strings[operand(args[0])]
            self.code('push r6','ldi r10,'+label,'ldi r11,0','int 0','pop r6','ldi r7,16')
            return
        reg = 0
        for arg in args:
            require('byval' not in arg and 'sret' not in arg and '...' not in arg,'aggregate or variadic argument')
            arg_type = arg.split()[0]
            for h in range(scalar(arg_type)//2):
                require(reg<4,'more than four argument words')
                self.load(operand(arg),reg,h,arg_type)
                reg += 1
        special = {'fm_core':['coreid r0'],'fm_send':['send r0'],'fm_recv':['recv r0'],
                   'fm_read':['ldi r1,242','ld r0,[r0]'],
                   'fm_write':['mov r2,r0','ldi r3,242','st r1,[r2]']}
        if name=='fm_wait':
            mask = literal(operand(args[0]))
            require(0<mask<=65535,'expected a constant event mask')
            self.code('coreid r1','test r1,r1')
            other,end = self.label(),self.label()
            self.code('jnz '+other,'st r0,[r12],ACK0-MODEL','jmp '+end,other+':',
                      'st r0,[r12],ACK1-MODEL',end+':',f'wait {mask}')
        elif name=='fm_key':
            self.code('ld r0,[r12],KEY-MODEL')
        elif name=='fm_mode':
            self.code('mov r2,r0','ldi r0,5','int 4')
        elif name=='fm_blit':
            self.code('push r6','mov r6,r2','mov r4,r1','mov r2,r0','ldi r3,16',
                      'ldi r5,32','ldi r7,0','ldi r0,4','int 4','pop r6','ldi r7,16')
        elif name=='fm_start_worker':
            require('fm_worker' in self.module.labels,'supply fm_worker')
            for slot,value in [('BOOT_PC','worker_start'),('PC_H',0),('BOOT_SP',61440),
                               ('SP_H',19),('CORE_CTL',1)]:
                self.code('ldi r0,'+str(value),f'st r0,[r12],{slot}-MODEL')
        elif name in special:
            self.code(*special[name])
        else:
            require(name in self.module.labels,'unresolved function '+name)
            self.code('call '+self.module.labels[name])
        if v:
            self.store(v,t)
