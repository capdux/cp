// Origin: /data/dev/capcode/src/io/hostIo.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// @cap/host-io — Pure Safe Strict-RAII CP defining 6 concise Dux host contracts
// (VfsDux, ShellDux, EgressDux, WasmDux, PtyDux, EdgeWebDux) and Capdux v1.1 wire payload builders.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes } from "cap:col";

pub enum HostIoMode: u8 {
    Standalone = 0,
    CapduxContainer = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            HostIoMode.Standalone => "standalone",
            HostIoMode.CapduxContainer => "capdux_container",
        };
    }
}

pub enum DuxCapability: u8 {
    VfsDux = 0,
    ShellDux = 1,
    EgressDux = 2,
    WasmDux = 3,
    PtyDux = 4,
    EdgeWebDux = 5,

    pub fn name(): []const u8 {
        return switch (_) {
            DuxCapability.VfsDux => "VfsDux",
            DuxCapability.ShellDux => "ShellDux",
            DuxCapability.EgressDux => "EgressDux",
            DuxCapability.WasmDux => "WasmDux",
            DuxCapability.PtyDux => "PtyDux",
            DuxCapability.EdgeWebDux => "EdgeWebDux",
        };
    }
}

/// Capability policy for a tenant runtime.
/// In `Standalone` mode, local OS drivers (`cap:fs`, `cap:shell`, POSIX PTY, `cap:agent/httpLlm`, `@cap/wamr`) are active.
/// In `CapduxContainer` mode, direct OS syscalls are disabled and all I/O routes exclusively through the 6 Dux host interfaces.
pub struct HostIoPolicy {
    pub mode: HostIoMode = HostIoMode.Standalone,
    pub allow_raw_os_syscalls: bool = true,
    pub allow_vfs_dux: bool = true,
    pub allow_shell_dux: bool = true,
    pub allow_egress_dux: bool = true,
    pub allow_wasm_dux: bool = true,
    pub allow_pty_dux: bool = true,
    pub allow_edge_web_dux: bool = true,
    pub max_vfs_bytes: u64 = 128 * 1024 * 1024,
    pub max_shell_output_bytes: usize = 65536,
    pub max_wasm_fuel: u64 = 10_000_000,
    pub max_wasm_memory_bytes: usize = 16 * 1024 * 1024,

    pub static fn standalone(): HostIoPolicy {
        return HostIoPolicy {
            mode: HostIoMode.Standalone,
            allow_raw_os_syscalls: true,
            allow_pty_dux: true,
        };
    }

    pub static fn capduxContainer(enable_pty: bool): HostIoPolicy {
        return HostIoPolicy {
            mode: HostIoMode.CapduxContainer,
            allow_raw_os_syscalls: false,
            allow_vfs_dux: true,
            allow_shell_dux: true,
            allow_egress_dux: true,
            allow_wasm_dux: true,
            allow_pty_dux: enable_pty,
            allow_edge_web_dux: true,
        };
    }

    pub fn isCapabilityEnabled(cap: DuxCapability): bool {
        return switch (cap) {
            DuxCapability.VfsDux => _.allow_vfs_dux,
            DuxCapability.ShellDux => _.allow_shell_dux,
            DuxCapability.EgressDux => _.allow_egress_dux,
            DuxCapability.WasmDux => _.allow_wasm_dux,
            DuxCapability.PtyDux => _.allow_pty_dux,
            DuxCapability.EdgeWebDux => _.allow_edge_web_dux,
        };
    }
}

/// Whitelisted virtual-disk `cap:shell` commands safe to execute against a tenant's virtual disk (`VfsDux`).
pub const SAFE_VIRTUAL_SHELL_WHITELIST: [16][]const u8 = [
    "echo", "pwd", "ls", "cat", "head", "tail", "wc", "grep",
    "find", "mkdir", "cp", "mv", "rm", "touch", "sort", "uniq",
];

/// Validates whether a shell command's leading binary is in the virtual-disk `ShellDux` allowlist
/// and contains no host-escape path traversal (`..` or `/etc`/`/proc`/`/sys`).
pub fn isAllowedVirtualShellCommand(cmd: []const u8): bool {
    if (cmd.len == 0) return false;
    // Block host-sensitive paths and shell chaining escapes
    if (std.mem.indexOf(u8, cmd, "/etc/") != null ||
        std.mem.indexOf(u8, cmd, "/proc/") != null ||
        std.mem.indexOf(u8, cmd, "/sys/") != null ||
        std.mem.indexOf(u8, cmd, "..") != null ||
        std.mem.indexOf(u8, cmd, "rm -rf /") != null)
    {
        return false;
    }

    let start: usize = 0;
    while (start < cmd.len && (cmd[start] == ' ' || cmd[start] == '\t')) : (start += 1) {}
    let end = start;
    while (end < cmd.len && cmd[end] != ' ' && cmd[end] != '\t' && cmd[end] != ';' && cmd[end] != '|') : (end += 1) {}
    const bin = cmd[start..end];
    if (bin.len == 0) return false;

    for (allowed of SAFE_VIRTUAL_SHELL_WHITELIST) {
        if (std.mem.eql(u8, bin, allowed)) return true;
    }
    return false;
}

