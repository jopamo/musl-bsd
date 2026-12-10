# musl-bsd

Source libraries for programs rebuilt against Linux musl. This is an independent,
experimental repository, not a drop-in replacement for the old package. The
only implemented API is the multibyte reader. The install contains one header,
a PIC static archive, and a pkg-config file. Dynamic consumers use musl's
own linker. There is no interpreter, preload, glibc ABI, or loader to configure.

## Build and check

Use a dynamically linking musl C99 toolchain, Meson, Ninja, pkg-config,
readelf, and static libc development files. From a clean checkout:

```sh
./tools/check-release
```

The check builds in a temporary directory, runs the contract tests, stages an
install, checks its complete file list and runs static and dynamic consumers
using only the staged package. Nothing is installed on the host. For development:

```sh
meson setup build
meson test -C build --print-errorlogs
```

For a separate instrumented check with a sanitizer-capable musl compiler:

```sh
meson setup build-sanitize -Db_sanitize=address,undefined -Db_lundef=false
meson test -C build-sanitize --print-errorlogs
```

Use `<musl-bsd/mb-reader.h>` with the staged pkg-config flags.
Do not link the old and new implementations of the same symbols together.

## Reader contract

The caller owns the `FILE`, fixes `LC_CTYPE`, and gives one reader exclusive
byte access. Initialize the reader before use; don't copy or edit live state.
Only successful conversion commits the new conversion state. Pending bytes
(including the byte that exposed a malformed prefix) fit in `MB_LEN_MAX`.
The reader does not allocate or fetch another byte after it can report a result;
libc can still buffer its stream. It does not promise cancellation safety.

| Input/result | Return | What the next call sees |
| --- | --- | --- |
| Complete character, including NUL | Decoded value | Following byte |
| Clean EOF | `WEOF`, `feof` set | EOF |
| Malformed sequence or incomplete EOF | `WEOF`, `errno = EILSEQ` | Same bytes if no `invalid_byte`; otherwise first byte reported and consumed |
| Stream error at any prefix | `WEOF`, stream error and I/O errno | After `clearerr`, retry from the uncommitted prefix |

## Before extending or releasing

* The reference reader interface is in musl-bsd `5f54026`. That repository
  is not a build input.
* Grow one component at a time: allocator and formatting contracts, argument
  parsing, then traversal. Publish an interface only with ownership rules,
  failure tests, install checks and a file-level license/provenance review.
  No distribution license has been selected for this new repository yet.
* Benchmark identical verified work against the previous release implementation
  before claiming an improvement. Count construction, retry, cleanup, retained
  memory and code size; keep the simpler implementation if gains do not hold.
* Runnable target setup only so far. Broader architecture, ABI/layout, sanitizer,
  performance and downstream qualification are release work, not assumptions.
