# Panda rin 0.2

**Panda rin** is a build tool for the rin language. It creates Linux applications
from rin source and packages them as Debian `.deb` files.

Panda itself is written **entirely in rin and C++**:

| Layer | Language | What it does |
|---|---|---|
| `rin/*.rin` | **rin** | all command logic: `new`, `check`, `build`, `run`, `deb`, TOML manifest parser, templates, dependency detection, `.desktop`/changelog/copyright generation |
| `src/cpp/*.cpp` | **C++** | the host: embeds the rin engine, exposes native functions to rin (`panda_exec`, `panda_deb`, `panda_embed`, …), writes `.deb` files itself (ar + tar + gzip + md5sums, no `dpkg-deb` needed), ELF scanning for `Depends:` |
| `engine/` | C++ (from rinlang) | the rin interpreter/compiler sources used unchanged |

## Install

    sudo apt install ./panda-rin_0.1_amd64.deb

## Quick start

    panda new hello-panda            # templates: hello (default), cli, notes
    cd hello-panda
    panda run                        # build + run
    panda deb                        # → target/deb/hello-panda_0.1.0_amd64.deb
    sudo apt install ./target/deb/hello-panda_0.1.0_amd64.deb

## Commands

| Command | Purpose |
|---|---|
| `panda new NAME [-t hello\|cli\|notes]` | new project |
| `panda init` | add `Panda.toml` to the current folder |
| `panda check` | syntax-check every `.rin` file (real rin diagnostics) |
| `panda build [--mode standalone\|native] [--strict]` | build `target/NAME` |
| `panda run [args]` | build and run |
| `panda deb [--out DIR] [--mode M] [--dry-run]` | build the `.deb` (`M` = standalone, native, script) |
| `panda templates` | list project templates |
| `panda app-run DIR [args]` | internal: run an installed script-mode app |
| `panda clean`, `info`, `doctor`, `version` | housekeeping |

## Script mode — packages for any architecture (new in 0.2)

    panda deb --mode script          # → target/deb/NAME_VERSION_all.deb  (Architecture: all)
    panda deb --mode script --dry-run   # list the package files without writing anything

The package holds **no executable**: `/usr/bin/NAME` is a two-line launcher running
`panda app-run /usr/share/NAME "$@"`, and the package depends on `panda-rin (>= 0.2)`, which runs the app.
Because nothing is compiled, the `.deb` can be built anywhere (even without `panda` — **Rin Studio** on Android
writes the very same package from a project's `Panda.toml`) and installed on any Linux architecture.
This also lifts the "host architecture only" limit below for script packages.
`panda app-run` reads `/usr/share/NAME/panda-app.conf` (`name=`, `version=`, `entry=`).

## Build modes

* **standalone** (default): the app is a self-contained executable = Panda's embedded rin runtime + your program.
  Supports the whole language (imports, files, `input()`, …) and the helper functions below. No compiler needed.
* **native**: compiles through `rinc` → C → `gcc`. Tiny (~16 KiB) binary, but only for programs `rinc` supports
  (single file, no imports, no `app_*` helpers). If `rinc`/`gcc` is missing or the program is unsupported Panda
  falls back to standalone with a warning (`--strict` makes it an error).

## Panda.toml

    [package]
    name = "my-app"                 # Debian package name: a-z 0-9 + - .
    version = "0.1.0"
    description = "One line"
    long_description = """Longer text"""
    authors = ["Me <me@example.org>"]   # first one becomes Maintainer
    license = "MIT"
    homepage = "https://example.org"
    entry = "src/main.rin"
    kind = "terminal"               # terminal | cli

    [build]
    mode = "standalone"             # standalone | native | script
    include = ["src", "assets"]     # installed to /usr/share/my-app/

    [desktop]                       # menu entry (.desktop + icon)
    enable = true
    name = "My App"
    categories = "Utility;"
    icon = "assets/icon.svg"        # .svg or .png

    [deb]
    depends = []                    # extra; libc6 (>= X) is detected from the binary
    recommends = []
    files = ["extra/my.conf:/etc/my-app.conf"]   # source:/absolute/destination

## Functions available to your apps (standalone mode)

`app_args()`, `app_name()`, `app_version()`, `app_data_dir()`, `app_config_dir()`,
`app_write(rel, text)`, `app_read(rel)`, `app_exists(rel)` (per-user files in `~/.local/share/NAME`),
`app_asset(rel)`, `app_asset_read(rel)` (installed files under `/usr/share/NAME`).
`import`/`readFile` paths are relative to the installed data dir (`/usr/share/NAME`), the same layout as the project root.

## Build Panda from source

Requirements: `g++` ≥ 13 (C++23), `make`, zlib headers (`libz-dev`).

    make            # build/panda + build/rinc   (first build takes several minutes)
    make test       # end-to-end test
    make deb        # dist/panda-rin_0.2_<arch>.deb

## Rin Studio integration

Rin Studio (Android) has a **Linux app** project type. Such a project has its own `Panda.toml` (plus `src/main.rin`,
`assets/icon.svg`) and is exported from *More → Export Linux app (.deb)* — **build only, never run** on the phone.
The exporter produces exactly the script-mode package described above.

## Limitations (0.2)

* standalone/native builds target the host architecture only (use `--mode script` for architecture-independent packages). The `libc6` dependency is the highest glibc symbol
  version the binary uses, so build on the oldest distribution you want to support.
* Apps are terminal/CLI programs; rin has no native desktop GUI toolkit on Linux yet.
* `print` output inside a running top-level statement is shown when that statement finishes (engine behaviour).

## 0.3 — inside rinlang
Panda is a tool of the rinlang repository (`panda-rin/`), not a separate project. Every project carries a required
[`.PANDALIKE`](docs/PANDALIKE.md) file (`targets=deb,terminal`). `panda term` runs an app the way RinStudio's terminal does;
templates `terminal` and `linux` were added. RinStudio integration: [docs/RINSTUDIO.md](docs/RINSTUDIO.md).
