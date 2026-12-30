"""Run Pascal Script unit graphs and check public and private boundaries."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

fixtures = Path(__file__).resolve().parent
ziran = fixtures.parents[4] / 'ziran'


def check(*args, error=None):
    result = run([ziran, *args], capture_output=True, text=True, timeout=120)
    if error:
        assert result.returncode and error in result.stderr, result
    else:
        assert not result.returncode, result
    return result.stdout


with TemporaryDirectory(prefix='ps-units-') as tmp:
    root = Path(tmp)
    for stem, output, symbol in [('unit-main', 'init\n42\nfinish\n', None),
                                 ('unitmath', 'init\nfinish\n', 'Advance'),
                                 ('unit-external', '42\n', 'Answer')]:
        source = fixtures / f'{stem}.ps'
        image = root / f'{stem}.zx'
        assert check('run', source) == output
        check('build', source, '-o', image)
        assert check('run', image) == output
        if symbol:
            assert symbol in check('inspect', image)
        print(stem, 'source and image passed', flush=True)

    (root / 'base.ps').write_text('''unit Base; interface const N = 42;
        implementation var secret: Integer;
        initialization WriteLn('base') finalization WriteLn('done') end.''')
    (root / 'second.pas').write_text('''unit Second; interface function Get: Integer;
        implementation uses Base; function GET: Integer; begin Result := N end;
        initialization WriteLn('second') finalization WriteLn('close') end.''')
    source = root / 'example.ps'
    source.write_text("uses Second in 'second.pas', Base; begin WriteLn(Get) end.")
    assert check('run', source) == 'base\nsecond\n42\nclose\ndone\n'
    source.write_text('library Sample; procedure Show; begin end; exports Show; begin end.')
    check('build', source, '-o', root / 'library.zx')
    assert 'Show' in check('inspect', root / 'library.zx')
    (root / 'example.ps.bindings').write_text('import Next(Integer):Integer = ./counter.c#next_tick\n')
    for text, error in [
        ('function Next(x: Boolean): Integer; external; begin end.', 'external signature mismatch'),
        ('uses Base; begin WriteLn(secret) end.', 'secret'),
        ('uses Unknown; begin end.', 'cannot open unit'),
        ('unit U; interface uses U; implementation end.', 'circular unit reference'),
        ('unit U; interface procedure A; implementation end.', 'unresolved forward'),
        ('unit U; interface procedure A(var x: Integer); implementation '
         'procedure A(x: Integer); begin end; end.', 'signature mismatch'),
        ('procedure Missing; external; begin end.', 'host binding required'),
        ('exports Missing; begin end.', 'expected routine to export'),
    ]:
        source.write_text(text)
        check('run', source, error=error)
    print('dependency order, visibility and diagnostics passed')
