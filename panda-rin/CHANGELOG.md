# Changelog

## 0.3
- Panda now lives inside the rinlang repository (`panda-rin/`); it builds against `app/src/main/cpp` and `compiler/rinc.cpp` — no engine copy.
- **`.PANDALIKE`**: required marker file at every project root (`format=1`, `targets=deb,terminal`). Missing/invalid → commands refuse; `panda init` creates it for old projects. See `docs/PANDALIKE.md`.
- Targets: `deb` gates `panda deb`; `terminal` gates `panda term` and RinStudio terminal execution. `.PANDALIKE` is packaged into the .deb.
- New `panda term [args]`: runs the app the way RinStudio's terminal does, through `app/src/main/assets/panda/panda_app_shim.rin` (single copy shared with RinStudio) (app_* API in pure rin).
- New templates: `terminal` (runs in RinStudio terminal) and `linux` (build-only).
- RinStudio: project types **Linux app** (build-only, never run) and **Terminal app**; *Export Linux app (.deb)*; `panda run|list` in the terminal. See `docs/RINSTUDIO.md`.

## 0.2
- `panda deb --mode script`: architecture-independent (`all`) package without an executable; launcher runs `panda app-run`.
- `panda app-run DATADIR [args]`: runs an installed script-mode app from `panda-app.conf`.
- `panda deb --dry-run`, `panda templates`; `panda check` now lints `Panda.toml` (missing icon, entry outside include, categories, license).
- `build.mode` accepts `script`.
- Rin Studio: new **Linux app** project type with its own `Panda.toml`, and *Export Linux app (.deb)* (build only, no running).
- Tests cover script mode, `app-run`, exit codes, `--dry-run`.

## 0.1
- Initial release: new/check/build/run/deb, standalone and native modes, `.deb` writer in C++.
