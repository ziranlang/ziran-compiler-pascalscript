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
