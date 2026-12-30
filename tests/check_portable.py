"""Compare Pascal Script images from the current SDK host and portable compiler."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

fixtures = Path(__file__).resolve().parent
compiler = fixtures.parents[2]
sdk = compiler.parents[1]
host = sdk / 'build/ziran-compile'


def run(*args):
    return subprocess.check_output(args, cwd=sdk, env=dict(os.environ, ZIRAN_ROOT=str(sdk)))


with tempfile.TemporaryDirectory(prefix='ps-portable-') as directory:
    work = Path(directory)
    portable = work / 'compiler.zx'
    run(sys.executable, compiler / 'tools/bootstrap.py', '--languages', 'pascalscript',
        '-o', portable)
    for name, expected in [('branches.ps', b'edge\n1\n3\nfour\nedge\n'),
                           ('flow.ps', b'cleanup\n4\n'),
                           ('pointers.ps', b'empty\n42/42\n42\n'),
                           ('accessors.ps', b'42/0\ndifferent\ninvalid\n'),
                           ('classes.ps', b'42\n41\nchild\nbase\nnil\n'),
                           ('unit-external.ps', b'42\n'),
                           ('sdk/pascalscript/counters.script', b'bins=5/7\n'),
                           ('unit-main.ps', b'init\n42\nfinish\n'),
                           ('division.ps', b'3/-3/3.5/3.5\nzero\n')]:
        args = ['build', fixtures / name, '--target', 'zx', '-o']
        native = work / (Path(name).name + '-native.zx')
        guest = work / (Path(name).name + '-portable.zx')
        run(host, *args, native)
        selected = portable
        if name == 'unit-external.ps':
            # The adjacent bindings file imports counter.c. The single-language
            # compiler must refuse that dependency before creating the image.
            result = subprocess.run([host, 'run', portable, '--', *args, guest], cwd=sdk,
                                    env=dict(os.environ, ZIRAN_ROOT=str(sdk)), capture_output=True)
            assert result.returncode > 0 and not guest.exists(), result.stderr
            assert b'counter.c: this compiler has no C support' in result.stderr, result.stderr
            selected = work / 'mixed.zx'
            run(sys.executable, compiler / 'tools/bootstrap.py', '--languages', 'pascalscript,c99',
                '-o', selected)
        run(host, 'run', selected, '--', *args, guest)
        assert native.read_bytes() == guest.read_bytes(), name
        output = run(host, 'run', guest)
        assert output == expected, (name, output)
        print(name, guest.stat().st_size, 'identical bytes and expected output')
