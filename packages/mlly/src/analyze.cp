const std = @import("std");
import { trim } from "cap:ascii";
import {
    isWs,
    isIdentStart,
    isIdentPart,
    skipLineComment,
    skipBlockComment,
    skipStringLiteral,
    skipWsAndComments,
    readIdent,
    readQuotedString,
    matchKeywordAt,
    isStatementBoundaryBefore,
    findMatchingDelim,
} from "./lexer.cp";

pub struct StaticImport {
    pub code: []const u8,
    pub imports: []const u8,
    pub specifier: []const u8,
    pub start: usize,
    pub end: usize,
    pub is_type: bool = false,
}

pub struct NamedBinding {
    pub imported: []const u8,
    pub local: []const u8,
    pub is_type: bool = false,
}

pub struct ParsedStaticImport {
    pub specifier: []const u8,
    pub default_import: ([]const u8)? = null,
    pub namespaced_import: ([]const u8)? = null,
    pub named_imports: std.ArrayListUnmanaged(NamedBinding) = .empty,
    pub start: usize = 0,
    pub end: usize = 0,
    pub is_type: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.named_imports.deinit(alloc);
    }
}

pub struct DynamicImport {
    pub code: []const u8,
    pub expression: []const u8,
    pub start: usize,
    pub end: usize,
}

pub enum ExportKind {
    declaration,
    named,
    default_export,
    star,
}

pub struct EsmExport {
    pub kind: ExportKind,
    pub code: []const u8,
    pub name: ([]const u8)? = null,
    pub names: std.ArrayListUnmanaged([]const u8) = .empty,
    pub specifier: ([]const u8)? = null,
    pub declaration: ([]const u8)? = null,
    pub start: usize = 0,
    pub end: usize = 0,
    pub is_type: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.names.deinit(alloc);
    }
}

pub fn freeExports(alloc: std.mem.Allocator, list: *[]EsmExport) {
    for (i of 0..list.len) {
        list[i].deinit(alloc);
    }
    unsafe { alloc.free(list); }
}

