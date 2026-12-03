#!/usr/bin/env python3
"""Compare backend compilation of one fixed CMake workload against two source refs.

Run inside the chosen compiler container; see docs/performance-tracking.md.
The installed instrumentation tool, dependencies, workload, flags and build type
stay fixed. Only OMNI_PERF_SOURCE_DIR changes. No checkout is changed, and this
script is never invoked by CI.
"""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import platform
import shutil
import statistics
import subprocess
import sys
import tarfile
import time


def run(command, log_path, **options):
    with log_path.open('w') as log:
        process = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT,
                                 **options)
    if process.returncode:
        print('Command failed ({}); full log: {}'.format(process.returncode,
                                                        log_path), file=sys.stderr)
        print('\n'.join(log_path.read_text().splitlines()[-20:]), file=sys.stderr)
        raise SystemExit(process.returncode)


def git(repository, *arguments):
    return subprocess.check_output(
        ['git', '-c', 'safe.directory=' + str(repository), '-C', str(repository),
         *arguments])


def snapshot(repository, ref, destination, excluded):
    destination.mkdir(parents=True)
    if ref == 'WORKTREE':
        files = git(repository, 'ls-files', '-coz', '--exclude-standard').split(b'\0')
        for name in set(files) - {b''}:
            relative = Path(os.fsdecode(name))
            source = repository / relative
            if source.is_file() and excluded not in source.parents:
                (destination / relative).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(str(source), str(destination / relative))
        digest = hashlib.sha256()
        for path in sorted(destination.rglob('*')):
            if path.is_file():
                digest.update(str(path.relative_to(destination)).encode())
                digest.update(path.read_bytes())
        return (git(repository, 'rev-parse', 'HEAD').decode().strip()
                + '+worktree:' + digest.hexdigest())
    archive = git(repository, 'archive', ref)
    with tarfile.open(fileobj=io.BytesIO(archive)) as content:
        options = {'filter': 'data'} if hasattr(tarfile, 'data_filter') else {}
        content.extractall(str(destination), **options)
    return git(repository, 'rev-parse', ref).decode().strip()