/// Capdux v1.1 HTTP & `_.dll(module, op, json)` binding descriptor for each Dux host interface.
pub struct CapduxV11Endpoint {
    pub capability: DuxCapability,
    pub dll_module: []const u8,
    pub http_path: []const u8,
    pub stats_path: []const u8,
}

/// Resolves the production Capdux v1.1 endpoint & `_.dll(...)` module for a `DuxCapability`.
pub fn resolveCapduxV11Endpoint(cap: DuxCapability): CapduxV11Endpoint {
    return switch (cap) {
        DuxCapability.VfsDux => CapduxV11Endpoint{
            capability: DuxCapability.VfsDux,
            dll_module: "vfs",
            http_path: "/v1/vfs/op",
            stats_path: "/v1/vfs/stats",
        },
        DuxCapability.ShellDux => CapduxV11Endpoint{
            capability: DuxCapability.ShellDux,
            dll_module: "shell",
            http_path: "/v1/shell/exec",
            stats_path: "/v1/shell/stats",
        },
        DuxCapability.EgressDux => CapduxV11Endpoint{
            capability: DuxCapability.EgressDux,
            dll_module: "egress",
            http_path: "/v1/egress/proxy",
            stats_path: "/v1/egress/stats",
        },
        DuxCapability.WasmDux => CapduxV11Endpoint{
            capability: DuxCapability.WasmDux,
            dll_module: "wasm",
            http_path: "/v1/wasm/exec",
            stats_path: "/v1/wasm/stats",
        },
        DuxCapability.PtyDux => CapduxV11Endpoint{
            capability: DuxCapability.PtyDux,
            dll_module: "pty",
            http_path: "/v1/pty/op",
            stats_path: "/v1/pty/stats",
        },
        DuxCapability.EdgeWebDux => CapduxV11Endpoint{
            capability: DuxCapability.EdgeWebDux,
            dll_module: "ws_hib",
            http_path: "/v1/ws/hib/op",
            stats_path: "/v1/ws/hib/stats",
        },
    };
}

fn appendJsonEscapedStr(out: *OwnedBytes, src: []const u8) {
    for (c of src) {
        switch (c) {
            '"' => out.appendSlice("\\\"") catch {},
            '\\' => out.appendSlice("\\\\") catch {},
            '\n' => out.appendSlice("\\n") catch {},
            '\r' => out.appendSlice("\\r") catch {},
            '\t' => out.appendSlice("\\t") catch {},
            else => out.appendByte(c) catch {},
        }
    }
}

/// Formats a Capdux v1.1 `VfsDux` (`POST /v1/vfs/op` & `_.dll("vfs", op, json)`) payload.
pub fn formatVfsOpJson(
    alloc: std.mem.Allocator,
    op: []const u8,
    zone: []const u8,
    ws: []const u8,
    path: []const u8,
    content: []const u8,
): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\"op\":\"") catch {};
    appendJsonEscapedStr(*out, op);
    out.appendSlice("\",\"zone\":\"") catch {};
    appendJsonEscapedStr(*out, zone);
    out.appendSlice("\",\"ws\":\"") catch {};
    appendJsonEscapedStr(*out, ws);
    out.appendSlice("\",\"path\":\"") catch {};
    appendJsonEscapedStr(*out, path);
    if (content.len > 0) {
        out.appendSlice("\",\"content\":\"") catch {};
        appendJsonEscapedStr(*out, content);
    }
    out.appendSlice("\"}") catch {};
    return out;
}

/// Formats a Capdux v1.1 `ShellDux` (`POST /v1/shell/exec` & `_.dll("shell", "exec", json)`) payload.
pub fn formatShellExecJson(
    alloc: std.mem.Allocator,
    zone: []const u8,
    ws: []const u8,
    cmd: []const u8,
): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\"zone\":\"") catch {};
    appendJsonEscapedStr(*out, zone);
    out.appendSlice("\",\"ws\":\"") catch {};
    appendJsonEscapedStr(*out, ws);
    out.appendSlice("\",\"cmd\":\"") catch {};
    appendJsonEscapedStr(*out, cmd);
    out.appendSlice("\"}") catch {};
    return out;
}