pub fn findStaticImports(alloc: std.mem.Allocator, code: []const u8): ![]StaticImport {
    let out: std.ArrayListUnmanaged(StaticImport) = .empty;
    errdefer out.deinit(alloc);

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
            const stmt_start = i;
            let p = skipWsAndComments(code, i + 6);
            // Skip dynamic import(...) or import.meta
            if (p < code.len && (code[p] == '(' || code[p] == '.')) {
                i = p;
                continue;
            }
            // Side-effect import: import "mod"
            if (p < code.len && (code[p] == '\'' || code[p] == '"')) {
                const sq = readQuotedString(code, p);
                if (sq != null) {
                    let stmt_end = sq.?.end;
                    if (stmt_end < code.len && code[stmt_end] == ';') stmt_end += 1;
                    try out.append(alloc, StaticImport {
                        code: code[stmt_start..stmt_end],
                        imports: "",
                        specifier: trim(sq.?.text),
                        start: stmt_start,
                        end: stmt_end,
                        is_type: false,
                    });
                    i = stmt_end;
                    continue;
                }
            }
            // Check `import type ...`
            let is_type = false;
            if (matchKeywordAt(code, p, "type")) {
                const after_type = skipWsAndComments(code, p + 4);
                if (after_type < code.len && code[after_type] != ',' && !matchKeywordAt(code, after_type, "from")) {
                    is_type = true;
                    p = after_type;
                }
            }
            const imports_start = p;
            // Scan until `from` followed by quoted string (respecting `{ ... }`)
            let found_from: usize? = null;
            let scan = p;
            while (scan < code.len) {
                const sc = code[scan];
                if (sc == ';') break;
                if (sc == '{') {
                    const close_b = findMatchingDelim(code, scan, '{', '}') orelse break;
                    scan = close_b + 1;
                    continue;
                }
                if (sc == '\'' || sc == '"') break;
                if (sc == 'f' && matchKeywordAt(code, scan, "from")) {
                    found_from = scan;
                    break;
                }
                scan += 1;
            }
            if (found_from != null) {
                const imports_raw = trim(code[imports_start..found_from.?]);
                const after_from = skipWsAndComments(code, found_from.? + 4);
                const sq = readQuotedString(code, after_from);
                if (sq != null) {
                    let stmt_end = sq.?.end;
                    if (stmt_end < code.len && code[stmt_end] == ';') stmt_end += 1;
                    if (!is_type) {
                        try out.append(alloc, StaticImport {
                            code: code[stmt_start..stmt_end],
                            imports: imports_raw,
                            specifier: trim(sq.?.text),
                            start: stmt_start,
                            end: stmt_end,
                            is_type: false,
                        });
                    }
                    i = stmt_end;
                    continue;
                }
            }
            i += 6;
            continue;
        }
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn findTypeImports(alloc: std.mem.Allocator, code: []const u8): ![]StaticImport {
    let out: std.ArrayListUnmanaged(StaticImport) = .empty;
    errdefer out.deinit(alloc);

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
            const stmt_start = i;
            let p = skipWsAndComments(code, i + 6);
            if (!matchKeywordAt(code, p, "type")) {
                i += 6;
                continue;
            }
            p = skipWsAndComments(code, p + 4);
            if (p >= code.len || code[p] == ',' || matchKeywordAt(code, p, "from")) {
                i += 6;
                continue;
            }
            const imports_start = p;
            let found_from: usize? = null;
            let scan = p;
            while (scan < code.len) {
                const sc = code[scan];
                if (sc == ';') break;
                if (sc == '{') {
                    const close_b = findMatchingDelim(code, scan, '{', '}') orelse break;
                    scan = close_b + 1;
                    continue;
                }
                if (sc == 'f' && matchKeywordAt(code, scan, "from")) {
                    found_from = scan;
                    break;
                }
                scan += 1;
            }
            if (found_from != null) {
                const imports_raw = trim(code[imports_start..found_from.?]);
                const after_from = skipWsAndComments(code, found_from.? + 4);
                const sq = readQuotedString(code, after_from);
                if (sq != null) {
                    let stmt_end = sq.?.end;
                    if (stmt_end < code.len && code[stmt_end] == ';') stmt_end += 1;
                    try out.append(alloc, StaticImport {
                        code: code[stmt_start..stmt_end],
                        imports: imports_raw,
                        specifier: trim(sq.?.text),
                        start: stmt_start,
                        end: stmt_end,
                        is_type: true,
                    });
                    i = stmt_end;
                    continue;
                }
            }
            i += 6;
            continue;
        }
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn parseStaticImport(alloc: std.mem.Allocator, matched: StaticImport): !ParsedStaticImport {
    let res = ParsedStaticImport {
        specifier: matched.specifier,
        start: matched.start,
        end: matched.end,
        is_type: matched.is_type,
    };
    errdefer res.deinit(alloc);

    const imp = trim(matched.imports);
    if (imp.len == 0) return res;

    let p: usize = 0;
    // Check default import before ',' or '{' or '*'
    if (imp[p] != '{' && imp[p] != '*') {
        if (id := readIdent(imp, p)) {
            res.default_import = id.text;
            p = skipWsAndComments(imp, id.end);
            if (p < imp.len && imp[p] == ',') {
                p = skipWsAndComments(imp, p + 1);
            }
        }
    }

    if (p < imp.len && imp[p] == '*') {
        p = skipWsAndComments(imp, p + 1);
        if (matchKeywordAt(imp, p, "as")) {
            p = skipWsAndComments(imp, p + 2);
            if (ns := readIdent(imp, p)) {
                res.namespaced_import = ns.text;
            }
        }
        return res;
    }

    if (p < imp.len && imp[p] == '{') {
        const close_b = findMatchingDelim(imp, p, '{', '}') orelse return res;
        const inner = imp[p + 1..close_b];
        let it = std.mem.splitScalar(u8, inner, ',');
        while (part := it.next()) {
            let item = trim(part);
            if (item.len == 0) continue;
            let item_is_type = matched.is_type;
            if (matchKeywordAt(item, 0, "type")) {
                const rest = trim(item[4..item.len]);
                if (rest.len > 0 && !std.mem.startsWith(u8, rest, "as ")) {
                    item_is_type = true;
                    item = rest;
                }
            }
            const as_idx = std.mem.indexOf(u8, item, " as ");
            if (as_idx != null) {
                const imported = trim(item[0..as_idx.?]);
                const local = trim(item[as_idx.? + 4..item.len]);
                try res.named_imports.append(alloc, NamedBinding {
                    imported: imported,
                    local: local,
                    is_type: item_is_type,
                });
            } else {
                try res.named_imports.append(alloc, NamedBinding {
                    imported: item,
                    local: item,
                    is_type: item_is_type,
                });
            }
        }
    }
    return res;
}

