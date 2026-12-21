const std = @import("std");
import { trim } from "cap:ascii";
import {
    skipLineComment,
    skipBlockComment,
    skipStringLiteral,
    skipWsAndComments,
    stripComments,
    matchKeywordAt,
    isStatementBoundaryBefore,
    isIdentPart,
} from "./lexer.cp";
import {
    getProtocol,
    isNodeBuiltin,
    parseNodeModulePath,
    readFileTextSync,
    fileExistsSync,
} from "./utils.cp";
import { PackageType, readPackageTypeSync } from "./package_config.cp";

pub struct DetectSyntaxOptions {
    pub strip_comments: bool = false,
}

pub struct SyntaxDetectionResult {
    pub has_esm: bool,
    pub has_cjs: bool,
    pub is_mixed: bool,
}

fn containsImportMeta(code: []const u8): bool {
    let i: usize = 0;
    while (i < code.len) {
        const c = code[i];
        if (c == '\'' || c == '"' || c == '`') {
            i = skipStringLiteral(code, i);
            continue;
        }
        if (i + 1 < code.len && c == '/' && code[i + 1] == '/') {
            i = skipLineComment(code, i);
            continue;
        }
        if (i + 1 < code.len && c == '/' && code[i + 1] == '*') {
            i = skipBlockComment(code, i);
            continue;
        }
        if (c == 'i' && matchKeywordAt(code, i, "import")) {
            let p = skipWsAndComments(code, i + 6);
            if (p < code.len && code[p] == '.') {
                p = skipWsAndComments(code, p + 1);
                if (matchKeywordAt(code, p, "meta")) return true;
            }
        }
        i += 1;
    }
    return false;
}

