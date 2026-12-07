// Source: npm/is-bun-module@2.0.0 (https://github.com/SunsetTechuila/is-bun-module, MIT) | Upstream LOC: 296 -> CP LOC: 256 (86.5%)
// Check Bun built-in and Bun-implemented Node.js modules with semver range verification.

const std = @import("std");
import { valid as semverValid, lt as semverLt, satisfies as semverSatisfies } from "../../semver/src/index.cp";

pub const MINIMUM_BUN_VERSION: []const u8 = "1.0.0";

pub struct ModuleSpec {
    pub name: []const u8;
    /// Empty string means unconditionally supported (`true`); otherwise a semver range (e.g. ">= 1.1.25").
    pub range: []const u8;
}

/// Core Bun bundled modules (`src/assets/bun-modules.json`).
pub const bundledBunModules = [
    ModuleSpec{ name: "bun", range: "" },
    ModuleSpec{ name: "bun:ffi", range: "" },
    ModuleSpec{ name: "bun:jsc", range: "" },
    ModuleSpec{ name: "bun:sqlite", range: "" },
    ModuleSpec{ name: "bun:test", range: "" },
    ModuleSpec{ name: "bun:wrap", range: "" },
];

/// Node.js modules implemented by Bun (`src/assets/implemented-node-modules.json`).
pub const implementedNodeModules = [
    ModuleSpec{ name: "assert", range: "" },
    ModuleSpec{ name: "assert/strict", range: "" },
    ModuleSpec{ name: "node:assert", range: "" },
    ModuleSpec{ name: "node:assert/strict", range: "" },
    ModuleSpec{ name: "async_hooks", range: "" },
    ModuleSpec{ name: "node:async_hooks", range: "" },
    ModuleSpec{ name: "async_hooks/async_context", range: "" },
    ModuleSpec{ name: "buffer", range: "" },
    ModuleSpec{ name: "node:buffer", range: "" },
    ModuleSpec{ name: "child_process", range: "" },
    ModuleSpec{ name: "node:child_process", range: "" },
    ModuleSpec{ name: "constants", range: "" },
    ModuleSpec{ name: "node:constants", range: "" },
    ModuleSpec{ name: "cluster", range: ">= 1.1.25" },
    ModuleSpec{ name: "node:cluster", range: ">= 1.1.25" },
    ModuleSpec{ name: "console", range: "" },
    ModuleSpec{ name: "node:console", range: "" },
    ModuleSpec{ name: "crypto", range: "" },
    ModuleSpec{ name: "node:crypto", range: "" },
    ModuleSpec{ name: "dgram", range: ">= 1.1.6" },
    ModuleSpec{ name: "node:dgram", range: ">= 1.1.6" },
    ModuleSpec{ name: "diagnostics_channel", range: "" },
    ModuleSpec{ name: "node:diagnostics_channel", range: "" },
    ModuleSpec{ name: "dns", range: "" },
    ModuleSpec{ name: "dns/promises", range: "" },
    ModuleSpec{ name: "node:dns", range: "" },
    ModuleSpec{ name: "node:dns/promises", range: "" },
    ModuleSpec{ name: "domain", range: "" },
    ModuleSpec{ name: "node:domain", range: "" },
    ModuleSpec{ name: "events", range: "" },
    ModuleSpec{ name: "node:events", range: "" },
    ModuleSpec{ name: "fs", range: "" },
    ModuleSpec{ name: "fs/promises", range: "" },
    ModuleSpec{ name: "node:fs", range: "" },
    ModuleSpec{ name: "node:fs/promises", range: "" },
    ModuleSpec{ name: "http", range: "" },
    ModuleSpec{ name: "node:http", range: "" },
    ModuleSpec{ name: "http2", range: ">= 1.0.13" },
    ModuleSpec{ name: "node:http2", range: ">= 1.0.13" },
    ModuleSpec{ name: "https", range: "" },
    ModuleSpec{ name: "node:https", range: "" },
    ModuleSpec{ name: "module", range: "" },
    ModuleSpec{ name: "node:module", range: "" },
    ModuleSpec{ name: "net", range: "" },
    ModuleSpec{ name: "node:net", range: "" },
    ModuleSpec{ name: "os", range: "" },
    ModuleSpec{ name: "node:os", range: "" },
    ModuleSpec{ name: "path", range: "" },
    ModuleSpec{ name: "path/posix", range: "" },
    ModuleSpec{ name: "path/win32", range: "" },
    ModuleSpec{ name: "node:path", range: "" },
    ModuleSpec{ name: "node:path/posix", range: "" },
    ModuleSpec{ name: "node:path/win32", range: "" },
    ModuleSpec{ name: "perf_hooks", range: "" },
    ModuleSpec{ name: "node:perf_hooks", range: "" },
    ModuleSpec{ name: "process", range: "" },
    ModuleSpec{ name: "node:process", range: "" },
    ModuleSpec{ name: "punycode", range: "" },
    ModuleSpec{ name: "node:punycode", range: "" },
    ModuleSpec{ name: "querystring", range: "" },
    ModuleSpec{ name: "node:querystring", range: "" },
    ModuleSpec{ name: "readline", range: "" },
    ModuleSpec{ name: "readline/promises", range: "" },
    ModuleSpec{ name: "node:readline", range: "" },
    ModuleSpec{ name: "node:readline/promises", range: "" },
    ModuleSpec{ name: "stream", range: "" },
    ModuleSpec{ name: "stream/consumers", range: "" },
    ModuleSpec{ name: "stream/promises", range: "" },
    ModuleSpec{ name: "stream/web", range: "" },
    ModuleSpec{ name: "node:stream", range: "" },
    ModuleSpec{ name: "node:stream/consumers", range: "" },
    ModuleSpec{ name: "node:stream/promises", range: "" },
    ModuleSpec{ name: "node:stream/web", range: "" },
    ModuleSpec{ name: "string_decoder", range: "" },
    ModuleSpec{ name: "node:string_decoder", range: "" },
    ModuleSpec{ name: "sys", range: "" },
    ModuleSpec{ name: "node:sys", range: "" },
    ModuleSpec{ name: "timers", range: "" },
    ModuleSpec{ name: "timers/promises", range: "" },
    ModuleSpec{ name: "node:timers", range: "" },
    ModuleSpec{ name: "node:timers/promises", range: "" },
    ModuleSpec{ name: "tls", range: "" },
    ModuleSpec{ name: "node:tls", range: "" },
    ModuleSpec{ name: "tty", range: "" },
    ModuleSpec{ name: "node:tty", range: "" },
    ModuleSpec{ name: "url", range: "" },
    ModuleSpec{ name: "node:url", range: "" },
    ModuleSpec{ name: "util", range: "" },
    ModuleSpec{ name: "util/types", range: "" },
    ModuleSpec{ name: "node:util", range: "" },
    ModuleSpec{ name: "node:util/types", range: "" },
    ModuleSpec{ name: "v8", range: "" },
    ModuleSpec{ name: "node:v8", range: "" },
    ModuleSpec{ name: "vm", range: "" },
    ModuleSpec{ name: "node:vm", range: "" },
    ModuleSpec{ name: "wasi", range: "" },
    ModuleSpec{ name: "node:wasi", range: "" },
    ModuleSpec{ name: "worker_threads", range: "" },
    ModuleSpec{ name: "node:worker_threads", range: "" },
    ModuleSpec{ name: "zlib", range: "" },
    ModuleSpec{ name: "node:zlib", range: "" },
    ModuleSpec{ name: "node:test", range: ">=1.2.6" },
];

