const std = @import("std");
import { OwnedBytes } from "cap:col";

import { trim } from "cap:ascii";
import {
    DEFAULT_CONDITIONS,
    DEFAULT_EXTENSIONS,
    fileURLToPath,
    pathToFileURL,
    readFileTextSync,
} from "./utils.cp";
import { moduleResolveSync, resolveToFileUrlSync } from "./package_config.cp";
import {
    StaticImport,
    DynamicImport,
    EsmExport,
    ExportKind,
    findStaticImports,
    findDynamicImports,
    findExports,
    freeExports,
} from "./analyze.cp";

pub struct ResolveOptions {
    pub url: ([]const u8)? = null,
    pub conditions: []const []const u8 = &.{},
    pub extensions: []const []const u8 = &.{},
}

pub fn resolvePathSync(alloc: std.mem.Allocator, id: []const u8, opts: ResolveOptions): !([]u8)? {
    const base_raw = if (opts.url != null) opts.url.? else ".";
    const base_path = try fileURLToPath(alloc, base_raw);
    defer { unsafe { alloc.free(base_path); } }
    const conds = if (opts.conditions.len > 0) opts.conditions else &DEFAULT_CONDITIONS;
    const exts = if (opts.extensions.len > 0) opts.extensions else &DEFAULT_EXTENSIONS;
    return try moduleResolveSync(alloc, id, base_path, conds, exts);
}

pub fn resolveSync(alloc: std.mem.Allocator, id: []const u8, opts: ResolveOptions): !([]u8)? {
    const base_raw = if (opts.url != null) opts.url.? else ".";
    const base_path = try fileURLToPath(alloc, base_raw);
    defer { unsafe { alloc.free(base_path); } }
    const conds = if (opts.conditions.len > 0) opts.conditions else &DEFAULT_CONDITIONS;
    const exts = if (opts.extensions.len > 0) opts.extensions else &DEFAULT_EXTENSIONS;
    return try resolveToFileUrlSync(alloc, id, base_path, conds, exts);
}

pub struct Resolver {
    pub defaults: ResolveOptions,

    pub static fn init(defaults: ResolveOptions): Resolver {
        return Resolver { defaults: defaults };
    }

    pub fn resolveSync(alloc: std.mem.Allocator, id: []const u8, override: ResolveOptions): !([]u8)? {
        const merged = ResolveOptions {
            url: if (override.url != null) override.url else _.defaults.url,
            conditions: if (override.conditions.len > 0) override.conditions else _.defaults.conditions,
            extensions: if (override.extensions.len > 0) override.extensions else _.defaults.extensions,
        };
        return try resolveToFileUrl(alloc, id, merged);
    }

    pub fn resolvePathSync(alloc: std.mem.Allocator, id: []const u8, override: ResolveOptions): !([]u8)? {
        const merged = ResolveOptions {
            url: if (override.url != null) override.url else _.defaults.url,
            conditions: if (override.conditions.len > 0) override.conditions else _.defaults.conditions,
            extensions: if (override.extensions.len > 0) override.extensions else _.defaults.extensions,
        };
        return try resolvePathInternal(alloc, id, merged);
    }
}

fn resolveToFileUrl(alloc: std.mem.Allocator, id: []const u8, opts: ResolveOptions): !([]u8)? {
    return try resolveSync(alloc, id, opts);
}

fn resolvePathInternal(alloc: std.mem.Allocator, id: []const u8, opts: ResolveOptions): !([]u8)? {
    return try resolvePathSync(alloc, id, opts);
}

pub fn createResolve(defaults: ResolveOptions): Resolver {
    return Resolver.init(defaults);
}