pub fn findDynamicImports(alloc: std.mem.Allocator, code: []const u8): ![]DynamicImport {
    let out: std.ArrayListUnmanaged(DynamicImport) = .empty;
    errdefer out.deinit(alloc);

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
            // Avoid property access like `foo.import(...)`
            if (i > 0 && code[i - 1] == '.') {
                i += 6;
                continue;
            }
            const p = skipWsAndComments(code, i + 6);
            if (p < code.len && code[p] == '(') {
                const close_p = findMatchingDelim(code, p, '(', ')');
                if (close_p != null) {
                    const expr = trim(code[p + 1..close_p.?]);
                    try out.append(alloc, DynamicImport {
                        code: code[i..close_p.? + 1],
                        expression: expr,
                        start: i,
                        end: close_p.? + 1,
                    });
                    i = close_p.? + 1;
                    continue;
                }
            }
        }
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

fn parseNamedExportList(alloc: std.mem.Allocator, inner: []const u8, names: *std.ArrayListUnmanaged([]const u8)): !void {
    let it = std.mem.splitScalar(u8, inner, ',');
    while (part := it.next()) {
        let item = trim(part);
        if (item.len == 0) continue;
        if (matchKeywordAt(item, 0, "type")) {
            const rest = trim(item[4..item.len]);
            if (rest.len > 0 && !std.mem.startsWith(u8, rest, "as ")) item = rest;
        }
        const as_idx = std.mem.indexOf(u8, item, " as ");
        if (as_idx != null) {
            const exported = trim(item[as_idx.? + 4..item.len]);
            if (exported.len > 0) try names.append(alloc, exported);
        } else {
            try names.append(alloc, item);
        }
    }
}

