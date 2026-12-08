// ES Modules import/export lowering plugin (port of import-export-plugin.js).
// Transforms ES import/export declarations into CommonJS require/exports statements
// with Metro importDefault/importAll helpers, __esModule marker, and optional require.resolve.

const std = @import("std");
import {
    Expr,
    ExprKind,
    Stmt,
    StmtKind,
    Program,
    ImportSpec,
    ExportSpec,
    allocStmt,
    appendQuotedString,
} from "./ast.cp";

pub struct ImportExportOptions {
    pub import_default: []const u8 = "_$$_IMPORT_DEFAULT",
    pub import_all: []const u8 = "_$$_IMPORT_ALL",
    pub resolve: bool = false,
    pub out_is_es_module: bool = true,
}

pub struct ExportAllEntry {
    pub file: []const u8 = "",
    pub line: u32 = 1,
}

pub struct ExportNamedEntry {
    pub local: []const u8 = "",
    pub remote: []const u8 = "",
    pub line: u32 = 1,
}

pub struct ExportDefaultEntry {
    pub local: []const u8 = "",
    pub line: u32 = 1,
}

pub struct ImportExportResult {
    pub is_es_module: bool = false,
    pub imports_lowered: usize = 0,
    pub exports_lowered: usize = 0,
    pub export_all_count: usize = 0,
    pub export_default_count: usize = 0,
    pub export_named_count: usize = 0,
}

fn formatModuleArg(allocator: std.mem.Allocator, source: []const u8, resolve: bool): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (resolve) {
        try out.appendSlice(allocator, "require.resolve(");
        try appendQuotedString(allocator, &out, source);
        try out.append(allocator, ')');
    } else {
        try appendQuotedString(allocator, &out, source);
    }
    return out.toOwnedSlice(allocator);
}

fn makeRawStmt(allocator: std.mem.Allocator, code: []const u8, line: u32): !*Stmt {
    return allocStmt(allocator, Stmt{
        kind: StmtKind.RawStmt,
        raw_code: code,
        line: line,
    });
}

