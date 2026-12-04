"""Writes the engine's classes as C++ types (src/native/engine-types) from schema.toml and the engine data files.

Every number comes from the data files (src/game_files/engine/*.toml): the schema names keys only. A key must have
the same value in every data file (one compiled layout fits every build); EngineProtocol checks the running build's
file against the table written here (EngineTypesTable.cpp) when it reads it.

usage: python generate_engine_types.py           write the files
       python generate_engine_types.py --check   only compare: exit 1 when a written file is not what it would be
"""
import sys

if sys.version_info < (3, 11):
    sys.exit('engine types: Python 3.11 or newer is needed (tomllib)')

import tomllib  # noqa: E402
import zlib  # noqa: E402
from pathlib import Path  # noqa: E402

HERE = Path(__file__).resolve().parent
SCHEMA = HERE / 'schema.toml'
DATA = HERE.parent / 'game_files' / 'engine'
OUTPUT = HERE.parent / 'native' / 'engine-types'
POINTER_SIZE = 4  # hta.exe is 32-bit
SIZES = {'std::int32_t': 4, 'std::uint32_t': 4, 'std::int64_t': 8, 'std::uint8_t': 1, 'std::byte': 1, 'float': 4,
         'std::uintptr_t': POINTER_SIZE}
REGISTERS = {'eax': 0, 'ecx': 1, 'edx': 2, 'ebx': 3, 'esi': 6, 'edi': 7}  # x86 encoding (CodePatcher::Register)
BANNER = ('// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not '
          'edit.\n')


class SchemaError(Exception):
    pass


def size_of(type_name):
    if type_name.endswith('*'):
        return POINTER_SIZE
    if type_name not in SIZES:
        raise SchemaError(f'unknown type {type_name!r}')
    return SIZES[type_name]


def read_value(table, key):
    section, name = key.split('.', 1)
    node = table.get(section, {}).get(name)
    if isinstance(node, dict) and 'value' in node:
        node = node['value']
    if not isinstance(node, int):
        return None
    return node


def resolve(files, key):
    """The key's value, the same in every data file."""
    values = {name: read_value(table, key) for name, table in files.items()}
    missing = [name for name, value in values.items() if value is None]
    if missing:
        raise SchemaError(f'{key}: missing or not a number in {", ".join(missing)}')
    if len(set(values.values())) != 1:
        listed = ', '.join(f'{name} {literal(value)}' for name, value in values.items())
        raise SchemaError(f'{key}: the data files differ ({listed}); one compiled layout cannot fit them')
    return next(iter(values.values()))


def literal(value):
    """A C++ hexadecimal literal of a value, negative ones too."""
    return f'-0x{-value:X}' if value < 0 else f'0x{value:X}'


def header_path(source):
    parts = source.replace('/', '\\').split('\\')
    return Path(*parts[:-1]) / (Path(parts[-1]).stem + '.h')


def address_entries(classes):
    """[(class, kind, entry)] of every function ('function') and global ('global'): the table's order."""
    return [(name, kind, entry) for name, info in classes.items()
            for kind, entries in (('function', info.get('functions', [])), ('global', info.get('globals', [])))
            for entry in entries]


def address_name(owner, entry):
    """An address table entry's name: EngineTypes::Address's enumerator."""
    return f'{owner}_{entry["name"]}'


def parameter_parts(parameters):
    """(names, types) of a parameter list such as 'const float* point, float step'."""
    items = [parameter.strip() for parameter in parameters.split(',') if parameter.strip()]
    return ([item.split()[-1].lstrip('*&') for item in items],
            [item[:item.rfind(' ')].strip() for item in items])


def chain(classes, name):
    """The class and its bases, the topmost first."""
    result = []
    while name:
        if name not in classes or name in result:
            raise SchemaError(f'base class {name!r} unknown or circular')
        result.insert(0, name)
        name = classes[name].get('base')
    return result


def layout(classes, files, name):
    fields = []
    for owner in chain(classes, name):
        for field in classes[owner].get('fields', []):
            count = field.get('count', 1)
            count = resolve(files, count) if isinstance(count, str) else count  # a record's size kept in the data files
            size = size_of(field['type']) * count
            offset = resolve(files, field['key'])
            if offset < 0:
                raise SchemaError(f'{name}: {field["key"]} is negative ({literal(offset)}): no field offset')
            fields.append(dict(field, owner=owner, offset=offset, size=size, count=count))
    fields.sort(key=lambda field: field['offset'])
    names = set()
    end = 0
    for field in fields:
        if field['name'] in names:
            raise SchemaError(f'{name}: two fields named {field["name"]!r} in its chain')
        names.add(field['name'])
        if field['offset'] < end:
            raise SchemaError(f'{name}: {field["key"]} at 0x{field["offset"]:X} overlaps the field before it')
        end = field['offset'] + field['size']
    return fields


