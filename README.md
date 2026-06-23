# AnotherWay GoldSrc StudioMDL

Custom Half-Life/GoldSrc `studiomdl` for CS 1.6 viewmodels, high-variant models, and old-toolchain-unfriendly assets.

This fork keeps the classic MDL v10 QC/SMD pipeline, but adds practical extensions for synchronized split bodygroups, larger compiler-side limits, clearer diagnostics, and Windows x64 builds.

Based on [`fnky/studiomdl`](https://github.com/fnky/studiomdl).

Use this when a model still needs to run in GoldSrc, but the stock SDK compiler is getting in the way.

## Features

- Windows x64 build support with modern MinGW.
- `$bodygroup` `base` / `bodybase` override for synchronized split bodygroups.
- Up to 256 studio entries per bodygroup at compile time.
- Up to 256 output bones at compile time for runtime experiments.
- `$keepallbones` / `$keepbones` for skeleton tests and helper-bone models.
- Multi-token `$texrendermode` support.
- Raised compiler output file ceiling to `32 MiB`.
- Smart model payload reuse for repeated single-mesh texture variants.
- Parsed SMD cache for repeated `studio` entries with identical scale/reverse options.
- Better errors for malformed bodygroups, oversized output, and stock bone-risk cases.
- Safer output flow: the main `.mdl` is opened only after the build data passes size checks.

## Build

### Windows x64

Install MinGW and Make. With Chocolatey:

```powershell
choco install mingw make
refreshenv
```

Build:

```powershell
gcc -dumpmachine
make clean TARGET_SYSTEM=Windows ARCH=-m64
make TARGET_SYSTEM=Windows ARCH=-m64
```

For `ARCH=-m64`, `gcc -dumpmachine` should print a 64-bit target such as:

```text
x86_64-w64-mingw32
```

Output:

```text
build\bin-x86_64\studiomdl.exe
```

If you have more than one MinGW installed, make sure the active `gcc` and `make` come from the same toolchain before building:

```powershell
where gcc
where make
gcc -dumpmachine
```

### Linux

```sh
make
```

Optional examples:

```sh
make CC=clang ARCH=-m64
make clean
```

## Usage

```sh
studiomdl [options] file.qc
```

Useful options:

```text
-b              keep all bones, even if no vertex references them
-i              ignore warnings
-g <kilobytes>  max sequencegroup size
-a <degrees>    normal blend angle
-h              dump hitboxes
-f              flip all triangles
-r              tag reversed
-n              tag bad normals
-t <texture>    default/replacement texture
-sizereport     print section sizes and duplicate payload savings
-noreuse        disable smart model payload reuse
```

QC/SMD files should use LF line endings.

## Synchronized Bodygroups

GoldSrc chooses a bodygroup entry with:

```text
selected = (body / base) % nummodels
```

Classic compilers make each bodygroup base multiply by previous groups, which makes split models explode the body number. This fork adds a QC bodygroup `base` override so several split bodygroups can switch together with one body byte.

```qc
$bodygroup "Knife_Part_1"
{
    base 1
    studio "skin_001_part_1"
    studio "skin_002_part_1"
}

$bodygroup "Knife_Part_2"
{
    base 1
    studio "skin_001_part_2"
    studio "skin_002_part_2"
}
```

`body 0` selects both `skin_001` parts. `body 1` selects both `skin_002` parts.

`bodybase` is accepted as an alias for `base`.

This is useful when a skin has to be split into multiple meshes because of vertex limits, but all pieces should still change together:

```qc
$bodygroup "Knife_Blade"
{
    base 1
    studio "butterfly_asiimov_blade"
    studio "butterfly_fade_blade"
}

$bodygroup "Knife_Handle"
{
    base 1
    studio "butterfly_asiimov_handle"
    studio "butterfly_fade_handle"
}

$body "Hands_1" "hands1"
$body "Hands_2" "hands2"
```

In that example, body values `0` and `1` switch the knife skin pieces together while the hand bodies remain always-present bodyparts.

Keep synchronized groups in the same order. The compiler does not know that `entry 7` in one group must visually match `entry 7` in another group.

## Raised Compiler Limits

Current compiler-side limits:

```text
MAXSTUDIOMODELS      256 per bodygroup
MAXSTUDIOBONES       256 compiler output bones
MAXSTUDIOVERTS       4096 per submodel
MAXSTUDIOTRIANGLES   32768 per model
MAXSTUDIOSKINS       256
MAXSTUDIOSRCBONES    512 source bones
texture dimensions   1024 x 1024
output file ceiling  32 MiB per .mdl / T.mdl / sequence group
```

Important runtime caveats:

- Viewmodel body is still byte-sized in the normal GoldSrc path, so practical smooth body values are `0..255`.
- Stock GoldSrc client/server studio paths are safest at `128` bones. This compiler can emit up to `256`, but models above `128` are experimental unless runtime support is patched and tested.
- This compiler can emit each `.mdl`, `T.mdl`, and sequence group file up to `32 MiB`. That is not the same as a guaranteed runtime-safe size: GoldSrc caches studio models through the hunk/cache allocator, and one large contiguous allocation can fail with `Cache_TryAlloc: <size> is greater then free hunk`.
- In current testing, an approximately `18.5 MB` main `.mdl` loaded, while an approximately `27.5 MB` main `.mdl` hit the hunk/cache failure. Treat files above roughly `20 MB` as a danger zone unless tested on your target client/server setup.
- Raising compiler limits does not raise client precache limits or stock network field widths.

## Diagnostics

This fork adds clearer errors for:

- too many bodygroup entries
- malformed `$bodygroup` blocks
- unknown bodygroup options
- oversized model/resource output
- bones above the stock 128-bone runtime-safe line

Reference SMD loading also prints a short summary:

```text
studio summary: ref bones=144 verts=1234 meshes=5 first="root" last="helper_x"
bone merge: kept 144 bones from 1 reference model(s) (keep all bones enabled)
```

If the compiler refuses to write an output model, read the first error above `Compiling ... finished`. This fork tries to fail before replacing the old `.mdl`, so a stale or missing output file usually means the new build was rejected on purpose.

Use `-sizereport` to print per-section byte totals, per-model byte totals, and duplicate payload estimates:

```text
size report:
  main total 27513472 bytes
Size Saved: 123456 bytes (120.56 KiB)
output files written:
  C:\path\to\modelT.mdl (5791060 bytes)
  C:\path\to\model.mdl (27513472 bytes)
```

The first version is report-only. It estimates savings from duplicate texture payloads and same-source model payload candidates without changing the generated MDL.

When compiling a QC by absolute path, relative `$modelname` outputs are written next to that QC file. This makes Crowbar and direct CLI runs agree on where the final `.mdl` and optional `T.mdl` are placed.

By default, the writer reuses payload offsets for exact duplicate single-mesh models that only differ by texture. Each body entry still gets its own mesh header and `skinref`, but repeated vertex, normal, and triangle command data is written once. Use `-noreuse` to force the old fully expanded output for comparison or compatibility testing.

Repeated `studio` entries with the same SMD name, scale, and reverse setting are parsed once and cloned for later entries. The compiler prints a summary such as `studio cache: reused 200 parsed SMD model(s)` when this cache is used.

## Troubleshooting

### `0 KB` output or no usable `.mdl`

The compiler builds into memory first and writes the main `.mdl` only after checks pass. If output is missing, look above the final line for a real error such as too many bodygroup entries, too many bones, or an oversized resource.

### `too many studio entries`

Each `$bodygroup` can hold up to `256` entries in this fork. If you hit the limit, the model must be reorganized into fewer variants per bodygroup, multiple separate models, or a different asset layout.

### Body value jumps too far

Use `base 1` on the bodygroups that are meant to switch together. Without an explicit base, classic GoldSrc bodygroup math multiplies by the previous group size.

### Model uses more than 128 bones

The compiler can emit up to `256` bones, but stock GoldSrc is safest at `128`. Use the bone budget report to find duplicate helper chains, then remove, merge, bake, or rename bones where possible.

### Model is near the hunk/cache danger zone

Try these first:

- Use `$externaltextures` so textures go into `modelnameT.mdl`.
- Reduce texture dimensions or color variety.
- Remove duplicate geometry and hidden faces.
- Split unrelated variants into another model.
- Move effects that do not need to be in the model into sprites/entities.

## Notes For CS 1.6 Viewmodels

For server-side body selection, prefer setting the active weapon/entity body normally and sending the matching viewmodel/weapon animation path used by your mod. This compiler helps pack the assets, but it does not make the stock client accept body values above the normal byte-sized viewmodel body path.