/// Validate and normalize a Bun version string ("latest" -> "999.999.999").
pub fn toSemVerStringified(input: []const u8): ![]const u8 {
    if (std.mem.eql(u8, input, "latest")) return "999.999.999";
    if (semverValid(input)) return input;
    return error.InvalidBunVersion;
}

/// Check if a semver version satisfies a module's version range (empty range = always true).
pub fn satisfiesVersionRange(version: []const u8, range: []const u8): bool {
    if (range.len == 0) return true;
    return semverSatisfies(version, range);
}

/// Check whether `module_name` exists in `modules` and is supported by `bun_version`.
pub fn checkModule(module_name: []const u8, modules: []const ModuleSpec, bun_version: []const u8): !bool {
    const target = try toSemVerStringified(bun_version);
    if (semverLt(target, MINIMUM_BUN_VERSION)) {
        return error.BunVersionTooOld;
    }
    for (entry of modules) {
        if (std.mem.eql(u8, entry.name, module_name)) {
            return satisfiesVersionRange(target, entry.range);
        }
    }
    return false;
}

/// Collect all module names from `modules` supported by `bun_version`.
pub fn getModules(
    allocator: std.mem.Allocator,
    modules: []const ModuleSpec,
    bun_version: []const u8,
): !std.ArrayList([]const u8) {
    const target = try toSemVerStringified(bun_version);
    if (semverLt(target, MINIMUM_BUN_VERSION)) {
        return error.BunVersionTooOld;
    }
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);
    for (entry of modules) {
        if (satisfiesVersionRange(target, entry.range)) {
            try out.append(allocator, entry.name);
        }
    }
    return out;
}