def write_class(classes, files, name):
    info = classes[name]
    path = header_path(info['source'])
    bases = chain(classes, name)[:-1]
    base = bases[-1] if bases else None
    fields = layout(classes, files, name)
    own = [field for field in fields if field['owner'] == name]
    # the base ends at its last known field: the C++ base is exactly that long (pack 1), so an own field must lie
    # behind it; one below belongs to a base (the class whose LoadFromXml / SaveToXml has it)
    base_end = max((field['offset'] + field['size'] for field in fields if field['owner'] != name), default=0)
    for field in own:
        if field['offset'] < base_end:
            raise SchemaError(f'{name}: {field["key"]} at 0x{field["offset"]:X} lies inside its base {base} '
                              f'(known up to 0x{base_end:X}): a field of a base class')
    seen = 'its source file not named in hta.exe: placed by its family (?)' if info.get('source-guessed') else f"hta.exe: {info['source']}"
    lines = [f'// {path.as_posix()}', '//', f"// The game's {name} ({seen})"
             + (f', a {base}' if base else '') + '.',
             '// Its own known fields at their offsets' + (", after its base's" if base else '')
             + ', the unknown bytes between them padding.',
             '// A view of an object of the game: never constructed, copied or deleted here.', '//', BANNER,
             '#pragma once', '', '#include "EngineTypes.h"']
    if base:
        lines.append(f'#include "{header_path(classes[base]["source"]).as_posix()}"')
    field_names = {field['name'] for field in fields}
    for owner in chain(classes, name):
        for method in classes[owner].get('virtuals', []) + classes[owner].get('functions', []):
            if clash := field_names & set(parameter_parts(method['parameters'])[0]):
                raise SchemaError(f'{name}::{method["name"]}: parameter {sorted(clash)[0]!r} hides a field')
    # the classes its fields point to: declared, so a header needs only its base's
    used = [field['type'] for field in own]
    for method in info.get('virtuals', []) + info.get('functions', []):
        used += [method['returns']] + parameter_parts(method['parameters'])[1]
    used += [variable['type'] for variable in info.get('globals', [])]
    # (a global by value too: its accessor returns a reference)
    pointed = sorted(({type_name.replace('const ', '').rstrip('*').strip() for type_name in used if type_name.endswith('*')}
                      | {variable['type'].replace('const ', '').strip() for variable in info.get('globals', [])})
                     & (set(classes) - set(chain(classes, name))))
    lines += ['', '#include <cstddef>', '#include <cstdint>', '', 'namespace hta', '{']
    lines += [f'    struct {other};' for other in pointed] + ([''] if pointed else [])
    lines += ['#pragma pack(push, 1)', f'    struct {name}' + (f' : {base}' if base else ''), '    {']
    position = base_end
    for field in own:
        if field['offset'] > position:
            lines.append(f'        std::byte unknown{position:X}[0x{field["offset"] - position:X}];')
        array = f'[{field["count"]}]' if field['count'] > 1 else ''
        comment = f'{field["key"]} ({field["owner"]})' + (f': {field["note"]}' if field.get('note') else '')
        lines.append(f'        {field["type"]} {field["name"]}{array};  // 0x{field["offset"]:X} {comment}')
        position = field['offset'] + field['size']
    lines += ['', f'        {name}() = delete;', f'        {name}(const {name}&) = delete;',
              f'        {name}& operator=(const {name}&) = delete;', '',
              f'        static {name}* At(std::uintptr_t address) {{ return reinterpret_cast<{name}*>(address); }}']
    if not base:
        lines.append('        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }')
    constants = [(name, constant) for constant in info.get('constants', [])]
    if constants:
        lines.append('')
    for owner, constant in constants:
        value = resolve(files, constant['key'])
        note = f': {constant["note"]}' if constant.get('note') else ''
        lines.append(f'        static constexpr {constant["type"]} {constant["name"]} = {literal(value)};  '
                     f'// {constant["key"]} ({owner}){note}')
    virtuals = [(name, virtual) for virtual in info.get('virtuals', [])]
    if virtuals:
        lines.append('')
    for owner, virtual in virtuals:
        offset = resolve(files, virtual['key'])
        if offset < 0:
            raise SchemaError(f'{name}::{virtual["name"]}: {virtual["key"]} is negative ({literal(offset)})')
        parameters = virtual['parameters']
        names, types = parameter_parts(parameters)
        pointer = f'{virtual["returns"]}(__thiscall*)({", ".join([name + "*"] + types)})'
        arguments = ', '.join(['this'] + names)
        call = f'EngineTypes::Virtual<{pointer}>(this, 0x{offset:X})({arguments})'
        keyword = '' if virtual['returns'] == 'void' else 'return '
        note = f': {virtual["note"]}' if virtual.get('note') else ''
        lines.append(f'        // function table +0x{offset:X}, {virtual["key"]} ({owner}){note}')
        lines.append(f'        {virtual["returns"]} {virtual["name"]}({parameters}) {{ {keyword}{call}; }}')
    functions = [(name, function) for function in info.get('functions', [])]
    if functions or info.get('globals'):
        lines.append('')
    for owner, function in functions:
        names, types = parameter_parts(function['parameters'])
        address = f'EngineTypes::Address::{address_name(owner, function)}'
        keyword = '' if function['returns'] == 'void' else 'return '
        note = f': {function["note"]}' if function.get('note') else ''
        registers = function.get('registers', [])
        if registers or function.get('convention') == 'stdcall':
            # not a method: every argument given; registers through CodePatcher's caller (__stdcall, those first)
            where = (f'{", ".join(registers)} the first {len(registers)}, the rest on the stack' if registers
                     else '__stdcall')
            pointer = f'{function["returns"]}(__stdcall*)({", ".join(types)})'
            lines.append(f'        // {function["key"]} ({owner}), at the running build\'s address, {where}{note}')
            lines.append(f'        static {function["returns"]} {function["name"]}({function["parameters"]}) {{ '
                         f'{keyword}EngineTypes::FunctionAt<{pointer}>({address})({", ".join(names)}); }}')
            continue
        pointer = f'{function["returns"]}(__thiscall*)({", ".join([name + "*"] + types)})'
        lines.append(f'        // {function["key"]} ({owner}), at the running build\'s address{note}')
        lines.append(f'        {function["returns"]} {function["name"]}({function["parameters"]}) {{ '
                     f'{keyword}EngineTypes::FunctionAt<{pointer}>({address})({", ".join(["this"] + names)}); }}')
    for variable in info.get('globals', []):
        note = f': {variable["note"]}' if variable.get('note') else ''
        lines.append(f'        // {variable["key"]}, the global at the running build\'s address{note}')
        lines.append(f'        static {variable["type"]}& {variable["name"]}() {{ '
                     f'return EngineTypes::GlobalAt<{variable["type"]}>(EngineTypes::Address::{address_name(name, variable)}); }}')
    lines += ['    };', '#pragma pack(pop)', '']
    for field in own:
        lines.append(f'    static_assert(offsetof({name}, {field["name"]}) == 0x{field["offset"]:X});')
    lines += ['}', '']
    return path, '\n'.join(lines)


