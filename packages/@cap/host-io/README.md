# `@cap/host-io`

Pure-CP Strict-RAII dual-mode Host I/O abstraction for Standalone vs Capdux Container v1.1 runtimes.

## Features

- **Dual-Mode Policy (`HostIoMode`, `HostIoPolicy`)**: Cleanly switches between `Standalone` (local OS drivers enabled) and `CapduxContainer` (direct OS syscalls disabled; all host I/O routed through the 6 Dux interfaces).
- **6 Dux Capability Contracts (`DuxCapability`, `CapduxV11Endpoint`, `resolveCapduxV11Endpoint`)**:
  - `VfsDux` (`/v1/vfs/op`, dll `vfs`)
  - `ShellDux` (`/v1/shell/exec`, dll `shell`)
  - `EgressDux` (`/v1/egress/proxy`, dll `egress`)
  - `WasmDux` (`/v1/wasm/exec`, dll `wasm`)
  - `PtyDux` (`/v1/pty/op`, dll `pty`)
  - `EdgeWebDux` (`/v1/ws/hib/op`, dll `ws_hib`)
- **Virtual Shell Safety (`SAFE_VIRTUAL_SHELL_WHITELIST`, `isAllowedVirtualShellCommand`)**: Allowlist validation with host path-traversal rejection (`/etc/`, `/proc/`, `/sys/`, `..`, `rm -rf /`).
- **Wire Protocol JSON Builders**: Pure Strict-RAII `OwnedBytes` constructors (`formatVfsOpJson`, `formatShellExecJson`, `formatEgressProxyJson`, `formatWasmExecJson`, `formatPtyOpJson`, `formatWsHibOpJson`, `formatHostIoCapabilitiesJson`).

## Usage

```cp
import {
    HostIoMode,
    DuxCapability,
    HostIoPolicy,
    resolveCapduxV11Endpoint,
    isAllowedVirtualShellCommand,
    formatVfsOpJson,
    formatShellExecJson,
    formatEgressProxyJson,
    formatWasmExecJson,
    formatPtyOpJson,
    formatWsHibOpJson,
    formatHostIoCapabilitiesJson,
} from "@cap/host-io";
```
