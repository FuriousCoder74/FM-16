"""Host-only FM16OBJ v1. See decision 020."""
import ast
import json
from struct import unpack_from

from furyasm import evaluate, ops, regions, regs
from validation import require, unique


def identifier(name):
    return (isinstance(name, str) and name.isascii() and name.isidentifier()
            and name.upper() == name and name not in regs)


class Module:
    def __init__(self):
        self.labels = {}
        self.imports = set()
        self.exports = set()
        self.relocations = []

    def has_name(self, name):
        return name in self.labels or name in self.imports

    def label(self, name, section, offset, constants):
        require(identifier(name) and not self.has_name(name) and name not in constants,
                f'invalid or duplicate label {name}')
        self.labels[name] = [section, offset]

    def declare(self, op, args, constants):
        require(args, f'{op} requires symbol names')
        group = self.imports if op == '.EXTERN' else self.exports
        for name in args:
            require(identifier(name) and name not in constants and name not in group,
                    f'invalid or duplicate declaration {name}')
            require(op != '.EXTERN' or name not in self.labels, f'already defined: {name}')
            group.add(name)

    def operand(self, op, expr, section, offset, constants):
        node = ast.parse(expr, mode='eval').body
        branch = ops.get(op) == 'rel'
        if not any(isinstance(n, ast.Name) and self.has_name(n.id) for n in ast.walk(node)):
            require(not branch, 'object branches require a label')
            return evaluate(expr, constants)
        require(branch or op in ('.WORD', 'LDI'), f'unsupported relocation for {op}')
        kind = 'PC16' if branch else 'ABS16'
        if not branch and isinstance(node, ast.BinOp) and isinstance(node.right, ast.Constant):
            if isinstance(node.op, ast.BitAnd) and node.right.value == 65535:
                kind, node = 'LO16', node.left
            elif isinstance(node.op, ast.RShift) and node.right.value == 16:
                kind, node = 'HI16', node.left
        require(isinstance(node, ast.Name) and self.has_name(node.id), f'unsupported relocation {expr}')
        if op != '.WORD':
            offset += 2
        self.relocations.append([section, offset, kind, node.id])
        return offset + 2 if branch else 0

    def serialize(self, sections):
        obj = dict(format='FM16OBJ', version=1, labels=self.labels, imports=sorted(self.imports),
                   exports=sorted(self.exports), relocations=self.relocations,
                   sections={k: v.hex() for k, v in sections.items()})
        validate(obj)
        return (json.dumps(obj, sort_keys=True, separators=(',', ':')) + '\n').encode()


def validate(obj):
    require(type(obj) is dict and set(obj) == {
        'format','version','labels','imports','exports','relocations','sections'
    }, 'invalid object fields')
    require(obj['format'] == 'FM16OBJ' and type(obj['version']) is int and obj['version'] == 1,
            'unsupported object version')
    require(type(obj['sections']) is dict and obj['sections'], 'missing sections')
    sections = {}
    for bank, value in obj['sections'].items():
        require(bank in regions and bank != 'ROM' and type(value) is str and
                0 < len(value) <= 2 * regions[bank][1], f'invalid section {bank}')
        sections[bank] = bytes.fromhex(value)
        require(len(sections[bank])*2 == len(value), 'expected hex bytes')
    labels = obj['labels']
    require(type(labels) is dict, 'invalid labels')
    for name, pair in labels.items():
        require(identifier(name) and type(pair) is list and len(pair) == 2, 'invalid label')
        bank, offset = pair
        require(type(bank) is str and bank in sections and type(offset) is int and
                0 <= offset < len(sections[bank]), f'label outside section: {name}')
    for key in ('imports', 'exports'):
        names = obj[key]
        require(type(names) is list and all(map(identifier, names)) and len(names) == len(set(names)),
                f'invalid {key}')
    require(set(obj['exports']) <= labels.keys(), 'export without definition')
    require(labels.keys().isdisjoint(obj['imports']), 'import shadows local definition')
    require(type(obj['relocations']) is list, 'invalid relocations')
    used = set()
    for item in obj['relocations']:
        require(type(item) is list and len(item) == 4, 'invalid fixup')
        bank, offset, kind, name = item
        require(type(bank) is str and bank in sections and type(offset) is int and
                0 <= offset <= len(sections[bank])-2 and kind in ('ABS16','LO16','HI16','PC16')
                and identifier(name) and (name in labels or name in obj['imports']), 'invalid relocation')
        require(sections[bank][offset:offset+2] == bytes(2), 'expected zero placeholder')
        if kind == 'PC16':
            require(bank == 'PRAM' and offset >= 2 and offset % 2 == 0, 'invalid PC16 site')
            word = unpack_from('<H', sections[bank], offset-2)[0]
            require(not word & 1023 and word >> 10 < len(ops) and
                    list(ops.values())[word >> 10] == 'rel', 'expected relative opcode')
        for pos in range(offset-2 if kind == 'PC16' else offset, offset+2):
            require((bank,pos) not in used, 'overlapping relocations')
            used.add((bank,pos))
    return sections


def load(path):
    try:
        obj = json.loads(path.read_bytes(), object_pairs_hook=unique)
        return obj, validate(obj)
    except (ValueError, RecursionError) as error:
        raise ValueError(f'{path}: {error}') from error
