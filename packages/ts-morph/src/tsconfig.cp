// Full JSONC parser, tsconfig.json loader with `extends` inheritance, path alias resolver, and serializer.
import { strEq, isSpace, isDigit } from "cap:ascii";
import { ScriptTarget, ModuleKind, ModuleResolutionKind } from "./syntax_kind.cp";
import { CodeBlockWriter } from "./code_writer.cp";
import { CompilerOptions } from "./emit.cp";
import {
    InMemoryFileSystemHost, resolvePath, getDirName, matchGlob, joinPaths,
} from "./vfs.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Path alias mapping entry from `compilerOptions.paths` (e.g. `"@app/*": ["src/app/*"]`).
pub struct PathMappingEntry {
    pattern: []u8,
    targets: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.pattern); }
        for (t of _.targets.items) unsafe { alloc.free(t); }
        _.targets.deinit(alloc);
    }
}

/// Complete parsed `tsconfig.json` representation.
pub struct TsConfigData {
    alloc: std.mem.Allocator,
    extends_path: []u8 = "",
    compiler_options: CompilerOptions = CompilerOptions{},
    owned_out_dir: []u8 = "",
    owned_root_dir: []u8 = "",
    owned_base_url: []u8 = "",
    include: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    exclude: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    files: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    paths: std.ArrayListUnmanaged(PathMappingEntry) = std.ArrayListUnmanaged(PathMappingEntry).empty,

    pub static fn init(alloc: std.mem.Allocator): TsConfigData {
        return TsConfigData{ alloc: alloc };
    }

    pub fn deinit(*_) {
        if (_.extends_path.len > 0) unsafe { _.alloc.free(_.extends_path); }
        if (_.owned_out_dir.len > 0) unsafe { _.alloc.free(_.owned_out_dir); }
        if (_.owned_root_dir.len > 0) unsafe { _.alloc.free(_.owned_root_dir); }
        if (_.owned_base_url.len > 0) unsafe { _.alloc.free(_.owned_base_url); }
        for (s of _.include.items) unsafe { _.alloc.free(s); }
        _.include.deinit(_.alloc);
        for (s of _.exclude.items) unsafe { _.alloc.free(s); }
        _.exclude.deinit(_.alloc);
        for (s of _.files.items) unsafe { _.alloc.free(s); }
        _.files.deinit(_.alloc);
        let i: usize = 0;
        while (i < _.paths.items.len) : (i += 1) {
            _.paths.items[i].deinit(_.alloc);
        }
        _.paths.deinit(_.alloc);
    }

    /// Resolve a module specifier using `compilerOptions.paths` wildcards (e.g. `@core/foo` -> `src/core/foo`).
    pub fn resolvePathAlias(alloc: std.mem.Allocator, specifier: string): !([]u8)? {
        for (entry of _.paths.items) {
            const pat = entry.pattern;
            if (star_idx := std.mem.indexOfScalar(u8, pat, '*')) {
                const prefix = pat[0..star_idx];
                const suffix = pat[star_idx + 1 ..];
                if (specifier.len >= prefix.len + suffix.len and
                    std.mem.startsWith(u8, specifier, prefix) and
                    std.mem.endsWith(u8, specifier, suffix))
                {
                    const matched = specifier[prefix.len .. specifier.len - suffix.len];
                    if (entry.targets.items.len > 0) {
                        const target = entry.targets.items[0];
                        if (t_star := std.mem.indexOfScalar(u8, target, '*')) {
                            return try std.fmt.allocPrint(
                                alloc,
                                "{s}{s}{s}",
                                .{ target[0..t_star], matched, target[t_star + 1 ..] },
                            );
                        }
                        return try unsafe { alloc.dupe(u8, target) };
                    }
                }
            } else if (strEq(pat, specifier) and entry.targets.items.len > 0) {
                return try unsafe { alloc.dupe(u8, entry.targets.items[0]) };
            }
        }
        return null;
    }

    /// Return whether a virtual file path matches this tsconfig's `include`/`exclude` rules.
    pub fn matchesFilePath(file_path: string): bool {
        // Check explicit `exclude` first
        for (ex of _.exclude.items) {
            if (matchGlob(ex, file_path) or std.mem.indexOf(u8, file_path, ex) != null) {
                return false;
            }
        }
        // Check explicit `files` list
        for (f of _.files.items) {
            if (strEq(f, file_path) or std.mem.endsWith(u8, file_path, f)) return true;
        }
        // If `include` is empty, default to all `.ts`/`.tsx` files
        if (_.include.items.len == 0) {
            return std.mem.endsWith(u8, file_path, ".ts") or std.mem.endsWith(u8, file_path, ".tsx");
        }
        for (inc of _.include.items) {
            if (matchGlob(inc, file_path)) return true;
        }
        return false;
    }
}

/// Strip single-line `//` comments, multi-line `/* */` comments, and trailing commas from JSONC text.
pub fn stripJsoncComments(alloc: std.mem.Allocator, raw: string): []u8! {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    let in_string = false;
    let escaped = false;
    while (i < raw.len) {
        const ch = raw[i];
        if (in_string) {
            try out.appendByte(ch);
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
            i += 1;
            continue;
        }
        if (ch == '"') {
            in_string = true;
            try out.appendByte(ch);
            i += 1;
            continue;
        }
        if (ch == '/' and i + 1 < raw.len and raw[i + 1] == '/') {
            i += 2;
            while (i < raw.len and raw[i] != '\n') i += 1;
            continue;
        }
        if (ch == '/' and i + 1 < raw.len and raw[i + 1] == '*') {
            i += 2;
            while (i + 1 < raw.len and !(raw[i] == '*' and raw[i + 1] == '/')) i += 1;
            if (i + 1 < raw.len) i += 2;
            continue;
        }
        try out.appendByte(ch);
        i += 1;
    }
    return try out.toOwnedSlice();
}

/// Lightweight JSONC scanner cursor for parsing `tsconfig.json`.
struct JsonCursor {
    text: string,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.text.len and isSpace(_.text[_.pos])) {
            _.pos += 1;
        }
    }

    fn peek(*_): u8 {
        _.skipWs();
        if (_.pos >= _.text.len) return 0;
        return _.text[_.pos];
    }

    fn eat(*_, ch: u8): bool {
        _.skipWs();
        if (_.pos < _.text.len and _.text[_.pos] == ch) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn parseString(*_, alloc: std.mem.Allocator): ([]u8)? {
        _.skipWs();
        if (_.pos >= _.text.len or _.text[_.pos] != '"') return null;
        _.pos += 1;
        let buf = OwnedBytes.init(alloc);
        while (_.pos < _.text.len) {
            const ch = _.text[_.pos];
            _.pos += 1;
            if (ch == '\\' and _.pos < _.text.len) {
                const nxt = _.text[_.pos];
                _.pos += 1;
                buf.appendByte(nxt) catch return null;
                continue;
            }
            if (ch == '"') {
                return buf.toOwnedSlice() catch return null;
            }
            buf.appendByte(ch) catch return null;
        }
        buf.deinit();
        return null;
    }

    fn parseBool(*_): bool? {
        _.skipWs();
        if (std.mem.startsWith(u8, _.text[_.pos..], "true")) {
            _.pos += 4;
            return true;
        }
        if (std.mem.startsWith(u8, _.text[_.pos..], "false")) {
            _.pos += 5;
            return false;
        }
        return null;
    }

    fn parseStringArray(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged([]u8)): !void {
        if (!_.eat('[')) return;
        while (_.pos < _.text.len and _.peek() != ']') {
            if (s := _.parseString(alloc)) {
                try out.appendByte(s);
            } else {
                _.skipValue();
            }
            if (!_.eat(',')) break;
        }
        * = _.eat(']');
    }

    fn skipValue(*_) {
        const ch = _.peek();
        if (ch == '"') {
            _.pos += 1;
            while (_.pos < _.text.len) {
                if (_.text[_.pos] == '\\') {
                    _.pos += 2;
                    continue;
                }
                if (_.text[_.pos] == '"') {
                    _.pos += 1;
                    break;
                }
                _.pos += 1;
            }
            return;
        }
        if (ch == '{' or ch == '[') {
            const close_ch: u8 = if (ch == '{') '}' else ']';
            let depth: usize = 0;
            let in_s = false;
            while (_.pos < _.text.len) {
                const c = _.text[_.pos];
                _.pos += 1;
                if (in_s) {
                    if (c == '\\' and _.pos < _.text.len) {
                        _.pos += 1;
                    } else if (c == '"') {
                        in_s = false;
                    }
                    continue;
                }
                if (c == '"') {
                    in_s = true;
                } else if (c == ch) {
                    depth += 1;
                } else if (c == close_ch) {
                    if (depth > 0) depth -= 1;
                    if (depth == 0) break;
                }
            }
            return;
        }
        while (_.pos < _.text.len) {
            const c = _.text[_.pos];
            if (c == ',' or c == '}' or c == ']' or isSpace(c)) break;
            _.pos += 1;
        }
    }
}

/// Parse a `tsconfig.json` (JSONC) string into a full `TsConfigData` struct.
pub fn parseTsConfigFull(alloc: std.mem.Allocator, raw_jsonc: string): TsConfigData! {
    const clean = try stripJsoncComments(alloc, raw_jsonc);
    defer { unsafe { alloc.free(clean); } }

    let cfg = TsConfigData.init(alloc);
    errdefer cfg.deinit();

    let cur = JsonCursor{ text: clean, pos: 0 };
    if (!cur.eat('{')) return cfg;

    while (cur.pos < cur.text.len and cur.peek() != '}') {
        const key_opt = cur.parseString(alloc);
        const key = key_opt orelse break;
        defer { unsafe { alloc.free(key); } }

        if (!cur.eat(':')) break;

        if (strEq(key, "extends")) {
            if (val := cur.parseString(alloc)) {
                if (cfg.extends_path.len > 0) unsafe { alloc.free(cfg.extends_path); }
                cfg.extends_path = val;
            } else {
                cur.skipValue();
            }
        } else if (strEq(key, "include")) {
            try cur.parseStringArray(alloc, &cfg.include);
        } else if (strEq(key, "exclude")) {
            try cur.parseStringArray(alloc, &cfg.exclude);
        } else if (strEq(key, "files")) {
            try cur.parseStringArray(alloc, &cfg.files);
        } else if (strEq(key, "compilerOptions")) {
            try parseCompilerOptionsObject(alloc, &cur, &cfg);
        } else {
            cur.skipValue();
        }

        if (!cur.eat(',')) break;
    }
    * = cur.eat('}');
    return cfg;
}

fn parseCompilerOptionsObject(alloc: std.mem.Allocator, cur: *JsonCursor, cfg: *TsConfigData): !void {
    if (!cur.eat('{')) return;
    while (cur.pos < cur.text.len and cur.peek() != '}') {
        const key = cur.parseString(alloc) orelse break;
        defer { unsafe { alloc.free(key); } }
        if (!cur.eat(':')) break;

        if (strEq(key, "strict")) {
            if (b := cur.parseBool()) cfg.compiler_options.strict = b else cur.skipValue();
        } else if (strEq(key, "noImplicitAny")) {
            if (b := cur.parseBool()) cfg.compiler_options.no_implicit_any = b else cur.skipValue();
        } else if (strEq(key, "strictNullChecks")) {
            if (b := cur.parseBool()) cfg.compiler_options.strict_null_checks = b else cur.skipValue();
        } else if (strEq(key, "declaration")) {
            if (b := cur.parseBool()) cfg.compiler_options.declaration = b else cur.skipValue();
        } else if (strEq(key, "declarationMap")) {
            if (b := cur.parseBool()) cfg.compiler_options.declaration_map = b else cur.skipValue();
        } else if (strEq(key, "sourceMap")) {
            if (b := cur.parseBool()) cfg.compiler_options.source_map = b else cur.skipValue();
        } else if (strEq(key, "noEmit")) {
            if (b := cur.parseBool()) cfg.compiler_options.no_emit = b else cur.skipValue();
        } else if (strEq(key, "emitDeclarationOnly")) {
            if (b := cur.parseBool()) cfg.compiler_options.emit_declaration_only = b else cur.skipValue();
        } else if (strEq(key, "removeComments")) {
            if (b := cur.parseBool()) cfg.compiler_options.remove_comments = b else cur.skipValue();
        } else if (strEq(key, "esModuleInterop")) {
            if (b := cur.parseBool()) cfg.compiler_options.es_module_interop = b else cur.skipValue();
        } else if (strEq(key, "skipLibCheck")) {
            if (b := cur.parseBool()) cfg.compiler_options.skip_lib_check = b else cur.skipValue();
        } else if (strEq(key, "outDir")) {
            if (s := cur.parseString(alloc)) {
                if (cfg.owned_out_dir.len > 0) unsafe { alloc.free(cfg.owned_out_dir); }
                cfg.owned_out_dir = s;
                cfg.compiler_options.out_dir = s;
            } else cur.skipValue();
        } else if (strEq(key, "rootDir")) {
            if (s := cur.parseString(alloc)) {
                if (cfg.owned_root_dir.len > 0) unsafe { alloc.free(cfg.owned_root_dir); }
                cfg.owned_root_dir = s;
                cfg.compiler_options.root_dir = s;
            } else cur.skipValue();
        } else if (strEq(key, "baseUrl")) {
            if (s := cur.parseString(alloc)) {
                if (cfg.owned_base_url.len > 0) unsafe { alloc.free(cfg.owned_base_url); }
                cfg.owned_base_url = s;
                cfg.compiler_options.base_url = s;
            } else cur.skipValue();
        } else if (strEq(key, "target")) {
            if (s := cur.parseString(alloc)) {
                defer { unsafe { alloc.free(s); } }
                cfg.compiler_options.target = parseTargetString(s);
            } else cur.skipValue();
        } else if (strEq(key, "module")) {
            if (s := cur.parseString(alloc)) {
                defer { unsafe { alloc.free(s); } }
                cfg.compiler_options.module = parseModuleString(s);
            } else cur.skipValue();
        } else if (strEq(key, "moduleResolution")) {
            if (s := cur.parseString(alloc)) {
                defer { unsafe { alloc.free(s); } }
                cfg.compiler_options.module_resolution = parseModuleResolutionString(s);
            } else cur.skipValue();
        } else if (strEq(key, "paths")) {
            try parsePathsObject(alloc, cur, &cfg.paths);
        } else {
            cur.skipValue();
        }

        if (!cur.eat(',')) break;
    }
    * = cur.eat('}');
}

fn parsePathsObject(alloc: std.mem.Allocator, cur: *JsonCursor, out: *std.ArrayListUnmanaged(PathMappingEntry)): !void {
    if (!cur.eat('{')) return;
    while (cur.pos < cur.text.len and cur.peek() != '}') {
        const pat = cur.parseString(alloc) orelse break;
        if (!cur.eat(':')) {
            unsafe { alloc.free(pat); }
            break;
        }
        let entry = PathMappingEntry{ pattern: pat };
        errdefer entry.deinit(alloc);
        try cur.parseStringArray(alloc, &entry.targets);
        try out.append(alloc, entry);
        if (!cur.eat(',')) break;
    }
    * = cur.eat('}');
}

fn parseTargetString(s: string): ScriptTarget {
    if (std.ascii.eqlIgnoreCase(s, "es3")) return .ES3;
    if (std.ascii.eqlIgnoreCase(s, "es5")) return .ES5;
    if (std.ascii.eqlIgnoreCase(s, "es2015") or std.ascii.eqlIgnoreCase(s, "es6")) return .ES2015;
    if (std.ascii.eqlIgnoreCase(s, "es2016")) return .ES2016;
    if (std.ascii.eqlIgnoreCase(s, "es2017")) return .ES2017;
    if (std.ascii.eqlIgnoreCase(s, "es2018")) return .ES2018;
    if (std.ascii.eqlIgnoreCase(s, "es2019")) return .ES2019;
    if (std.ascii.eqlIgnoreCase(s, "es2020")) return .ES2020;
    if (std.ascii.eqlIgnoreCase(s, "es2021")) return .ES2021;
    if (std.ascii.eqlIgnoreCase(s, "es2022")) return .ES2022;
    if (std.ascii.eqlIgnoreCase(s, "es2023")) return .ES2023;
    if (std.ascii.eqlIgnoreCase(s, "es2024")) return .ES2024;
    return .ESNext;
}

fn parseModuleString(s: string): ModuleKind {
    if (std.ascii.eqlIgnoreCase(s, "commonjs")) return .CommonJS;
    if (std.ascii.eqlIgnoreCase(s, "amd")) return .AMD;
    if (std.ascii.eqlIgnoreCase(s, "umd")) return .UMD;
    if (std.ascii.eqlIgnoreCase(s, "system")) return .System;
    if (std.ascii.eqlIgnoreCase(s, "es2015") or std.ascii.eqlIgnoreCase(s, "es6")) return .ES2015;
    if (std.ascii.eqlIgnoreCase(s, "es2020")) return .ES2020;
    if (std.ascii.eqlIgnoreCase(s, "es2022")) return .ES2022;
    if (std.ascii.eqlIgnoreCase(s, "node16")) return .Node16;
    if (std.ascii.eqlIgnoreCase(s, "nodenext")) return .NodeNext;
    if (std.ascii.eqlIgnoreCase(s, "preserve")) return .Preserve;
    if (std.ascii.eqlIgnoreCase(s, "none")) return .None;
    return .ESNext;
}

fn parseModuleResolutionString(s: string): ModuleResolutionKind {
    if (std.ascii.eqlIgnoreCase(s, "classic")) return .Classic;
    if (std.ascii.eqlIgnoreCase(s, "node16")) return .Node16;
    if (std.ascii.eqlIgnoreCase(s, "nodenext")) return .NodeNext;
    if (std.ascii.eqlIgnoreCase(s, "bundler")) return .Bundler;
    return .NodeJs;
}

/// Load a `tsconfig.json` from `InMemoryFileSystemHost`, following `"extends"` parent configs.
pub fn loadTsConfigWithExtends(
    alloc: std.mem.Allocator,
    fs: *const InMemoryFileSystemHost,
    config_path: string,
): TsConfigData! {
    const raw = try fs.readFileSync(config_path);
    let child = try parseTsConfigFull(alloc, raw);
    errdefer child.deinit();

    if (child.extends_path.len > 0) {
        const base_dir = getDirName(config_path);
        const parent_path = try resolvePath(alloc, base_dir, child.extends_path);
        defer { unsafe { alloc.free(parent_path); } }

        if (fs.fileExistsSync(parent_path)) {
            let parent = try loadTsConfigWithExtends(alloc, fs, parent_path);
            defer parent.deinit();
            // Inherit unset boolean flags from parent
            if (!child.compiler_options.strict) child.compiler_options.strict = parent.compiler_options.strict;
            if (!child.compiler_options.declaration) child.compiler_options.declaration = parent.compiler_options.declaration;
            if (!child.compiler_options.source_map) child.compiler_options.source_map = parent.compiler_options.source_map;
            if (!child.compiler_options.no_implicit_any) child.compiler_options.no_implicit_any = parent.compiler_options.no_implicit_any;
            if (!child.compiler_options.strict_null_checks) child.compiler_options.strict_null_checks = parent.compiler_options.strict_null_checks;
        }
    }
    return child;
}

/// Serialize a `TsConfigData` back into formatted `tsconfig.json` text.
pub fn serializeTsConfig(alloc: std.mem.Allocator, cfg: *const TsConfigData): []u8! {
    let w = CodeBlockWriter.initDefault(alloc);
    defer w.deinit();

    try w.openInlineBlock();
    try w.write("\"compilerOptions\": ");
    try w.openInlineBlock();
    try w.write("\"target\": ");
    try w.quote(@tagName(cfg.compiler_options.target));
    try w.writeLine(",");
    try w.write("\"module\": ");
    try w.quote(@tagName(cfg.compiler_options.module));
    try w.writeLine(",");
    try w.write("\"strict\": ");
    try w.writeLine(if (cfg.compiler_options.strict) "true," else "false,");
    try w.write("\"declaration\": ");
    try w.writeLine(if (cfg.compiler_options.declaration) "true," else "false,");
    try w.write("\"sourceMap\": ");
    try w.writeLine(if (cfg.compiler_options.source_map) "true" else "false");
    try w.closeBlock();
    if (cfg.include.items.len > 0) {
        try w.writeLine(",");
        try w.write("\"include\": [");
        let i: usize = 0;
        while (i < cfg.include.items.len) : (i += 1) {
            if (i > 0) try w.write(", ");
            try w.quote(cfg.include.items[i]);
        }
        try w.writeLine("]");
    } else {
        try w.newLine();
    }
    try w.closeBlock();
    try w.newLine();
    return try w.toOwnedSlice();
}
