# BB10/QNX adaptation scripts and host tests

`scripts/build-retroarch-136.sh` is the BB10/QNX RetroArch frontend build
entry point.  LFS64 (`-D_FILE_OFFSET_BITS=64`) is enabled by default for all
BB10/QNX build types; a normal release build does not need a special variant.

## Build variants

| Variant | Source default | LFS64 | Notes |
|---|---|---:|---|
| `release` (also no argument) | current checkout | ON | Canonical production build; installs `out/cores/RetroArch` |
| `release-lfs64` | current checkout | ON | Compatibility alias for `release` (identical flags/output) |
| `off64` | current checkout / legacy snapshot | ON | Legacy LFS64-on alias, legacy output path |
| `off32` / `--no-lfs64` | current checkout / legacy snapshot | OFF | Diagnostic only; `release_eligible=no`, never installs production core |
| `both` | selected snapshot | off32 + release | Legacy diagnostic pair |

The build runs a target compile check before compiling `griffin.c` when LFS64
is enabled, requiring `__OFF_BITS__ == 64` and `sizeof(off_t) == 8`.
`BUILD-INFO.txt` records `requested_variant`, canonical `variant`,
`build_type`, `lfs64_default`, `lfs64_enabled`, `lfs64_config`,
`lfs64_abi_check`, `release_eligible`, and `extra_cflags`.

Normal root builds reject the diagnostic `off32`/no-LFS64 variant before
packaging a BAR; release manifests also reject it.  See
`tests/code-fixes/test-build-defaults.sh` for the host regression.

## QNX frontend lifecycle ownership

- Application lifetime: Screen context, Screen window, Screen event
  registration, and Navigator event registration.  Driver reinitialization
  (content load, Java `SET_SYSTEM_AV_INFO`, or repeated driver cycles) keeps
  these alive.
- Driver lifetime: EGL display/context/surface and per-driver data.  These are
  destroyed and recreated on each graphics context reinit.
- Init failure: only resources created by the failed initialization are
  released; a failed reinit leaves the existing application window/events
  intact and recoverable.
- Final application exit: after the video driver has released EGL resources,
  `frontend_qnx_shutdown()` calls `gfx_ctx_qnx_platform_shutdown()` to destroy
  the Screen window, stop Screen/Navigator events, and destroy the Screen
  context once, then calls `bps_shutdown()`.

QNX `NAVIGATOR_EXIT` handling remains active in `input/drivers/qnx_input.c`;
only real system exit events set the application shutdown flag.

## Host and build gates

```sh
# Run from the root of a RetroArch checkout/worktree:
sh tests/qnx/run_host_regressions.sh

# LFS64 default/alias/diagnostic build-script regression:
sh bb10-adapt/tests/code-fixes/test-build-defaults.sh
```

`tests/qnx/run_host_regressions.sh` builds the host tests with
`-fsanitize=address,undefined` and exercises `qnx_ctx.c`, `qnx_input.c`, and
`platform_qnx.c` directly with QNX API test doubles.  The root repository's
`tools/build/run-host-gates.sh` invokes both this suite and the root LFS64
configuration tests from `./build.sh check`, `./build.sh build`, and
`./build.sh test`.

## LFS64 completion record

LFS64 is complete and default-on for BB10/QNX.  Existing device evidence for
LFS64 file APIs remains valid.  Opening a >2 GiB ROM on Q10 is a legacy
deferred item (`LEGACY_DEFERRED_NOT_REQUIRED`) and is not a completion gate.
