"""Verify labeled transfers, cleanup and scope errors."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

fixtures = Path(__file__).resolve().parent
ziran = fixtures.parents[4] / 'ziran'


def check(*args, error=None):
    result = run([ziran, *args], capture_output=True, text=True, timeout=20)
    if error:
        assert result.returncode and error in result.stderr, result
    else:
        assert not result.returncode, result
    return result.stdout


with TemporaryDirectory(prefix='ps-flow-') as tmp:
    root = Path(tmp)
    source = fixtures / 'flow.ps'
    image = root / 'flow.zx'
    assert check('run', source) == 'cleanup\n4\n'
    check('build', source, '-o', image)
    assert check('run', image) == 'cleanup\n4\n'
    source = root / 'example.ps'
    source.write_text('var n: Integer; label A,B; begin A: B: Inc(n); WriteLn(n) end.')
    assert check('run', source) == '1\n'
    for text, error in [
        ('begin goto Missing end.', 'undeclared label'),
        ('label A; begin goto A end.', 'undefined label'),
        ('label A,a; begin end.', 'duplicate label declaration'),
        ('label 1,01; begin end.', 'duplicate label declaration'),
        ('label A; begin A: A: end.', 'duplicate label definition'),
        ('label 1.5; begin end.', 'decimal number'),
        ('label A; begin B: A: end.', 'undeclared label'),
        ('label A; procedure P; begin goto A end; begin A: P end.', 'undeclared label'),
    ]:
        source.write_text(text)
        check('run', source, error=error)
    print('flow source, image, fallthrough and diagnostics passed')
