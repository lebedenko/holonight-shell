#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the repository's acceptance entry point in its pinned Docker image."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]


def run(*args, **kwargs):
    print('+', ' '.join(map(str, args)), flush=True)
    return subprocess.run(list(map(str, args)), check=True, **kwargs)


def snapshot(source, target, pinned_submodules=False):
    """Copy current tracked and unignored files, including edits, without host builds."""
    target.mkdir(parents=True)
    names = subprocess.check_output(['git', '-C', str(source), 'ls-files', '-z',
                                     '--cached', '--others', '--exclude-standard']).split(b'\0')
    for raw in set(names) - {b''}:
        path = Path(os.fsdecode(raw))
        original = source / path
        if original.is_file() or original.is_symlink():
            destination = target / path
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(original, destination, follow_symlinks=False)
    submodules = []
    if (source / '.gitmodules').exists():
        links = subprocess.check_output(['git', '-C', str(source), 'ls-tree', 'HEAD'], text=True)
        for line in links.splitlines():
            mode, kind, revision, name = line.split()
            if mode != '160000':
                continue
            submodules.append((name, revision))
            if pinned_submodules:
                child = target / name
                child.mkdir()
                archive = subprocess.Popen(['git', '-C', str(source / name), 'archive', revision], stdout=subprocess.PIPE)
                result = subprocess.run(['tar', '-x', '-C', str(child)], stdin=archive.stdout)
                archive.stdout.close()
                if archive.wait() or result.returncode:
                    raise RuntimeError(f'Initialize umbrella gitlink {name} at {revision}')
                run('git', 'init', '-q', child)
                run('git', '-C', child, 'add', '-A', '--force')
            else:
                snapshot(source / name, target / name)
    # A local index supports source inventories and REUSE without mounting host .git.
    run('git', 'init', '-q', target)
    run('git', '-C', target, 'add', '-A', '--force', '--', '.', *(f':(exclude){name}' for name, _ in submodules))
    for name, revision in submodules:
        run('git', '-C', target, 'update-index', '--add', '--cacheinfo', f'160000,{revision},{name}')


def providers(destination, siblings):
    cache = ROOT / 'build/sources'
    cache.mkdir(parents=True, exist_ok=True)
    for provider in json.loads((ROOT / 'scripts/ci/providers.json').read_text()):
        name, revision = provider['name'], provider['revision']
        print(f'Provider: {name} {revision}' if not siblings else f'Provider: {name} (current sibling)', flush=True)
        if not re.fullmatch(r'[a-z0-9-]+', name) or not re.fullmatch(r'[0-9a-f]{40}', revision):
            raise ValueError('Provider names and full source revisions are required')
        if siblings:
            print(f'Using current sibling checkout: {siblings / name}', flush=True)
            snapshot(siblings / name, destination / name)
        else:
            checkout = cache / f'{name}-{revision}'
            if not checkout.exists():
                temporary = Path(tempfile.mkdtemp(prefix=name + '-', dir=cache))
                run('git', 'init', '-q', temporary)
                run('git', '-C', temporary, 'fetch', '--depth=1',
                    f'https://github.com/lebedenko/{name}.git', revision)
                run('git', '-C', temporary, 'checkout', '--detach', 'FETCH_HEAD')
                temporary.rename(checkout)
            actual = subprocess.check_output(['git', '-C', str(checkout), 'rev-parse', 'HEAD'], text=True).strip()
            if actual != revision:
                raise ValueError(f'Wrong cached source revision for {name}: {actual}')
            # Export committed content; local edits in the source cache never enter acceptance.
            exported = destination / name
            exported.mkdir(parents=True)
            archive = subprocess.Popen(['git', '-C', str(checkout), 'archive', revision], stdout=subprocess.PIPE)
            result = subprocess.run(['tar', '-x', '-C', str(exported)], stdin=archive.stdout)
            archive.stdout.close()
            if archive.wait() or result.returncode:
                raise RuntimeError(f'Cannot export {name}')


def git_state(source):
    return {
        'revision': subprocess.check_output(['git', '-C', str(source), 'rev-parse', 'HEAD'], text=True).strip(),
        'dirty': bool(subprocess.check_output(['git', '-C', str(source), 'status', '--porcelain'])),
    }


def compile_databases(work):
    build = work / 'source/build'
    required = [build / name for name in ('dev/compile_commands.json', 'package-consumer/compile_commands.json')]
    if not all(path.is_file() for path in required):
        raise ValueError('Prepared build is missing Shell or installed consumer compile commands')
    databases = set(required) | set((build / 'dev').rglob('compile_commands.json'))
    return {str(path.relative_to(work)): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in sorted(databases)}