/// Formats a Capdux v1.1 `EgressDux` (`POST /v1/egress/proxy` & `_.dll("egress", "proxy", json)`) payload.
pub fn formatEgressProxyJson(
    alloc: std.mem.Allocator,
    zone: []const u8,
    ws: []const u8,
    method: []const u8,
    url: []const u8,
    body: []const u8,
): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\"zone\":\"") catch {};
    appendJsonEscapedStr(*out, zone);
    out.appendSlice("\",\"ws\":\"") catch {};
    appendJsonEscapedStr(*out, ws);
    out.appendSlice("\",\"method\":\"") catch {};
    appendJsonEscapedStr(*out, if (method.len > 0) method else "POST");
    out.appendSlice("\",\"url\":\"") catch {};
    appendJsonEscapedStr(*out, url);
    if (body.len > 0) {
        out.appendSlice("\",\"body\":\"") catch {};
        appendJsonEscapedStr(*out, body);
    }
    out.appendSlice("\"}") catch {};
    return out;
}

/// Formats a Capdux v1.1 `WasmDux` (`POST /v1/wasm/exec` & `_.dll("wasm", "exec", json)`) payload.
pub fn formatWasmExecJson(
    alloc: std.mem.Allocator,
    zone: []const u8,
    ws: []const u8,
    wasm_path: []const u8,
    func_name: []const u8,
    args_json: []const u8,
): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\"zone\":\"") catch {};
    appendJsonEscapedStr(*out, zone);
    out.appendSlice("\",\"ws\":\"") catch {};
    appendJsonEscapedStr(*out, ws);
    out.appendSlice("\",\"wasm_path\":\"") catch {};
    appendJsonEscapedStr(*out, wasm_path);
    out.appendSlice("\",\"func\":\"") catch {};
    appendJsonEscapedStr(*out, func_name);
    out.appendSlice("\",\"args\":") catch {};
    out.appendSlice(if (args_json.len > 0) args_json else "[]") catch {};
    out.appendByte('}') catch {};
    return out;
}

/// Formats a Capdux v1.1 `PtyDux` (`POST /v1/pty/op` & `_.dll("pty", op, json)`) payload.
pub fn formatPtyOpJson(
    alloc: std.mem.Allocator,
    op: []const u8,
    zone: []const u8,
    ws: []const u8,
    session_id: u64,
    cols: u16,
    rows: u16,
): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\"op\":\"") catch {};
    appendJsonEscapedStr(*out, op);
    out.appendSlice("\",\"zone\":\"") catch {};
    appendJsonEscapedStr(*out, zone);
    out.appendSlice("\",\"ws\":\"") catch {};
    appendJsonEscapedStr(*out, ws);
    out.appendFmt("\",\"session_id\":{d},\"cols\":{d},\"rows\":{d}}}", .{ session_id, cols, rows }) catch {};
    return out;
}

/// Formats a Capdux v1.1 `EdgeWebDux` WS hibernation (`POST /v1/ws/hib/op` & `_.dll("ws_hib", op, json)`) payload.
pub fn formatWsHibOpJson(
    alloc: std.mem.Allocator,
    op: []const u8,
    zone: []const u8,
    conn_id: []const u8,
    close_code: u16,
): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\"op\":\"") catch {};
    appendJsonEscapedStr(*out, op);
    out.appendSlice("\",\"zone\":\"") catch {};
    appendJsonEscapedStr(*out, zone);
    out.appendSlice("\",\"conn_id\":\"") catch {};
    appendJsonEscapedStr(*out, conn_id);
    out.appendFmt("\",\"close_code\":{d}}}", .{close_code}) catch {};
    return out;
}

/// Serializes the active Dual-Mode HostIo capability manifest JSON for `/api/info` or diagnostics.
pub fn formatHostIoCapabilitiesJson(alloc: std.mem.Allocator, policy: HostIoPolicy): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendFmt(
        "{{\"mode\":\"{s}\",\"capduxAbi\":\"v1.1\",\"rawOsSyscalls\":{s},\"interfaces\":{{\"VfsDux\":{s},\"ShellDux\":{s},\"EgressDux\":{s},\"WasmDux\":{s},\"PtyDux\":{s},\"EdgeWebDux\":{s}}}}}",
        .{
            policy.mode.asStr(),
            if (policy.allow_raw_os_syscalls) "true" else "false",
            if (policy.allow_vfs_dux) "true" else "false",
            if (policy.allow_shell_dux) "true" else "false",
            if (policy.allow_egress_dux) "true" else "false",
            if (policy.allow_wasm_dux) "true" else "false",
            if (policy.allow_pty_dux) "true" else "false",
            if (policy.allow_edge_web_dux) "true" else "false",
        },
    ) catch {};
    return out;
}

export * from "./processHost.cp";
export * from "./fsWatch.cp";
export * from "./shellEnvDoctor.cp";
export * from "./fileLock.cp";