pub fn hasESMSyntax(alloc: std.mem.Allocator, code_in: []const u8, opts: DetectSyntaxOptions): !bool {
    const owned = if (opts.strip_comments) try stripComments(alloc, code_in) else null;
    defer { if (owned != null) unsafe { alloc.free(owned.?); } }
    const code = if (owned != null) owned.? else code_in;

    if (containsImportMeta(code)) return true;

    let i: usize = 0;
    while (i < code.len) {
        const c = code[i];
        if (c == '\'' || c == '"' || c == '`') {
            i = skipStringLiteral(code, i);
            continue;
        }
        if (i + 1 < code.len && c == '/' && code[i + 1] == '/') {
            i = skipLineComment(code, i);
            continue;
        }
        if (i + 1 < code.len && c == '/' && code[i + 1] == '*') {
            i = skipBlockComment(code, i);
            continue;
        }
        if (c == 'i' && matchKeywordAt(code, i, "import") && isStatementBoundaryBefore(code, i)) {
            const p = skipWsAndComments(code, i + 6);
            if (p < code.len && code[p] != '(' && code[p] != '.') return true;
        }
        if (c == 'e' && matchKeywordAt(code, i, "export") && isStatementBoundaryBefore(code, i)) {
            const p = skipWsAndComments(code, i + 6);
            if (p < code.len && (code[p] == '{' || code[p] == '*' ||
                matchKeywordAt(code, p, "default") || matchKeywordAt(code, p, "const") ||
                matchKeywordAt(code, p, "let") || matchKeywordAt(code, p, "var") ||
                matchKeywordAt(code, p, "function") || matchKeywordAt(code, p, "async") ||
                matchKeywordAt(code, p, "class") || matchKeywordAt(code, p, "enum") ||
                matchKeywordAt(code, p, "type") || matchKeywordAt(code, p, "interface")))
            {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

pub fn hasCJSSyntax(alloc: std.mem.Allocator, code_in: []const u8, opts: DetectSyntaxOptions): !bool {
    const owned = if (opts.strip_comments) try stripComments(alloc, code_in) else null;
    defer { if (owned != null) unsafe { alloc.free(owned.?); } }
    const code = if (owned != null) owned.? else code_in;

    let i: usize = 0;
    while (i < code.len) {
        const c = code[i];
        if (c == '\'' || c == '"' || c == '`') {
            i = skipStringLiteral(code, i);
            continue;
        }
        if (i + 1 < code.len && c == '/' && code[i + 1] == '/') {
            i = skipLineComment(code, i);
            continue;
        }
        if (i + 1 < code.len && c == '/' && code[i + 1] == '*') {
            i = skipBlockComment(code, i);
            continue;
        }
        if (c == 'e' && matchKeywordAt(code, i, "exports")) {
            if (i == 0 || code[i - 1] != '.') {
                const p = skipWsAndComments(code, i + 7);
                if (p < code.len && (code[p] == '.' || code[p] == '[' || code[p] == '=')) return true;
            }
        }
        if (c == 'm' && matchKeywordAt(code, i, "module")) {
            let p = skipWsAndComments(code, i + 6);
            if (p < code.len && code[p] == '.') {
                p = skipWsAndComments(code, p + 1);
                if (matchKeywordAt(code, p, "exports")) return true;
            }
        }
        if (c == 'r' && matchKeywordAt(code, i, "require")) {
            if (i == 0 || code[i - 1] != '.') {
                const p = skipWsAndComments(code, i + 7);
                if (p < code.len && code[p] == '(') return true;
            }
        }
        if (c == '_' && (matchKeywordAt(code, i, "__filename") || matchKeywordAt(code, i, "__dirname"))) {
            return true;
        }
        i += 1;
    }
    return false;
}

pub fn detectSyntax(alloc: std.mem.Allocator, code: []const u8, opts: DetectSyntaxOptions): !SyntaxDetectionResult {
    const has_esm = try hasESMSyntax(alloc, code, opts);
    const has_cjs = try hasCJSSyntax(alloc, code, opts);
    return SyntaxDetectionResult {
        has_esm: has_esm,
        has_cjs: has_cjs,
        is_mixed: has_esm && has_cjs,
    };
}

pub struct ValidNodeImportOptions {
    pub allowed_protocols: []const []const u8 = &.{},
    pub code: ([]const u8)? = null,
    pub strip_comments: bool = false,
}

fn isAllowedProtocol(proto: []const u8, allowed: []const []const u8): bool {
    if (allowed.len == 0) {
        return std.mem.eql(u8, proto, "node") || std.mem.eql(u8, proto, "data");
    }
    for (i of 0..allowed.len) {
        if (std.mem.eql(u8, proto, allowed[i])) return true;
    }
    return false;
}

fn hasEsmPathHint(p: []const u8): bool {
    return std.mem.indexOf(u8, p, "/esm/") != null ||
        std.mem.indexOf(u8, p, "/es/") != null ||
        std.mem.endsWith(u8, p, ".esm.js") ||
        std.mem.endsWith(u8, p, ".es.js") ||
        std.mem.endsWith(u8, p, "-esm.js");
}

pub fn isValidNodeImportPathSync(alloc: std.mem.Allocator, resolved_path: []const u8, opts: ValidNodeImportOptions): !bool {
    if (isNodeBuiltin(resolved_path)) return true;
    if (proto := getProtocol(resolved_path)) {
        if (!isAllowedProtocol(proto, opts.allowed_protocols)) return false;
        if (std.mem.eql(u8, proto, "data")) return true;
    }

    const ext = std.fs.path.extension(resolved_path);
    if (std.mem.eql(u8, ext, ".mjs") || std.mem.eql(u8, ext, ".cjs") || std.mem.eql(u8, ext, ".node") || std.mem.eql(u8, ext, ".wasm")) {
        return true;
    }
    if (!std.mem.eql(u8, ext, ".js")) return false;

    const dir = std.fs.path.dirname(resolved_path) orelse ".";
    const pkg_type = try readPackageTypeSync(alloc, dir);
    if (pkg_type == PackageType.module) return true;

    if (hasEsmPathHint(resolved_path)) return false;

    const file_code = if (opts.code != null) null else try readFileTextSync(alloc, resolved_path);
    defer { if (file_code != null) unsafe { alloc.free(file_code.?); } }
    const src = if (opts.code != null) opts.code.? else (if (file_code != null) file_code.? else "");
    return !(try hasESMSyntax(alloc, src, DetectSyntaxOptions { strip_comments: opts.strip_comments }));
}

pub struct ExportSubpathEntry {
    pub subpath: []u8,
    pub target: []u8,
}

fn flattenExportsRec(
    alloc: std.mem.Allocator,
    val: std.json.Value,
    parent_subpath: []const u8,
    out: *std.ArrayListUnmanaged(ExportSubpathEntry),
): !void {
    if (val == .string) {
        try out.append(alloc, ExportSubpathEntry {
            subpath: try unsafe { alloc.dupe(u8, parent_subpath) },
            target: try unsafe { alloc.dupe(u8, val.string) },
        });
        return;
    }
    if (val == .object) {
        let it = val.object.iterator();
        while (entry := it.next()) {
            const k = entry.key_ptr.*;
            const next_sub = if (std.mem.startsWith(u8, k, ".")) k else parent_subpath;
            try flattenExportsRec(alloc, entry.value_ptr.*, next_sub, out);
        }
    }
}

pub fn lookupNodeModuleSubpathSync(alloc: std.mem.Allocator, filepath: []const u8): !([]u8)? {
    const nm = parseNodeModulePath(filepath) orelse return null;
    if (nm.subpath.len == 0) return try unsafe { alloc.dupe(u8, ".") };
    const pjson = try std.fmt.allocPrint(alloc, "{s}{s}/package.json", .{ nm.dir, nm.name });
    defer { unsafe { alloc.free(pjson); } }
    if (!fileExistsSync(pjson)) return try unsafe { alloc.dupe(u8, nm.subpath) };

    const raw = (try readFileTextSync(alloc, pjson)) orelse return try unsafe { alloc.dupe(u8, nm.subpath) };
    defer { unsafe { alloc.free(raw); } }
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, raw, .{}) catch return try unsafe { alloc.dupe(u8, nm.subpath) };
    defer parsed.deinit();
    if (parsed.value != .object) return try unsafe { alloc.dupe(u8, nm.subpath) };
    const exp = parsed.value.object.get("exports") orelse return try unsafe { alloc.dupe(u8, nm.subpath) };

    let flat: std.ArrayListUnmanaged(ExportSubpathEntry) = .empty;
    defer {
        for (i of 0..flat.items.len) {
            unsafe { alloc.free(flat.items[i].subpath); }
            unsafe { alloc.free(flat.items[i].target); }
        }
        flat.deinit(alloc);
    }
    try flattenExportsRec(alloc, exp, ".", &flat);

    const rel_target = try std.fmt.allocPrint(alloc, ".{s}", .{ nm.subpath });
    defer { unsafe { alloc.free(rel_target); } }
    for (i of 0..flat.items.len) {
        if (std.mem.eql(u8, flat.items[i].target, rel_target) || std.mem.eql(u8, flat.items[i].target, nm.subpath)) {
            return try unsafe { alloc.dupe(u8, flat.items[i].subpath) };
        }
    }
    return try unsafe { alloc.dupe(u8, nm.subpath) };
}
