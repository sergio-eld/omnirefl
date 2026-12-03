"""Summarize Google Benchmark's repeated protobuf_compare measurements."""

import argparse
import json
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('results', type=Path,
                    help='protobuf_benchmark results.json')
arguments = parser.parse_args()
measurements = json.loads(arguments.results.read_text())['benchmarks']
for row in measurements:
    if row.get('error_occurred'):
        raise SystemExit(row['error_message'])
statistics = {
    (row['run_name'], row['aggregate_name']): row
    for row in measurements if row.get('run_type') == 'aggregate'
}
cases = sorted({
    name.rsplit('/', 1)[0] for name, aggregate in statistics
    if aggregate == 'median'
    and (name.rsplit('/', 1)[0] + '/google', 'median') in statistics
    and (name.rsplit('/', 1)[0] + '/omnirefl', 'median') in statistics
})
if not cases:
    raise SystemExit('No repeated Google/Omnirefl pairs found.')

print(f'{"case":32} {"Google ns":>11} {"Omni ns":>11} '
      f'{"% Google":>9} {"CV Google/Omni":>16}')
scales = {'ns': 1, 'us': 1000, 'ms': 1000000, 's': 1000000000}
for case in cases:
    medians = [statistics[case + '/' + implementation, 'median']
               for implementation in ['google', 'omnirefl']]
    times = [row['cpu_time'] * scales[row['time_unit']] for row in medians]
    variation = [100 * statistics[case + '/' + implementation, 'cv']['cpu_time']
                 for implementation in ['google', 'omnirefl']]
    print(f'{case:32} {times[0]:11.1f} {times[1]:11.1f} '
          f'{100 * times[1] / times[0]:8.1f}% '
          f'{variation[0]:6.1f}%/{variation[1]:5.1f}%')
