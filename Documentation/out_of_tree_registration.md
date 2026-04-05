# Out-of-tree registration and discovery (CMake)

This document describes a lightweight multi-repository registration workflow.

## Goal

Allow NuttX, apps, boards, drivers, and project code to live in different
directories/disks and still be discovered by CMake cleanly.

## 1) Register repository paths (path-only)

Registration is based on local path only (no mandatory commit hash).

Register a NuttX instance:

```bash
python tools/register-nuttx.py nuttx_v1 --path E:/nuttx_workspace/nuttx --label main
```

Register an apps instance:

```bash
python tools/register-apps.py apps_v1 --path E:/nuttx_workspace/apps
# or:
# python tools/register-nuttx.py apps_v1 --kind apps --path E:/nuttx_workspace/apps
```

Metadata is stored under a centralized registry root:

- Windows: `%LOCALAPPDATA%/NuttX/registry`
- Linux/macOS: `$XDG_DATA_HOME/nuttx/registry` or `~/.local/share/nuttx/registry`

Custom root can be provided with `--registry-root` or env `NUTTX_REGISTRY_HOME`.

## 2) CMake discovery

The registration script generates `<name>Config.cmake` and writes a CMake user
package registry entry by default. Then a user project can do:

```cmake
find_package(nuttx_v1 REQUIRED CONFIG)
```

An optional module-mode helper is available:

```cmake
find_package(NuttX REQUIRED COMPONENTS nuttx_v1)
```

## 3) Board/apps/external/drivers out-of-tree selection

When `find_package(nuttx_v1 CONFIG)` succeeds, helper APIs are available via
`cmake/NuttXOutOfTree.cmake`:

- `board_set(<path>)`
- `apps_set(<path>)`
- `external_set(<path>)`
- `drivers_platform_set(<path>)`
- `nuttx_overlay_add(<path>)`

`board_set()` accepts either official board directories or custom board paths.

## 4) NuttX cmake integration points

NuttX now honors optional cache vars:

- `NUTTX_EXTERNAL_DIR`
- `NUTTX_DRIVERS_PLATFORM_DIR`

And propagates them to Kconfig environment:

- `EXTERNALDIR`
- `DRIVERS_PLATFORM_DIR`

If `NUTTX_EXTERNAL_DIR/CMakeLists.txt` exists, it is added as an extra CMake
subdirectory.