def execute(args, work, report):
    image = report['image']
    started = time.monotonic()
    if subprocess.run(['docker', 'image', 'inspect', image], stdout=subprocess.DEVNULL,
                      stderr=subprocess.DEVNULL).returncode:
        run('docker', 'pull', '--platform', 'linux/amd64', image)
    snapshot(ROOT, work / 'source', pinned_submodules=not bool(args.siblings))
    mounts = []
    if args.mode == 'clang-tidy':
        prepared = args.prepared.resolve()
        metadata = json.loads((prepared / 'report.json').read_text())
        if (metadata['result'] != 'passed' or metadata['mode'] not in {'check', 'nightly', 'integration'}
                or metadata['image'] != image or metadata['providers'] != report['providers']
                or not metadata.get('compile_databases')
                or metadata['compile_databases'] != compile_databases(prepared)):
            raise ValueError('Prepared acceptance build failed image, provider or compile database verification')
        report['prepared'] = str(prepared)
        for relative in ('source/build', 'config-prefix', 'providers'):
            path = prepared / relative
            if not path.is_dir():
                raise ValueError(f'Missing prepared directory: {path}')
            mounts += ['--mount', f'type=bind,src={path},dst=/work/{relative},readonly']
    elif args.mode in {'check', 'nightly', 'integration'}:
        (work / 'providers').mkdir()
        providers(work / 'providers', args.siblings.resolve() if args.siblings else None)
    report['preparation_seconds'] = round(time.monotonic() - started, 3)
    (work / 'passwd').write_text(f'root:x:0:0:root:/root:/bin/bash\nalpm:x:979:979:Arch Linux Package Management:/:/usr/bin/nologin\nci:x:{os.getuid()}:{os.getgid()}:CI:/work/home:/bin/bash\nnobody:x:65534:65534:nobody:/:/usr/bin/nologin\n')
    (work / 'group').write_text(f'root:x:0:\nalpm:x:979:\nci:x:{os.getgid()}:\nnobody:x:65534:\n')
    command = ['docker', 'run' , '--rm', '--platform', 'linux/amd64', '--network=none',
               '--user', f'{os.getuid()}:{os.getgid()}',
               '--mount', f'type=bind,src={work},dst=/work', *mounts,
               '--mount', f'type=bind,src={work / "passwd"},dst=/etc/passwd,readonly',
               '--mount', f'type=bind,src={work / "group"},dst=/etc/group,readonly',
               '--workdir', '/work/source', '--env', f'HOLONIGHT_CI_IMAGE={image}',
               '--env', f'JOBS={os.environ.get("JOBS", "")}',
               '--entrypoint', 'bash', image, 'scripts/ci/entry.sh', args.mode]
    for path in args.file:
        command += ['--file', str(path)]
    started = time.monotonic()
    with (work / 'acceptance.log').open('w') as log:
        process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        for line in process.stdout:
            print(line, end='', flush=True)
            log.write(line)
        status = process.wait()
    report['container_seconds'] = round(time.monotonic() - started, 3)
    if status:
        raise SystemExit(status)
    if args.mode == 'format':
        # Only copy back files changed by the formatter, preserving the caller's other edits.
        changed = subprocess.check_output(['git', '-C', str(work / 'source'), 'diff', '--name-only', '-z'])
        for raw in changed.split(b'\0'):
            if raw:
                path = Path(os.fsdecode(raw))
                shutil.copy2(work / 'source' / path, ROOT / path)
    if args.mode == 'integration' and (ROOT / 'scripts/ci/runtime.py').exists():
        run('python3', ROOT / 'scripts/ci/runtime.py', image, work)

    if args.mode in {'check', 'nightly', 'integration'}:
        report['compile_databases'] = compile_databases(work)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['check', 'nightly', 'quick', 'integration', 'format', 'clang-tidy'],
                        default='check', nargs='?')
    parser.add_argument('--siblings', type=Path, help='Explicitly test current provider checkouts, including edits')
    parser.add_argument('--prepared', type=Path, help='Successful pinned acceptance run directory for clang-tidy')
    parser.add_argument('--file', action='append', type=Path, default=[], help='Source path relative to Shell')
    parser.add_argument('--reuse', action='store_true', help='Reuse a passing clean pinned integration report')
    args = parser.parse_args()
    if args.siblings and args.mode not in {'check', 'integration'}:
        parser.error('--siblings requires check or integration')
    if bool(args.prepared) != (args.mode == 'clang-tidy') or (args.file and not args.prepared):
        parser.error('clang-tidy requires --prepared and accepts repeatable --file')
    if args.reuse and (args.mode != 'integration' or args.siblings):
        parser.error('--reuse requires pinned integration')
    image = (ROOT / 'scripts/ci/image.txt').read_text().strip()
    if not re.fullmatch(r'[^\s]+@sha256:[0-9a-f]{64}', image):
        parser.error('scripts/ci/image.txt must pin an image digest')
    output = ROOT / 'build/acceptance'
    inputs = {'mode': args.mode, 'image': image, **git_state(ROOT), 'providers': []}
    if args.mode in {'check', 'nightly', 'integration', 'clang-tidy'}:
        inputs['providers'] = json.loads((ROOT / 'scripts/ci/providers.json').read_text())
        if args.siblings:
            inputs['providers'] = [{'name': provider['name'], **git_state(args.siblings / provider['name']),
                                    'source': 'sibling'} for provider in inputs['providers']]
    if args.reuse:
        if inputs['dirty']:
            parser.error('--reuse requires a clean checkout')
        for path in sorted(output.glob('integration-*/report.json')):
            previous = json.loads(path.read_text())
            if previous.get('result') == 'passed' and all(previous.get(key) == value for key, value in inputs.items()):
                print(f'Reusing passing integration report: {path}', flush=True)
                return
    for tool in ('docker', 'git', 'tar'):
        if not shutil.which(tool):
            parser.error(f'Missing required launcher tool: {tool}')
    if os.getuid() == 0:
        parser.error('Run acceptance as an ordinary host user; permission regressions require it')
    output.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix=args.mode + '-', dir=output))
    print(f'Image: {image}\nAcceptance output: {work}', flush=True)
    report = {**inputs, 'result': 'failed', 'files': list(map(str, args.file))}
    started = time.monotonic()
    try:
        execute(args, work, report)
        report['result'] = 'passed'
    finally:
        report['elapsed_seconds'] = round(time.monotonic() - started, 3)
        phases = work / 'phases.tsv'
        report['phases'] = []
        if phases.exists():
            for line in phases.read_text().splitlines():
                phase, seconds, status = line.split('\t')
                report['phases'].append({'name': phase, 'elapsed_seconds': int(seconds), 'status': int(status)})
        (work / 'report.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        raise SystemExit(f'Acceptance failed: {error}') from error