def check_addresses(classes, files):
    for owner, kind, entry in address_entries(classes):
        for file_name, table in files.items():
            section, key = entry['key'].split('.', 1)
            node = table.get(section, {}).get(key)
            if kind == 'function' and not (isinstance(node, dict) and 'address' in node and 'code' in node):
                raise SchemaError(f'{entry["key"]} ({owner}::{entry["name"]}): no function entry in {file_name}')
            if kind == 'global' and not isinstance(node, int):
                raise SchemaError(f'{entry["key"]} ({owner}::{entry["name"]}): no address in {file_name}')


def write_table(classes, files):
    entries = []
    for name, info in classes.items():
        for kind in ('fields', 'constants', 'virtuals'):
            for entry in info.get(kind, []):
                section, key = entry['key'].split('.', 1)
                entries.append(f'        {{"{section}", "{key}", {literal(resolve(files, entry["key"]))}}},  '
                               f'// {name}::{entry["name"]}')
    lines = ['// EngineTypesTable.cpp', '//', "// Every number the engine types (engine-types/truxx/...) were compiled with, by its data file key: the "
             "running build's", '// data file must have the same (Protocol checks it as it reads the file).', '//',
             BANNER, '#include "EngineTypes.h"', '', 'namespace EngineTypes', '{', '    const Entry entries[] = {']
    lines += entries
    lines += ['    };', '    const std::size_t entryCount = sizeof(entries) / sizeof(entries[0]);', '']
    addresses = address_entries(classes)
    conventions = []
    for owner, kind, entry in addresses:
        registers = entry.get('registers', [])
        if registers:
            unknown = [register for register in registers if register not in REGISTERS]
            if unknown or len(registers) > len(parameter_parts(entry['parameters'])[0]):
                raise SchemaError(f'{owner}::{entry["name"]}: registers {registers} (known: {", ".join(REGISTERS)}; '
                                  f'one parameter each)')
            conventions.append(f'    const std::uint8_t registers{address_name(owner, entry)}[] = '
                               f'{{{", ".join(str(REGISTERS[register]) for register in registers)}}};')
    lines += conventions + ([''] if conventions else [])
    lines += ["    // in Address's order: an entry's place is its enumerator's value", '    const AddressEntry addressEntries[] = {']
    for owner, kind, entry in addresses:
        section, key = entry['key'].split('.', 1)
        registers = entry.get('registers', [])
        convention = ''
        if registers:
            stack = len(parameter_parts(entry['parameters'])[0]) - len(registers)
            convention = f', registers{address_name(owner, entry)}, {len(registers)}, {stack}'
        lines.append(f'        {{"{section}", "{key}", {"true" if kind == "function" else "false"}{convention}}},  '
                     f'// Address::{address_name(owner, entry)}')
    lines += ['    };', '    const std::size_t addressCount = static_cast<std::size_t>(Address::Count);',
              '    static_assert(sizeof(addressEntries) / sizeof(addressEntries[0]) == addressCount);',
              f'    std::uintptr_t addresses[{max(len(addresses), 1)}] = {{}};', '}', '']
    return Path('EngineTypesTable.cpp'), '\n'.join(lines)