def measure_windows(command):
    import ctypes
    from ctypes import wintypes

    class BasicLimits(ctypes.Structure):
        _fields_ = [('process_time', ctypes.c_int64), ('job_time', ctypes.c_int64),
                    ('flags', wintypes.DWORD), ('minimum_working', ctypes.c_size_t),
                    ('maximum_working', ctypes.c_size_t), ('active_processes', wintypes.DWORD),
                    ('affinity', ctypes.c_size_t), ('priority', wintypes.DWORD),
                    ('scheduling', wintypes.DWORD)]

    class JobLimits(ctypes.Structure):
        # IO_COUNTERS occupies six 64-bit counters before the memory fields.
        _fields_ = [('basic', BasicLimits), ('io', ctypes.c_uint64 * 6),
                    ('process_limit', ctypes.c_size_t), ('job_limit', ctypes.c_size_t),
                    ('peak_process', ctypes.c_size_t), ('peak_job', ctypes.c_size_t)]

    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel.CreateJobObjectW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR]
    kernel.CreateJobObjectW.restype = wintypes.HANDLE
    kernel.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
    kernel.SetInformationJobObject.argtypes = [
        wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
    kernel.QueryInformationJobObject.argtypes = [
        wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    job = kernel.CreateJobObjectW(None, None)
    if not job:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        # Information class 9 is JobObjectExtendedLimitInformation.
        limits = JobLimits()
        limits.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if not kernel.SetInformationJobObject(job, 9, ctypes.byref(limits),
                                              ctypes.sizeof(limits)):
            raise ctypes.WinError(ctypes.get_last_error())
        # Gate a worker before it starts the compiler. Attaching an already
        # running GCC driver races its cc1plus child and can miss its memory.
        started = time.monotonic()
        with subprocess.Popen([sys.executable, __file__, '--job-worker', *command],
                              stdin=subprocess.PIPE) as process:
            if not kernel.AssignProcessToJobObject(job, int(process._handle)):
                process.kill()
                raise ctypes.WinError(ctypes.get_last_error())
            process.stdin.write(b'\n')
            process.stdin.close()
            process.wait()
            elapsed = time.monotonic() - started
            if not kernel.QueryInformationJobObject(job, 9, ctypes.byref(limits),
                                                    ctypes.sizeof(limits), None):
                raise ctypes.WinError(ctypes.get_last_error())
            return process.returncode, elapsed, {
                'peak_memory_bytes': limits.peak_job,
                'memory_metric': 'process_tree_commit',
            }
    finally:
        kernel.CloseHandle(job)


def measure(command):
    if os.name == 'nt':
        return measure_windows(command)
    import resource
    started = time.monotonic()
    process = subprocess.run(command)
    rss = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    # macOS reports bytes; Linux reports KiB. Neither includes simultaneous
    # process-tree memory, so do not compare this metric with Windows commit.
    return process.returncode, time.monotonic() - started, {
        'peak_memory_bytes': rss if sys.platform == 'darwin' else rss * 1024,
        'memory_metric': 'rss',
    }


def compiler_output(command):
    for index, argument in enumerate(command):
        if argument in ('-o', '/Fo'):
            return Path(command[index + 1])
        if argument.startswith('/Fo'):
            return Path(argument[3:])
    return None


def launcher(arguments):
    # Measure compiler work only; reflection, linking and CMake are excluded.
    directory, label = Path(arguments[0]), arguments[1]
    command = arguments[2:]
    result, elapsed, memory = measure(command)
    output = compiler_output(command)
    record = {
        'label': label, 'command': command, 'exit': result,
        'sample': int(os.environ.get('OMNI_PERF_SAMPLE', '0')),
        'seconds': elapsed, **memory,
        'object': output.as_posix() if output else None,
        'object_bytes': output.stat().st_size if output and output.exists() else None,
    }
    directory.mkdir(parents=True, exist_ok=True)
    name = hashlib.sha256(json.dumps(command).encode()).hexdigest()[:12]
    (directory / (label + '-' + name + '-' + str(os.getpid()) + '.json')) \
        .write_text(json.dumps(record, indent=2) + '\n')
    if result < 0 and os.name != 'nt':
        print('Compiler terminated by signal {}'.format(-result),
              file=sys.stderr)
        return 128 - result
    return result


def summary(output, targets, repetitions):
    records = [json.loads(p.read_text()) for p in (output / 'raw').glob('*.json')]
    groups = {}
    for record in records:
        if record['exit']:
            continue
        if not record['object']:
            continue
        target = next((p[:-4] for p in Path(record['object']).parts
                       if p.endswith('.dir')), None)
        if target not in targets or record.get('sample', -1) < 0:
            continue
        groups.setdefault((target, record['label']), []).append(record)
    for target in targets:
        for label in ('baseline', 'current'):
            group = groups.get((target, label), [])
            samples = sorted(r['sample'] for r in group)
            if samples != list(range(repetitions)):
                raise SystemExit('Incomplete compiler measurements for {} {}: '
                                 'expected one object per sample 0..{}, got {}. '
                                 'Inspect logs and raw records in {}'.format(
                                     target, label, repetitions - 1, samples, output))
    metrics = {r['memory_metric'] for r in records if r.get('memory_metric')}
    if len(metrics) != 1:
        raise SystemExit('A comparison must use one memory metric')
    lines = ['Memory metric: {}.\n'.format(next(iter(metrics))),
             '| Target | Ref | Time, median (s) | Time CV | Peak memory (MiB) | '
             'Object (KiB) | Time / baseline |',
             '| --- | --- | ---: | ---: | ---: | ---: | ---: |']
    for (target, label), group in sorted(groups.items()):
        seconds = [r['seconds'] for r in group]
        cv = statistics.pstdev(seconds) / statistics.mean(seconds) * 100
        baseline = statistics.median(r['seconds'] for r in groups[target, 'baseline'])
        lines.append('| {} | {} | {:.3f} | {:.1f}% | {:.1f} | {:.1f} | {:.2f}x |'.format(
            target, label, statistics.median(seconds), cv,
            statistics.median(r['peak_memory_bytes'] for r in group) / 2**20,
            statistics.median(r['object_bytes'] for r in group) / 1024,
            statistics.median(seconds) / baseline))
    result = '\n'.join(lines) + '\n'
    (output / 'summary.md').write_text(result)
    print(result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', required=True, help='Git ref or source directory')
    parser.add_argument('--current', default='WORKTREE', help='Git ref, directory, or WORKTREE')
    parser.add_argument('--output', required=True, type=Path, help='New result directory')
    parser.add_argument('--package', required=True, type=Path, help='Fixed installed tool prefix')
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--std', default='20')
    parser.add_argument('--flags', default='')
    parser.add_argument('--build-type', default='Release')
    parser.add_argument('--repetitions', type=int, default=3)
    parser.add_argument('--project', type=Path,
                        default=Path(__file__).resolve().parent / 'record_shape_compile_cost')
    parser.add_argument('--targets', nargs='+', default=['flat_20_read', 'flat_160_read',
                                                       'flat_20_write', 'flat_160_write'])
    parser.add_argument('--cmake-arg', action='append', default=[])
    args = parser.parse_args()
    if args.repetitions < 2:
        parser.error('Use at least two repetitions to expose measurement noise')
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    repository = Path(__file__).resolve().parents[2]
    project = output / 'workload'
    shutil.copytree(str(args.project), str(project))
    shutil.copy2(__file__, str(output / 'compare.py'))
    metadata = vars(args).copy()
    compiler_probe = subprocess.run(
        [args.compiler] if Path(args.compiler).stem.lower() == 'cl'
        else [args.compiler, '--version'], stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, universal_newlines=True)
    metadata.update(platform=platform.uname(), compiler_version=compiler_probe.stdout,
                    python=sys.version, refs={})
    if os.name != 'nt':
        import resource
        metadata['stack_limit_bytes'] = resource.getrlimit(resource.RLIMIT_STACK)
    builds = {}
    for label, ref in [('baseline', args.baseline), ('current', args.current)]:
        source = Path(ref)
        if source.is_dir():
            source = source.resolve()
            metadata['refs'][label] = str(source)
        else:
            source = output / 'sources' / label
            metadata['refs'][label] = snapshot(repository, ref, source, output)
        build = output / label
        builds[label] = build
        command = ['cmake', '-S', str(project), '-B', str(build), '-G', 'Ninja',
                   '-DCMAKE_PREFIX_PATH=' + str(args.package.resolve()),
                   '-DCMAKE_CXX_COMPILER=' + args.compiler,
                   '-DCMAKE_CXX_STANDARD=' + args.std,
                   '-DCMAKE_CXX_FLAGS=' + args.flags,
                   '-DCMAKE_BUILD_TYPE=' + args.build_type,
                   '-DOMNI_PERF_SOURCE_DIR=' + str(source),
                   '-DCMAKE_CXX_COMPILER_LAUNCHER=' + ';'.join(
                       [sys.executable, str(output / 'compare.py'), '--launcher',
                        str(output / 'raw'), label]), *args.cmake_arg]
        print('Configuring ' + label, flush=True)
        run(command, output / (label + '-configure.log'))
    (output / 'environment.json').write_text(json.dumps(metadata, default=str, indent=2) + '\n')
    # Alternate A/B order; rebuilding only each measured object's output retains
    # the generated reflection header and dependencies between repetitions.
    for target in args.targets:
        for label, build in builds.items():
            print('Warming {} {}'.format(target, label), flush=True)
            run(['cmake', '--build', str(build), '--target', target,
                 '--parallel', '1'], output / (target + '-' + label + '-warmup.log'),
                env=dict(os.environ, OMNI_PERF_SAMPLE='-1'))
        for repetition in range(args.repetitions):
            for label in (['baseline', 'current'] if repetition % 2 == 0
                          else ['current', 'baseline']):
                build = builds[label]
                for suffix in ('.o', '.obj'):
                    for path in build.glob('**/CMakeFiles/' + target + '.dir/**/*' + suffix):
                        path.unlink()
                print('Compiling {} {} {}/{}'.format(target, label, repetition + 1,
                                                     args.repetitions), flush=True)
                run(['cmake', '--build', str(build), '--target', target,
                     '--parallel', '1'],
                    output / ('{}-{}-{}.log'.format(target, label, repetition)),
                    env=dict(os.environ, OMNI_PERF_SAMPLE=str(repetition)))
    summary(output, args.targets, args.repetitions)


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--job-worker':
        if sys.stdin.buffer.read(1) != b'\n':
            raise SystemExit('Compiler worker was not attached to its memory job')
        sys.exit(subprocess.call(sys.argv[2:]))
    sys.exit(launcher(sys.argv[2:]) if len(sys.argv) > 1 and sys.argv[1] == '--launcher'
             else main())