pub fn resolveImportsSync(alloc: std.mem.Allocator, code: []const u8, opts: ResolveOptions): ![]u8 {
    const static_imports = try findStaticImports(alloc, code);
    defer { unsafe { alloc.free(static_imports); } }

    if (static_imports.len == 0) return try unsafe { alloc.dupe(u8, code) };

    let out = OwnedBytes.init(alloc);
    let cursor: usize = 0;

    for (i of 0..static_imports.len) {
        const imp = static_imports[i];
        if (imp.start < cursor) continue;
        try out.appendSlice(code[cursor..imp.start]);

        const resolved_opt = try resolveSync(alloc, imp.specifier, opts);
        if (resolved_opt != null) {
            defer { unsafe { alloc.free(resolved_opt.?); } }
            if (spec_pos := std.mem.lastIndexOf(u8, imp.code, imp.specifier)) {
                try out.appendSlice(imp.code[0..spec_pos]);
                try out.appendSlice(resolved_opt.?);
                try out.appendSlice(imp.code[spec_pos + imp.specifier.len..imp.code.len]);
            } else {
                try out.appendSlice(imp.code);
            }
        } else {
            try out.appendSlice(imp.code);
        }
        cursor = imp.end;
    }
    if (cursor < code.len) {
        try out.appendSlice(code[cursor..code.len]);
    }
    return try out.toOwnedSlice();
}

fn appendUniqueName(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged([]u8), name: []const u8): !void {
    for (i of 0..list.items.len) {
        if (std.mem.eql(u8, list.items[i], name)) return;
    }
    try list.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

fn collectExportNamesRec(
    alloc: std.mem.Allocator,
    filepath: []const u8,
    opts: ResolveOptions,
    depth: usize,
    out: *std.ArrayListUnmanaged([]u8),
): !void {
    if (depth > 16) return;
    const src = (try readFileTextSync(alloc, filepath)) orelse return;
    defer { unsafe { alloc.free(src); } }

    let exps = try findExports(alloc, src);
    defer freeExports(alloc, exps);

    const dir = std.fs.path.dirname(filepath) orelse ".";
    const child_opts = ResolveOptions {
        url: dir,
        conditions: opts.conditions,
        extensions: opts.extensions,
    };

    for (i of 0..exps.len) {
        const exp = exps[i];
        for (j of 0..exp.names.items.len) {
            try appendUniqueName(alloc, out, exp.names.items[j]);
        }
        if (exp.kind == ExportKind.star && exp.name == null && exp.specifier != null) {
            const target_opt = try resolvePathSync(alloc, exp.specifier.?, child_opts);
            if (target_opt != null) {
                defer { unsafe { alloc.free(target_opt.?); } }
                try collectExportNamesRec(alloc, target_opt.?, child_opts, depth + 1, out);
            }
        }
    }
}

pub fn resolveModuleExportNamesSync(alloc: std.mem.Allocator, id: []const u8, opts: ResolveOptions): ![][]u8 {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (i of 0..out.items.len) unsafe { alloc.free(out.items[i]); }
        out.deinit(alloc);
    }
    const target_opt = try resolvePathSync(alloc, id, opts);
    if (target_opt == null) return try out.toOwnedSlice(alloc);
    defer { unsafe { alloc.free(target_opt.?); } }
    try collectExportNamesRec(alloc, target_opt.?, opts, 0, &out);
    return try out.toOwnedSlice(alloc);
}

pub fn freeOwnedNames(alloc: std.mem.Allocator, names: [][]u8) {
    for (i of 0..names.len) unsafe { alloc.free(names[i]); }
    unsafe { alloc.free(names); }
}

pub fn clearImports(alloc: std.mem.Allocator, imports_str: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < imports_str.len) {
        if (imports_str[i] == '\r' || imports_str[i] == '\n' || imports_str[i] == '\t') {
            try out.appendByte(' ');
        } else {
            try out.appendByte(imports_str[i]);
        }
        i += 1;
    }
    return try out.toOwnedSlice();
}

pub fn formatDataUrlModule(alloc: std.mem.Allocator, code: []const u8): ![]u8 {
    const enc_len = std.base64.standard.Encoder.calcSize(code.len);
    const prefix = "data:text/javascript;base64,";
    let out = try unsafe { alloc.alloc(u8, prefix.len + enc_len) };
    @memcpy(out[0..prefix.len], prefix);
    * = std.base64.standard.Encoder.encode(out[prefix.len..], code);
    return out;
}

pub fn normalizeExportName(name: []const u8): []const u8 {
    const t = trim(name);
    if (t.len >= 2 && ((t[0] == '"' && t[t.len - 1] == '"') || (t[0] == '\'' && t[t.len - 1] == '\''))) {
        return t[1..t.len - 1];
    }
    return t;
}