def write_addresses(classes):
    names = [address_name(owner, entry) for owner, kind, entry in address_entries(classes)]
    twice = sorted({name for name in names if names.count(name) > 1})
    if twice:
        raise SchemaError(f'functions or globals of one name in one class: {", ".join(twice)}')
    lines = ['// EngineTypesAddresses.h', '//',
             "// The engine types' functions and globals by name: each one's entry in the address table (EngineTypesTable.cpp's",
             "// addressEntries, in this order), which Protocol::SetCurrent fills with the running build's addresses. A class's",
             '// header calls its own by name (FunctionAt, GlobalAt): a new one changes this file and the table, no header.', '//',
             BANNER, '#pragma once', '', '#include <cstddef>', '', 'namespace EngineTypes', '{',
             '    enum class Address : std::size_t', '    {']
    lines += [f'        {name},' for name in names]
    lines += ['        Count', '    };', '}', '']
    return Path('EngineTypesAddresses.h'), '\n'.join(lines)


def layout_hash(classes, files):
    """A checksum of everything an extension compiles in through the SDK: each class's base, its own fields (offset,
    type, count), constants and function-table methods. A class's non-virtual functions and globals are left out: only
    engine-protocol.dll calls them (their table is its own). The classes go by name, their fields and methods by offset
    and their constants by name: the order schema.toml lists them in does not change the checksum."""
    parts = []
    for name, info in sorted(classes.items()):
        parts.append(f'{name}:{info.get("base", "")}')
        own = []
        for field in info.get('fields', []):
            count = field.get('count', 1)
            count = resolve(files, count) if isinstance(count, str) else count
            offset = resolve(files, field['key'])
            own.append((0, offset, f' {field["name"]} {field["type"]}[{count}] {offset}'))
        for constant in info.get('constants', []):
            own.append((1, 0, f' {constant["name"]} {constant["type"]} = {resolve(files, constant["key"])}'))
        for virtual in info.get('virtuals', []):
            offset = resolve(files, virtual['key'])
            own.append((2, offset, f' {virtual["returns"]} {virtual["name"]}({virtual["parameters"]}) +{offset}'))
        parts += [text for _, _, text in sorted(own)]
    return zlib.crc32('\n'.join(parts).encode('utf-8'))