/// Apply the Metro import-export-plugin lowering pass to a Program.
pub fn importExportPlugin(
    allocator: std.mem.Allocator,
    program: *Program,
    opts: ImportExportOptions,
): !ImportExportResult {
    let res = ImportExportResult{};
    let import_stmts = std.ArrayList(*Stmt).empty;
    defer import_stmts.deinit(allocator);
    let body_stmts = std.ArrayList(*Stmt).empty;
    defer body_stmts.deinit(allocator);
    let export_named = std.ArrayList(ExportNamedEntry).empty;
    defer export_named.deinit(allocator);
    let export_default = std.ArrayList(ExportDefaultEntry).empty;
    defer export_default.deinit(allocator);
    let export_all = std.ArrayList(ExportAllEntry).empty;
    defer export_all.deinit(allocator);

    for (stmt of program.body.items) {
        if (stmt.kind == StmtKind.Removed) continue;
        if (stmt.is_type_only) {
            continue;
        }
        switch (stmt.kind) {
            StmtKind.ImportDecl => {
                res.imports_lowered += 1;
                const mod_arg = try formatModuleArg(allocator, stmt.source, opts.resolve);
                defer allocator.free(mod_arg);

                if (stmt.import_specs.len == 0) {
                    const code = try std.fmt.allocPrint(allocator, "require({s});", .{mod_arg});
                    try import_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                } else {
                    // Check if any spec is namespace or default vs named
                    let shared_req_uid: ([]u8)? = null;
                    let named_count: usize = 0;
                    for (sp of stmt.import_specs) {
                        if (!sp.is_default and !sp.is_namespace) named_count += 1;
                    }
                    if (named_count > 1) {
                        shared_req_uid = try program.scope.generateUid(allocator, stmt.source);
                        const req_code = try std.fmt.allocPrint(allocator, "var {s} = require({s});", .{ shared_req_uid.?, mod_arg });
                        try import_stmts.append(allocator, try makeRawStmt(allocator, req_code, stmt.line));
                    }
                    for (sp of stmt.import_specs) {
                        if (sp.is_namespace) {
                            const code = try std.fmt.allocPrint(allocator, "var {s} = {s}({s});", .{ sp.local, opts.import_all, mod_arg });
                            try import_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                        } else if (sp.is_default) {
                            const code = try std.fmt.allocPrint(allocator, "var {s} = {s}({s});", .{ sp.local, opts.import_default, mod_arg });
                            try import_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                        } else {
                            if (uid := shared_req_uid) {
                                const code = try std.fmt.allocPrint(allocator, "var {s} = {s}.{s};", .{ sp.local, uid, sp.imported });
                                try import_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                            } else {
                                const code = try std.fmt.allocPrint(allocator, "var {s} = require({s}).{s};", .{ sp.local, mod_arg, sp.imported });
                                try import_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                            }
                        }
                    }
                }
            },
            StmtKind.ExportAll => {
                res.exports_lowered += 1;
                res.export_all_count += 1;
                try export_all.append(allocator, ExportAllEntry{ file: stmt.source, line: stmt.line });
                const mod_arg = try formatModuleArg(allocator, stmt.source, opts.resolve);
                defer allocator.free(mod_arg);
                const req_uid = try program.scope.generateUid(allocator, stmt.source);
                const key_uid = try program.scope.generateUid(allocator, "key");
                const c1 = try std.fmt.allocPrint(allocator, "var {s} = require({s});", .{ req_uid, mod_arg });
                const c2 = try std.fmt.allocPrint(
                    allocator,
                    "for (var {s} in {s}) {{ if ({s} === \"default\" || {s} === \"__esModule\") continue; exports[{s}] = {s}[{s}]; }}",
                    .{ key_uid, req_uid, key_uid, key_uid, key_uid, req_uid, key_uid },
                );
                try import_stmts.append(allocator, try makeRawStmt(allocator, c1, stmt.line));
                try import_stmts.append(allocator, try makeRawStmt(allocator, c2, stmt.line));
            },
            StmtKind.ExportDefault => {
                res.exports_lowered += 1;
                res.export_default_count += 1;
                const local_name: []const u8 = if (stmt.id.len > 0) stmt.id else try program.scope.generateUid(allocator, "default");
                try export_default.append(allocator, ExportDefaultEntry{ local: local_name, line: stmt.line });
                if (stmt.is_declaration and stmt.raw_code.len > 0) {
                    try body_stmts.append(allocator, try makeRawStmt(allocator, stmt.raw_code, stmt.line));
                } else if (stmt.init_expr != null) {
                    const decl = try allocStmt(allocator, Stmt{
                        kind: StmtKind.VarDecl,
                        var_kind: "var",
                        id: local_name,
                        init_expr: stmt.init_expr,
                        line: stmt.line,
                    });
                    try body_stmts.append(allocator, decl);
                } else if (stmt.raw_code.len > 0) {
                    const code = try std.fmt.allocPrint(allocator, "var {s} = {s};", .{ local_name, stmt.raw_code });
                    try body_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                }
            },
            StmtKind.ExportNamed => {
                res.exports_lowered += 1;
                if (stmt.source.len > 0) {
                    // Re-export: export { a as b } from "src"
                    const mod_arg = try formatModuleArg(allocator, stmt.source, opts.resolve);
                    defer allocator.free(mod_arg);
                    for (sp of stmt.export_specs) {
                        const uid = try program.scope.generateUid(allocator, sp.local);
                        if (std.mem.eql(u8, sp.local, "default")) {
                            const code = try std.fmt.allocPrint(allocator, "var {s} = {s}({s});", .{ uid, opts.import_default, mod_arg });
                            try import_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                        } else if (std.mem.eql(u8, sp.local, "*")) {
                            const code = try std.fmt.allocPrint(allocator, "var {s} = {s}({s});", .{ uid, opts.import_all, mod_arg });
                            try import_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                        } else {
                            const code = try std.fmt.allocPrint(allocator, "var {s} = require({s}).{s};", .{ uid, mod_arg, sp.local });
                            try import_stmts.append(allocator, try makeRawStmt(allocator, code, stmt.line));
                        }
                        try export_named.append(allocator, ExportNamedEntry{ local: uid, remote: sp.exported, line: stmt.line });
                        res.export_named_count += 1;
                    }
                } else {
                    if (stmt.is_declaration) {
                        if (stmt.raw_code.len > 0) {
                            try body_stmts.append(allocator, try makeRawStmt(allocator, stmt.raw_code, stmt.line));
                        } else if (stmt.id.len > 0 and stmt.init_expr != null) {
                            const decl = try allocStmt(allocator, Stmt{
                                kind: StmtKind.VarDecl,
                                var_kind: stmt.var_kind,
                                id: stmt.id,
                                init_expr: stmt.init_expr,
                                line: stmt.line,
                            });
                            try body_stmts.append(allocator, decl);
                        }
                    }
                    for (sp of stmt.export_specs) {
                        try export_named.append(allocator, ExportNamedEntry{ local: sp.local, remote: sp.exported, line: stmt.line });
                        res.export_named_count += 1;
                    }
                }
            },
            else => {
                try body_stmts.append(allocator, stmt);
            },
        }
    }

    const has_exports = export_default.items.len > 0 or export_named.items.len > 0 or export_all.items.len > 0;
    res.is_es_module = has_exports;

    let final_body = std.ArrayList(*Stmt).empty;
    errdefer final_body.deinit(allocator);

    if (has_exports and opts.out_is_es_module) {
        try final_body.append(allocator, try makeRawStmt(
            allocator,
            "Object.defineProperty(exports, '__esModule', {value: true});",
            1,
        ));
    }

    for (s of import_stmts.items) try final_body.append(allocator, s);
    for (s of body_stmts.items) try final_body.append(allocator, s);

    for (ed of export_default.items) {
        const code = try std.fmt.allocPrint(allocator, "exports.default = {s};", .{ed.local});
        try final_body.append(allocator, try makeRawStmt(allocator, code, ed.line));
    }
    for (en of export_named.items) {
        const code = try std.fmt.allocPrint(allocator, "exports.{s} = {s};", .{ en.remote, en.local });
        try final_body.append(allocator, try makeRawStmt(allocator, code, en.line));
    }

    program.body.deinit(allocator);
    program.body = final_body;
    return res;
}