pub fn findExports(alloc: std.mem.Allocator, code: []const u8): ![]EsmExport {
    let out: std.ArrayListUnmanaged(EsmExport) = .empty;
    errdefer {
        for (k of 0..out.items.len) out.items[k].deinit(alloc);
        out.deinit(alloc);
    }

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
        if (c == 'e' && matchKeywordAt(code, i, "export") && isStatementBoundaryBefore(code, i)) {
            const stmt_start = i;
            let p = skipWsAndComments(code, i + 6);
            if (p >= code.len) break;

            // 1. export default ...
            if (matchKeywordAt(code, p, "default")) {
                let end_p = p + 7;
                while (end_p < code.len && code[end_p] != '\n' && code[end_p] != ';') end_p += 1;
                let exp = EsmExport {
                    kind: ExportKind.default_export,
                    code: code[stmt_start..end_p],
                    name: "default",
                    start: stmt_start,
                    end: end_p,
                };
                try exp.names.append(alloc, "default");
                try out.append(alloc, exp);
                i = end_p;
                continue;
            }

            // 2. export * [as ns] from "..."
            if (code[p] == '*') {
                p = skipWsAndComments(code, p + 1);
                let ns_name: ([]const u8)? = null;
                if (matchKeywordAt(code, p, "as")) {
                    p = skipWsAndComments(code, p + 2);
                    if (id := readIdent(code, p)) {
                        ns_name = id.text;
                        p = skipWsAndComments(code, id.end);
                    }
                }
                if (matchKeywordAt(code, p, "from")) {
                    p = skipWsAndComments(code, p + 4);
                    if (sq := readQuotedString(code, p)) {
                        let stmt_end = sq.end;
                        if (stmt_end < code.len && code[stmt_end] == ';') stmt_end += 1;
                        let exp = EsmExport {
                            kind: ExportKind.star,
                            code: code[stmt_start..stmt_end],
                            name: ns_name,
                            specifier: trim(sq.text),
                            start: stmt_start,
                            end: stmt_end,
                        };
                        if (ns_name != null) try exp.names.append(alloc, ns_name.?);
                        try out.append(alloc, exp);
                        i = stmt_end;
                        continue;
                    }
                }
            }

            // 3. export { ... } [from "..."]
            if (code[p] == '{') {
                if (close_b := findMatchingDelim(code, p, '{', '}')) {
                    const inner = code[p + 1..close_b];
                    let stmt_end = close_b + 1;
                    let spec: ([]const u8)? = null;
                    const after_b = skipWsAndComments(code, stmt_end);
                    if (matchKeywordAt(code, after_b, "from")) {
                        const after_from = skipWsAndComments(code, after_b + 4);
                        if (sq := readQuotedString(code, after_from)) {
                            spec = trim(sq.text);
                            stmt_end = sq.end;
                        }
                    }
                    if (stmt_end < code.len && code[stmt_end] == ';') stmt_end += 1;
                    let exp = EsmExport {
                        kind: ExportKind.named,
                        code: code[stmt_start..stmt_end],
                        specifier: spec,
                        start: stmt_start,
                        end: stmt_end,
                    };
                    try parseNamedExportList(alloc, inner, &exp.names);
                    if (exp.names.items.len == 1) exp.name = exp.names.items[0];
                    try out.append(alloc, exp);
                    i = stmt_end;
                    continue;
                }
            }

            // 4. Skip type-only exports (export type / export interface / export declare)
            if (matchKeywordAt(code, p, "type") || matchKeywordAt(code, p, "interface") || matchKeywordAt(code, p, "declare")) {
                i = p + 4;
                continue;
            }

            // 5. export [async] function / class / const / let / var / enum
            let decl_kw: ([]const u8)? = null;
            if (matchKeywordAt(code, p, "async")) {
                const p2 = skipWsAndComments(code, p + 5);
                if (matchKeywordAt(code, p2, "function")) {
                    decl_kw = "async function";
                    p = skipWsAndComments(code, p2 + 8);
                    if (p < code.len && code[p] == '*') p = skipWsAndComments(code, p + 1);
                }
            } else if (matchKeywordAt(code, p, "function")) {
                decl_kw = "function";
                p = skipWsAndComments(code, p + 8);
                if (p < code.len && code[p] == '*') p = skipWsAndComments(code, p + 1);
            } else if (matchKeywordAt(code, p, "class")) {
                decl_kw = "class";
                p = skipWsAndComments(code, p + 5);
            } else if (matchKeywordAt(code, p, "const")) {
                decl_kw = "const";
                p = skipWsAndComments(code, p + 5);
                if (matchKeywordAt(code, p, "enum")) {
                    decl_kw = "const enum";
                    p = skipWsAndComments(code, p + 4);
                }
            } else if (matchKeywordAt(code, p, "let")) {
                decl_kw = "let";
                p = skipWsAndComments(code, p + 3);
            } else if (matchKeywordAt(code, p, "var")) {
                decl_kw = "var";
                p = skipWsAndComments(code, p + 3);
            } else if (matchKeywordAt(code, p, "enum")) {
                decl_kw = "enum";
                p = skipWsAndComments(code, p + 4);
            }

            if (decl_kw != null) {
                if (p < code.len && (code[p] == '{' || code[p] == '[')) {
                    const open_ch = code[p];
                    const close_ch: u8 = if (open_ch == '{') '}' else ']';
                    if (close_d := findMatchingDelim(code, p, open_ch, close_ch)) {
                        const inner = code[p + 1..close_d];
                        let exp = EsmExport {
                            kind: ExportKind.named,
                            code: code[stmt_start..close_d + 1],
                            declaration: decl_kw,
                            start: stmt_start,
                            end: close_d + 1,
                        };
                        let it = std.mem.splitScalar(u8, inner, ',');
                        while (part := it.next()) {
                            const item = trim(part);
                            if (item.len == 0) continue;
                            const colon = std.mem.indexOfScalar(u8, item, ':');
                            const target = if (colon != null) trim(item[colon.? + 1..item.len]) else item;
                            const eq = std.mem.indexOfScalar(u8, target, '=');
                            const name_s = trim(if (eq != null) target[0..eq.?] else target);
                            if (name_s.len > 0) try exp.names.append(alloc, name_s);
                        }
                        try out.append(alloc, exp);
                        i = close_d + 1;
                        continue;
                    }
                } else if (id := readIdent(code, p)) {
                    let exp = EsmExport {
                        kind: ExportKind.declaration,
                        code: code[stmt_start..id.end],
                        name: id.text,
                        declaration: decl_kw,
                        start: stmt_start,
                        end: id.end,
                    };
                    try exp.names.append(alloc, id.text);
                    try out.append(alloc, exp);
                    i = id.end;
                    continue;
                }
            }
            i += 6;
            continue;
        }
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn findTypeExports(alloc: std.mem.Allocator, code: []const u8): ![]EsmExport {
    let out: std.ArrayListUnmanaged(EsmExport) = .empty;
    errdefer {
        for (k of 0..out.items.len) out.items[k].deinit(alloc);
        out.deinit(alloc);
    }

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
        if (c == 'e' && matchKeywordAt(code, i, "export") && isStatementBoundaryBefore(code, i)) {
            const stmt_start = i;
            let p = skipWsAndComments(code, i + 6);
            if (matchKeywordAt(code, p, "type")) {
                p = skipWsAndComments(code, p + 4);
                if (p < code.len && code[p] == '{') {
                    if (close_b := findMatchingDelim(code, p, '{', '}')) {
                        let stmt_end = close_b + 1;
                        let spec: ([]const u8)? = null;
                        const after_b = skipWsAndComments(code, stmt_end);
                        if (matchKeywordAt(code, after_b, "from")) {
                            const after_from = skipWsAndComments(code, after_b + 4);
                            if (sq := readQuotedString(code, after_from)) {
                                spec = trim(sq.text);
                                stmt_end = sq.end;
                            }
                        }
                        let exp = EsmExport {
                            kind: ExportKind.named,
                            code: code[stmt_start..stmt_end],
                            specifier: spec,
                            start: stmt_start,
                            end: stmt_end,
                            is_type: true,
                        };
                        try parseNamedExportList(alloc, code[p + 1..close_b], &exp.names);
                        try out.append(alloc, exp);
                        i = stmt_end;
                        continue;
                    }
                } else if (id := readIdent(code, p)) {
                    let exp = EsmExport {
                        kind: ExportKind.declaration,
                        code: code[stmt_start..id.end],
                        name: id.text,
                        declaration: "type",
                        start: stmt_start,
                        end: id.end,
                        is_type: true,
                    };
                    try exp.names.append(alloc, id.text);
                    try out.append(alloc, exp);
                    i = id.end;
                    continue;
                }
            } else if (matchKeywordAt(code, p, "interface")) {
                p = skipWsAndComments(code, p + 9);
                if (id := readIdent(code, p)) {
                    let exp = EsmExport {
                        kind: ExportKind.declaration,
                        code: code[stmt_start..id.end],
                        name: id.text,
                        declaration: "interface",
                        start: stmt_start,
                        end: id.end,
                        is_type: true,
                    };
                    try exp.names.append(alloc, id.text);
                    try out.append(alloc, exp);
                    i = id.end;
                    continue;
                }
            }
            i += 6;
            continue;
        }
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn findExportNames(alloc: std.mem.Allocator, code: []const u8): ![][]const u8 {
    let exports_list = try findExports(alloc, code);
    defer freeExports(alloc, exports_list);

    let names: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer names.deinit(alloc);
    for (i of 0..exports_list.len) {
        const exp_names = exports_list[i].names.items;
        for (j of 0..exp_names.len) {
            if (exp_names[j].len > 0) {
                try names.append(alloc, exp_names[j]);
            }
        }
    }
    return try names.toOwnedSlice(alloc);
}
