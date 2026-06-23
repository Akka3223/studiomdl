![studiomdl][studiomdl_banner]

## Overview

studiomdl compiles [Studio Model Data][SMD] from [QC files][QC] to a [model file][MDL].

This is a cross-platform compatible version of [studiomdl][studiomdl_wiki] for Half-Life (GoldSrc).

## Prerequisites

- `gcc` or `clang`

## Installing & Building

Clone this project.

```sh
git clone https://github.com/fnky/studiomdl.git
cd studiomdl
```

```sh
make
make install # optional
```

You can set architecture (default `-m32`), compiler (default `gcc`) and install path (default `/usr/local/bin`) as well as user flags for custom C flags.


```sh
make CC=clang ARCH=-m64 INSTALL_PATH=/usr/bin USER_FLAGS="-O3 -march=native"
```

### Windows Build With Chocolatey

From an elevated PowerShell:

```powershell
choco install mingw make
refreshenv
```

Then build from the project directory:

```powershell
cd studiomdl
gcc -dumpmachine
make clean TARGET_SYSTEM=Windows ARCH=-m64
make TARGET_SYSTEM=Windows ARCH=-m64
```

For `ARCH=-m64`, `gcc -dumpmachine` should print `x86_64-w64-mingw32`.
The executable is written to `build\bin-x86_64\studiomdl.exe`.

For a 32-bit Windows build, use `ARCH=-m32` with an `i686-w64-mingw32`
toolchain.

## Usage

```sh
studiomdl [options] <QC file>
```

### Bodygroup Base Override

This build supports a small QC extension for synchronized split bodygroups:

```qc
$bodygroup "knife_part_1"
{
  base 1
  studio "skin_001_part_1"
  studio "skin_002_part_1"
}

$bodygroup "knife_part_2"
{
  base 1
  studio "skin_001_part_2"
  studio "skin_002_part_2"
}
```

GoldSrc selects bodygroup models with `(body / base) % nummodels`. Setting the
same `base` on multiple bodygroups makes one body value select matching entries
across all of them. This is useful when a high-vertex model must be split into
multiple bodygroups, but those bodygroups should switch as one logical variant.

`bodybase` is accepted as an alias for `base`.

#### Options

<dl>
  <dt><code>-t</code></dt>
  <dd>texture</dd>

  <dt><code>-r</code></dt>
  <dd>tag reversed</dd>

  <dt><code>-n</code></dt>
  <dd>tag bad normals</dd>

  <dt><code>-f</code></dt>
  <dd>flip all triangles</dd>

  <dt><code>-a</code></dt>
  <dd>normal blend angle</dd>

  <dt><code>-h</code></dt>
  <dd>dump hboxes</dd>

  <dt><code>-i</code></dt>
  <dd>ignore warnings</dd>

  <dt><code>-g size</code></dt>
  <dd>max sequencegroup size</dd>
</dl>

> Note: Your QC and SMD files has to use `LF` (Unix) line-endings in order to work.

## Contribute

See the [guidelines for contributing][].

## License

[Half Life 1 SDK LICENSE](LICENSE)

[SMD]: https://developer.valvesoftware.com/wiki/Studio_Model_Data
[QC]: https://developer.valvesoftware.com/wiki/QC
[MDL]: https://developer.valvesoftware.com/wiki/Model
[studiomdl_wiki]: https://developer.valvesoftware.com/wiki/Studiomdl
[guidelines for contributing]: https://github.com/fnky/studiomdl/blob/master/CONTRIBUTING.md
[studiomdl_banner]: https://raw.githubusercontent.com/fnky/studiomdl/master/img/banner.png
