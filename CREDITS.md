# Credits and provenance

## Original module

This project is a port of the **Dolby Audio Moto G Pro** Magisk module by **reiryuki**
(packages `DolbyAudio-v1.0.5` and `DolbyAudio-v1.0.6`). The original package is **not**
included in this repository. Obtain it from its own distribution channel.

- What is taken from the original package (supplied by you, never by this repository): the
  stock Dolby libraries and configuration files such as `libswdap`, `libdlbdsservice` and
  `dax-default.xml`, plus the stock APKs that are patched locally.
- 14 further files exist only in a Motorola stock ROM that ships Dolby 1.0.5. They are
  identified by SHA-256 in `docs/FILE_ORIGINS.md` and you supply them yourself with `--src`.
- What this repository adds: the AIDL effect-HAL shim (`src/`), the isolation-mode scripts,
  the independent provider/daemon classes, the Y shim source, the diff patches, `pack.py`,
  the build recipes and the documentation.

## Not in this repository

- No binaries or tuning data from Dolby Laboratories, Motorola Mobility/Lenovo, reiryuki
  or the LunarisDolby authors, and no disassembly listings of them.
- No tuning database: `dbseed.sh` creates empty tables on your device and the stock engine
  fills them from your own `dax-default.xml`.
- No signing keys.

## Third-party

- AOSP headers and generated AIDL code under `aidl-headers/`, `generated/` and `external/`:
  Apache-2.0 (see `NOTICE`).
- SQLite 3.46.0 amalgamation (public domain), used to build `dbset`.

## Licence

Our own code is Apache-2.0 (`LICENSE`). Everything else belongs to its owners. This project is
not affiliated with Dolby Laboratories, Motorola/Lenovo, reiryuki or the LunarisDolby authors.
