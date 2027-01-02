# Ziran Pascal Script frontend

The [Ziran compiler](https://git.waozi.xyz/ziran/ziran-compiler) pins this
repository at `frontends/pascalscript`. Build from that directory with the matching
compiler headers and the SDK dependencies listed in the compiler's `sdk.lock.json`.

```sh
make SDK=/absolute/path/to/ziran JOBS=1
make check SDK=/absolute/path/to/ziran JOBS=1
```

`package.py` declares the source files, exported symbols, required frontends
and supported core interface. The build produces `libziran-pascalscript.a`. The
check compiles the programs in `tests/`, validates their ZX images and checks
their output. Rebuild the archive when the compiler headers change.

## Language checks

From the compiler root, run `python3 frontends/pascalscript/tests/check.py`
for source, image and diagnostic checks. `tests/units.py` covers unit scopes,
initialization and finalization order, and exported symbols. `tests/flow.py`
checks named and numeric labels, jumps and cleanup. `tests/check_portable.py`
compares native and portable compiler output byte for byte. The portable
`pascalscript` selection uses precompiled SDK libraries. Select
`pascalscript,c99` when a host binding imports C source directly.

`uses` imports interface declarations from neighboring `.ps`, `.pas` or
`.script` units. Use `in 'relative/path.ps'` for an explicit path. External
routines resolve through the entry script's `.bindings` descriptor. See
`tests/unit-external.ps` and its descriptor for a C provider example.

`tests/classes.ps` shows inheritance, visibility, virtual dispatch and
checked casts. `tests/accessors.ps` uses getter and setter methods.
`tests/pointers.ps` shows typed pointers to variable and array cells.
Label targets belong to the outer statement list of a routine or program.

## Standard library limits

Scalar declarations use the frontend's shared numeric, string and Boolean
representations. They do not enforce native storage widths or fixed-point
currency rounding. Wide integer text conversions reject magnitudes above
9,007,199,254,740,991 to avoid silently rounding the input. `Variant` supports
empty, null and scalar values. `TVariantArray` uses ordinary dynamic array
storage. `VarArrayGet` and `VarArraySet` use zero-based indices and reject scalar
variants. `PChar` and `PAnsiChar` retain text through the first null character.
`SizeOf` reads the declared width of fixed-width scalar variables. Explicit
raises carry the procedure index and source byte location through rethrows.
`IDispatchInvoke` rejects a nil receiver before invoking a host object. Native
COM service integration requires a provider and is outside the frontend.
