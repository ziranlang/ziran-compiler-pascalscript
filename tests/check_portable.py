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
                           ('division.ps', b'3/-3/3.5/3.5\nzero\n')]:
        args = ['build', fixtures / name, '--target', 'zx', '-o']
        native = work / (name + '-native.zx')
        guest = work / (name + '-portable.zx')
        run(host, *args, native)
        run(host, 'run', portable, '--', *args, guest)
        assert native.read_bytes() == guest.read_bytes(), name
        output = run(host, 'run', guest)
        assert output == expected, (name, output)
        print(name, guest.stat().st_size, 'identical bytes and expected output')
