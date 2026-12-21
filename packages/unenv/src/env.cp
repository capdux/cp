// packages/unenv/src/env.cp
// unenv preset composer (`env`), Node.js builtin module registry, and
// platform presets (node, nodeless, deno, cloudflare, vercel, netlify).

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const NODE_BUILTIN_MODULES: [46][]const u8 = [
    "assert",
    "assert/strict",
    "async_hooks",
    "buffer",
    "child_process",
    "cluster",
    "console",
    "constants",
    "crypto",
    "dgram",
    "diagnostics_channel",
    "dns",
    "dns/promises",
    "domain",
    "events",
    "fs",
    "fs/promises",
    "http",
    "http2",
    "https",
    "inspector",
    "module",
    "net",
    "os",
    "path",
    "path/posix",
    "path/win32",
    "perf_hooks",
    "process",
    "punycode",
    "querystring",
    "readline",
    "readline/promises",
    "repl",
    "stream",
    "stream/consumers",
    "stream/promises",
    "stream/web",
    "string_decoder",
    "timers",
    "timers/promises",
    "tls",
    "tty",
    "url",
    "util",
    "util/types",
];

pub const UNENV_IMPLEMENTED_NODE_MODULES: [19][]const u8 = [
    "async_hooks",
    "buffer",
    "crypto",
    "events",
    "fs",
    "fs/promises",
    "http",
    "net",
    "os",
    "path",
    "process",
    "stream",
    "stream/promises",
    "stream/consumers",
    "stream/web",
    "string_decoder",
    "url",
    "util",
    "util/types",
];

pub const CLOUDFLARE_NATIVE_MODULES: [12][]const u8 = [
    "async_hooks",
    "buffer",
    "crypto",
    "diagnostics_channel",
    "events",
    "path",
    "process",
    "stream",
    "stream/consumers",
    "stream/promises",
    "stream/web",
    "string_decoder",
];

pub fn isNodeBuiltin(name: []const u8): bool {
    const clean = if (std.mem.startsWith(u8, name, "node:")) name[5..] else name;
    for (m of NODE_BUILTIN_MODULES) {
        if (std.mem.eql(u8, m, clean)) return true;
    }
    return false;
}

pub fn isUnenvImplemented(name: []const u8): bool {
    const clean = if (std.mem.startsWith(u8, name, "node:")) name[5..] else name;
    for (m of UNENV_IMPLEMENTED_NODE_MODULES) {
        if (std.mem.eql(u8, m, clean)) return true;
    }
    return false;
}

pub const AliasEntry = struct {
    src_key: []u8,
    to: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.src_key); }
        unsafe { alloc.free(_.to); }
    }
};

pub const InjectEntry = struct {
    global_name: []u8,
    module_path: []u8,
    export_name: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.global_name); }
        unsafe { alloc.free(_.module_path); }
        if (e := _.export_name) unsafe { alloc.free(e); }
    }
};

pub struct Preset {
    alloc: std.mem.Allocator,
    name: []u8,
    alias: std.ArrayList(AliasEntry),
    inject: std.ArrayList(InjectEntry),
    polyfill: std.ArrayList([]u8),
    external: std.ArrayList([]u8),

    pub static fn init(alloc: std.mem.Allocator, name: []const u8): !Preset {
        return .{
            alloc: alloc,
            name: try unsafe { alloc.dupe(u8, name) },
            alias: .empty,
            inject: .empty,
            polyfill: .empty,
            external: .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.name); }
        for (*a of _.alias.items) a.deinit(_.alloc);
        _.alias.deinit(_.alloc);
        for (*inj of _.inject.items) inj.deinit(_.alloc);
        _.inject.deinit(_.alloc);
        for (p of _.polyfill.items) unsafe { _.alloc.free(p); }
        _.polyfill.deinit(_.alloc);
        for (e of _.external.items) unsafe { _.alloc.free(e); }
        _.external.deinit(_.alloc);
    }

    pub fn setAlias(*_, src_key: []const u8, to: []const u8): !void {
        for (*a of _.alias.items) {
            if (std.mem.eql(u8, a.src_key, src_key)) {
                unsafe { _.alloc.free(a.to); }
                a.to = try unsafe { _.alloc.dupe(u8, to) };
                return;
            }
        }
        const f = try unsafe { _.alloc.dupe(u8, src_key) };
        errdefer { unsafe { _.alloc.free(f); } }
        const t = try unsafe { _.alloc.dupe(u8, to) };
        try _.alias.append(_.alloc, .{ src_key: f, to: t });
    }

    pub fn getAlias(src_key: []const u8): ([]const u8)? {
        for (a of _.alias.items) {
            if (std.mem.eql(u8, a.src_key, src_key)) return a.to;
        }
        return null;
    }

    pub fn setInject(*_, global_name: []const u8, module_path: []const u8, export_name: ([]const u8)?): !void {
        for (*inj of _.inject.items) {
            if (std.mem.eql(u8, inj.global_name, global_name)) {
                unsafe { _.alloc.free(inj.module_path); }
                if (old := inj.export_name) unsafe { _.alloc.free(old); }
                inj.module_path = try unsafe { _.alloc.dupe(u8, module_path) };
                inj.export_name = if (e := export_name) try unsafe { _.alloc.dupe(u8, e) } else null;
                return;
            }
        }
        const g = try unsafe { _.alloc.dupe(u8, global_name) };
        errdefer { unsafe { _.alloc.free(g); } }
        const m = try unsafe { _.alloc.dupe(u8, module_path) };
        errdefer { unsafe { _.alloc.free(m); } }
        const e: ([]u8)? = if (en := export_name) try unsafe { _.alloc.dupe(u8, en) } else null;
        try _.inject.append(_.alloc, .{ global_name: g, module_path: m, export_name: e });
    }

    pub fn addPolyfill(*_, path: []const u8): !void {
        for (p of _.polyfill.items) {
            if (std.mem.eql(u8, p, path)) return;
        }
        try _.polyfill.append(_.alloc, try unsafe { _.alloc.dupe(u8, path) });
    }

    pub fn addExternal(*_, mod: []const u8): !void {
        for (e of _.external.items) {
            if (std.mem.eql(u8, e, mod)) return;
        }
        try _.external.append(_.alloc, try unsafe { _.alloc.dupe(u8, mod) });
    }

    pub fn isExternal(mod: []const u8): bool {
        for (e of _.external.items) {
            if (std.mem.eql(u8, e, mod)) return true;
        }
        return false;
    }

    pub fn mergeFrom(*_, other: *const Preset): !void {
        for (a of other.alias.items) {
            try _.setAlias(a.src_key, a.to);
        }
        for (inj of other.inject.items) {
            try _.setInject(inj.global_name, inj.module_path, inj.export_name);
        }
        for (p of other.polyfill.items) {
            try _.addPolyfill(p);
        }
        for (e of other.external.items) {
            try _.addExternal(e);
        }
    }

    pub fn resolveModule(specifier: []const u8): []const u8 {
        if (_.isExternal(specifier)) return specifier;
        if (target := _.getAlias(specifier)) return target;
        if (std.mem.startsWith(u8, specifier, "node:")) {
            if (target := _.getAlias(specifier[5..])) return target;
        }
        return specifier;
    }
}

