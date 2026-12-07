// Source: npm/builtin-modules@5.5.0 (https://github.com/sindresorhus/builtin-modules, MIT) | Upstream LOC: 138 -> CP LOC: 158 (114.5%)

const std = @import("std");

/// Complete static list of Node.js built-in module specifiers (both `node:`-prefixed and bare),
/// matching `builtin-modules@5.5.0/builtin-modules.json`.
pub const BUILTIN_MODULES: [119][]const u8 = [
    "node:assert",
    "assert",
    "node:assert/strict",
    "assert/strict",
    "node:async_hooks",
    "async_hooks",
    "node:bench",
    "node:bench/reporters",
    "node:buffer",
    "buffer",
    "node:child_process",
    "child_process",
    "node:cluster",
    "cluster",
    "node:console",
    "console",
    "node:constants",
    "constants",
    "node:crypto",
    "crypto",
    "node:dgram",
    "dgram",
    "node:diagnostics_channel",
    "diagnostics_channel",
    "node:dns",
    "dns",
    "node:dns/promises",
    "dns/promises",
    "node:domain",
    "domain",
    "node:events",
    "events",
    "node:ffi",
    "node:fs",
    "fs",
    "node:fs/promises",
    "fs/promises",
    "node:http",
    "http",
    "node:http2",
    "http2",
    "node:https",
    "https",
    "node:inspector",
    "inspector",
    "node:inspector/promises",
    "inspector/promises",
    "node:module",
    "module",
    "node:net",
    "net",
    "node:net/promises",
    "net/promises",
    "node:os",
    "os",
    "node:path",
    "path",
    "node:path/posix",
    "path/posix",
    "node:path/win32",
    "path/win32",
    "node:perf_hooks",
    "perf_hooks",
    "node:process",
    "process",
    "node:querystring",
    "querystring",
    "node:quic",
    "node:readline",
    "readline",
    "node:readline/promises",
    "readline/promises",
    "node:repl",
    "repl",
    "node:sea",
    "node:sqlite",
    "node:stream",
    "stream",
    "node:stream/consumers",
    "stream/consumers",
    "node:stream/iter",
    "stream/iter",
    "node:stream/promises",
    "stream/promises",
    "node:stream/web",
    "stream/web",
    "node:string_decoder",
    "string_decoder",
    "node:test",
    "node:test/reporters",
    "node:timers",
    "timers",
    "node:timers/promises",
    "timers/promises",
    "node:tls",
    "tls",
    "node:trace_events",
    "trace_events",
    "node:tty",
    "tty",
    "node:url",
    "url",
    "node:util",
    "util",
    "node:util/types",
    "util/types",
    "node:v8",
    "v8",
    "node:vfs",
    "node:vm",
    "vm",
    "node:wasi",
    "wasi",
    "node:worker_threads",
    "worker_threads",
    "node:zlib",
    "zlib",
    "node:zlib/iter",
    "zlib/iter",
];

/// Returns the full slice of built-in module names (mirrors default export `builtinModules`).
pub fn builtinModules(): []const []const u8 {
    return &BUILTIN_MODULES;
}

/// Returns `true` if `name` is a known Node.js built-in module specifier (with or without `node:` prefix).
pub fn isBuiltin(name: []const u8): bool {
    let i: usize = 0;
    while (i < BUILTIN_MODULES.len) {
        if (std.mem.eql(u8, BUILTIN_MODULES[i], name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Returns `true` if `name` is a `node:`-only built-in module (cannot be imported without `node:` prefix).
pub fn isNodePrefixOnly(name: []const u8): bool {
    if (!std.mem.startsWith(u8, name, "node:")) return false;
    if (!isBuiltin(name)) return false;
    const bare = name[5..];
    return !isBuiltin(bare);
}