def write_hash(classes, files):
    lines = ['// EngineTypesLayout.h', '//',
             "// A checksum of the engine types' layout (generate_engine_types.py: layout_hash). An extension compiles the",
             '// layout in through the SDK and engine-protocol.dll has its own: the SDK refuses to start an extension whose',
             "// checksum is not the running engine-protocol.dll's (EngineProtocolApi::engineTypesHash), as its fields would",
             '// be read at other offsets.', '//', BANNER, '#pragma once', '', '#include <cstdint>', '',
             'namespace EngineTypes', '{', f'    inline constexpr std::uint32_t layoutHash = 0x{layout_hash(classes, files):08X};',
             '}', '']
    return Path('EngineTypesLayout.h'), '\n'.join(lines)


def generate():
    schema = tomllib.loads(SCHEMA.read_text(encoding='utf-8'))
    files = {path.name: tomllib.loads(path.read_text(encoding='utf-8')) for path in sorted(DATA.glob('*.toml'))}
    if not files:
        raise SchemaError(f'no data files in {DATA}')
    classes = {}
    for info in schema['class']:
        if info['name'] in classes:
            raise SchemaError(f'class {info["name"]!r} listed twice')
        classes[info['name']] = info
    check_addresses(classes, files)
    written = {}
    for name in classes:
        path, text = write_class(classes, files, name)
        if path in written:
            raise SchemaError(f'{name}: its header {path.as_posix()} is another class\'s; one class per header')
        written[path] = text
    written.update([write_table(classes, files), write_hash(classes, files), write_addresses(classes)])
    return {path: text.replace('\n', '\r\n') for path, text in written.items()}


def main():
    check = '--check' in sys.argv[1:]
    try:
        written = generate()
    except SchemaError as error:
        print(f'engine types: {error}', file=sys.stderr)
        return 1
    stale = []
    for path, text in written.items():
        target = OUTPUT / path
        current = target.read_bytes().decode('utf-8') if target.exists() else None
        # a checkout has LF or CRLF line ends (git's core.autocrlf, .gitattributes): only the text counts
        if current is not None and current.replace('\r\n', '\n') == text.replace('\r\n', '\n'):
            continue
        if check:
            stale.append(path.as_posix())
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(text.encode('utf-8'))
        print(f'written {target}')
    known = {OUTPUT / path for path in written} | {OUTPUT / 'EngineTypes.h'}
    leftovers = [path for path in OUTPUT.rglob('*') if path.is_file() and path not in known]
    if check and (stale or leftovers):
        for path in stale:
            print(f'engine types: {path} is not what schema.toml and the data files make; run '
                  f'src/engine-types/generate_engine_types.py', file=sys.stderr)
        for path in leftovers:
            print(f'engine types: {path} is no class of schema.toml any more; remove it', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    # a field's padding and its static_assert follow the offsets: one overlap, one gap
    sample = {'A': {'name': 'A', 'source': 'x\\A.cpp', 'fields': [
        {'name': 'a', 'key': 's.a', 'type': 'std::int32_t'}, {'name': 'b', 'key': 's.b', 'type': 'float', 'count': 2}]}}
    assert '[0x8];' in write_class(sample, {'f': {'s': {'a': 8, 'b': {'value': 0xC}}}}, 'A')[1]
    try:
        layout(sample, {'f': {'s': {'a': 8, 'b': 10}}}, 'A')
        raise AssertionError('an overlap passed')
    except SchemaError:
        pass
    # a derived class: its base's fields not repeated, its own padded from the base's end; one inside the base refused
    sample['B'] = {'name': 'B', 'source': 'x\\B.cpp', 'base': 'A', 'fields': [{'name': 'c', 'key': 's.c', 'type': 'std::uint8_t'}]}
    derived = write_class(sample, {'f': {'s': {'a': 8, 'b': 0xC, 'c': 0x20}}}, 'B')[1]
    assert 'struct B : A' in derived and 'unknown14[0xC];' in derived and ' a;' not in derived
    # the checksum does not follow schema.toml's order
    reordered = {'B': sample['B'], 'A': dict(sample['A'], fields=sample['A']['fields'][::-1])}
    data = {'f': {'s': {'a': 8, 'b': 0xC, 'c': 0x20}}}
    assert layout_hash(sample, data) == layout_hash(reordered, data)
    try:
        write_class(sample, {'f': {'s': {'a': 8, 'b': 0xC, 'c': 0x10}}}, 'B')
        raise AssertionError('a field inside the base passed')
    except SchemaError:
        pass
    assert literal(-1) == '-0x1' and literal(255) == '0xFF'
    sys.exit(main())