/// Return true if `module_name` is a built-in Bun module (`bun`, `bun:ffi`, `bun:sqlite`, etc.).
pub fn isBunBuiltin(module_name: []const u8, bun_version: []const u8): !bool {
    return checkModule(module_name, &bundledBunModules, bun_version);
}

/// Return true if `module_name` is a Node.js built-in implemented by Bun at `bun_version`.
pub fn isImplementedNodeModule(module_name: []const u8, bun_version: []const u8): !bool {
    return checkModule(module_name, &implementedNodeModules, bun_version);
}

/// Return true if `module_name` is either a Bun built-in or a Bun-implemented Node.js module.
pub fn isBunModule(module_name: []const u8, bun_version: []const u8): !bool {
    if (try isBunBuiltin(module_name, bun_version)) return true;
    return isImplementedNodeModule(module_name, bun_version);
}

/// Return all Bun built-in and Bun-implemented Node.js modules for `bun_version`.
pub fn getAllBunModules(
    allocator: std.mem.Allocator,
    bun_version: []const u8,
): !std.ArrayList([]const u8) {
    let out = try getModules(allocator, &bundledBunModules, bun_version);
    errdefer out.deinit(allocator);
    let node_mods = try getModules(allocator, &implementedNodeModules, bun_version);
    defer node_mods.deinit(allocator);
    try out.appendSlice(allocator, node_mods.items);
    return out;
}

/// Return all Bun built-in module names supported by `bun_version` (mirrors `dist/generic.js`).
pub fn getBunModules(
    allocator: std.mem.Allocator,
    bun_version: []const u8,
): !std.ArrayList([]const u8) {
    return getModules(allocator, &bundledBunModules, bun_version);
}

/// Return all Node.js module names implemented by Bun at `bun_version`.
pub fn getImplementedNodeModules(
    allocator: std.mem.Allocator,
    bun_version: []const u8,
): !std.ArrayList([]const u8) {
    return getModules(allocator, &implementedNodeModules, bun_version);
}

/// Look up the version requirement range for a module (`null` if unknown, `""` if always available).
pub fn getModuleVersionRange(module_name: []const u8): ([]const u8)? {
    for (entry of bundledBunModules) {
        if (std.mem.eql(u8, entry.name, module_name)) return entry.range;
    }
    for (entry of implementedNodeModules) {
        if (std.mem.eql(u8, entry.name, module_name)) return entry.range;
    }
    return null;
}

/// Return true if `module_name` has the `bun:` protocol prefix.
pub fn hasBunPrefix(module_name: []const u8): bool {
    return std.mem.startsWith(u8, module_name, "bun:");
}

/// Return true if `module_name` has the `node:` protocol prefix.
pub fn hasNodePrefix(module_name: []const u8): bool {
    return std.mem.startsWith(u8, module_name, "node:");
}

/// Count how many total modules (Bun + Node) are supported at `bun_version`.
pub fn countSupportedModules(bun_version: []const u8): !usize {
    const target = try toSemVerStringified(bun_version);
    if (semverLt(target, MINIMUM_BUN_VERSION)) return error.BunVersionTooOld;
    let count: usize = 0;
    for (entry of bundledBunModules) {
        if (satisfiesVersionRange(target, entry.range)) count += 1;
    }
    for (entry of implementedNodeModules) {
        if (satisfiesVersionRange(target, entry.range)) count += 1;
    }
    return count;
}
