"""Generate public Protobuf mapping calls for wide and nested records.

Each translation unit instantiates one direction. Nested records have four
integer fields per level and one child record; depth grows without widening
individual records or exponentially increasing their runtime size.
"""

import argparse
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('output', type=Path)
parser.add_argument('--widths', nargs='+', type=int, required=True)
parser.add_argument('--depths', nargs='+', type=int, required=True)
arguments = parser.parse_args()
if any(size <= 0 for size in arguments.widths + arguments.depths):
    parser.error('record widths and depths must be positive')


def record(name, width, child=None):
    fields = ''.join('  int m{}{{}};\n'.format(i) for i in range(width))
    if child:
        # Value-initializing the root initializes its child too. Repeating {}
        # here causes exponential default-initializer traversal in Clang even
        # for a declarations-only translation unit, obscuring mapping costs.
        fields += '  {} child;\n'.format(child)
    return 'struct {} {{\n{}}};\n'.format(name, fields)


calls = {
    'read': '''auto map(omni::compat::string_view input)
  -> omni::compat::expected<record, std::string> {
  return omni::protobuf::deserialize(omni::type_t<record>{}, input);
}
''',
    'write': '''auto map(const record &value)
  -> omni::compat::expected<std::vector<std::uint8_t>, std::string> {
  return omni::protobuf::serialize(value);
}
''',
    'schema': '''auto schema()
  -> omni::compat::expected<std::string, std::string> {
  return omni::protobuf::render_proto(omni::type_t<record>{});
}
''',
}
models = [('flat', width, record('record', width))
          for width in arguments.widths]
models += [('deep', depth,
            ''.join(record('record_{}'.format(i), 4,
                           'record_{}'.format(i - 1) if i else None)
                    for i in range(depth))
            + 'using record = record_{};\n'.format(depth - 1))
           for depth in arguments.depths]
for shape, size, model in models:
    for direction, call in calls.items():
        text = ('#include <omnirefl/protobuf.hpp>\n\n'
                'namespace workload {\n\n' + model + '\n' + call
                + '\n} // namespace workload\n')
        path = arguments.output / '{}_{}_{}.cpp'.format(shape, size, direction)
        if not path.exists() or path.read_text() != text:
            with path.open('w', newline='\n') as output:
                output.write(text)