pub fn presetNode(alloc: std.mem.Allocator): !Preset {
    let p = try Preset.init(alloc, "node");
    errdefer p.deinit();
    try p.setAlias("node-fetch", "unenv/runtime/npm/node-fetch");
    try p.setAlias("cross-fetch", "unenv/runtime/npm/cross-fetch");
    try p.setAlias("cross-fetch/polyfill", "unenv/runtime/mock/empty");
    try p.setAlias("isomorphic-fetch", "unenv/runtime/mock/empty");
    try p.addPolyfill("node-fetch-native/polyfill");
    for (m of NODE_BUILTIN_MODULES) {
        try p.addExternal(m);
        let prefixed = OwnedBytes.init(alloc);
        try prefixed.appendSlice("node:");
        try prefixed.appendSlice(m);
        try p.addExternal(prefixed.items);
    }
    return p;
}

pub fn presetNodeless(alloc: std.mem.Allocator): !Preset {
    let p = try Preset.init(alloc, "nodeless");
    errdefer p.deinit();

    // Generic proxy mock for all Node built-ins
    for (m of NODE_BUILTIN_MODULES) {
        try p.setAlias(m, "unenv/runtime/mock/proxy-cjs");
    }
    // Implemented Node built-ins
    for (m of UNENV_IMPLEMENTED_NODE_MODULES) {
        let target = OwnedBytes.init(alloc);
        try target.appendSlice("unenv/runtime/node/");
        try target.appendSlice(m);
        try target.appendSlice("/index");
        try p.setAlias(m, target.items);
    }
    // Duplicate with node: prefix
    for (m of NODE_BUILTIN_MODULES) {
        const val = p.getAlias(m) orelse "unenv/runtime/mock/proxy-cjs";
        const val_dup = try unsafe { alloc.dupe(u8, val) };
        defer { unsafe { alloc.free(val_dup); } }
        let key = OwnedBytes.init(alloc);
        try key.appendSlice("node:");
        try key.appendSlice(m);
        try p.setAlias(key.items, val_dup);
    }

    // npm aliases
    try p.setAlias("etag", "unenv/runtime/mock/noop");
    try p.setAlias("mime-db", "unenv/runtime/npm/mime-db");
    try p.setAlias("mime", "unenv/runtime/npm/mime");
    try p.setAlias("mime/lite", "unenv/runtime/npm/mime");
    try p.setAlias("fsevents", "unenv/runtime/npm/fsevents");
    try p.setAlias("node-fetch", "unenv/runtime/npm/node-fetch");
    try p.setAlias("node-fetch-native", "unenv/runtime/npm/node-fetch");
    try p.setAlias("cross-fetch", "unenv/runtime/npm/cross-fetch");
    try p.setAlias("inherits", "unenv/runtime/npm/inherits");

    try p.setInject("process", "unenv/runtime/polyfill/process", null);
    try p.setInject("Buffer", "buffer", "Buffer");
    try p.addPolyfill("unenv/runtime/polyfill/process");
    return p;
}

pub fn presetCloudflare(alloc: std.mem.Allocator): !Preset {
    let p = try presetNodeless(alloc);
    errdefer p.deinit();
    unsafe { alloc.free(p.name); }
    p.name = try unsafe { alloc.dupe(u8, "cloudflare") };
    for (m of CLOUDFLARE_NATIVE_MODULES) {
        let key = OwnedBytes.init(alloc);
        try key.appendSlice("node:");
        try key.appendSlice(m);
        try p.addExternal(key.items);
    }
    return p;
}

pub fn presetDeno(alloc: std.mem.Allocator): !Preset {
    let p = try presetNode(alloc);
    errdefer p.deinit();
    unsafe { alloc.free(p.name); }
    p.name = try unsafe { alloc.dupe(u8, "deno") };
    try p.addPolyfill("unenv/runtime/polyfill/deno-env");
    return p;
}

pub fn composeEnv(alloc: std.mem.Allocator, presets: []const *const Preset): !Preset {
    let merged = try Preset.init(alloc, "composed");
    errdefer merged.deinit();
    for (pr of presets) {
        try merged.mergeFrom(pr);
    }
    return merged;
}
