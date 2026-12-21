// dtor::diagnostics — Compile-time safety auditor & diagnostic formatter for #[dtor] usages
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { DtorAttr } from "./attrs.cp";
import { ParsedFn } from "./parse.cp";
import { ObjectFormat, TargetSpec } from "./target.cp";

/// Severity level for `dtor` static analysis diagnostics.
pub const DiagnosticLevel = enum {
    Error,
    Warning,
    Note,

    pub fn label(): []const u8 {
        return switch (_) {
            .Error => "error",
            .Warning => "warning",
            .Note => "note",
        };
    }
};

/// Single diagnostic finding produced by `auditDtorItem`.
pub struct DtorDiagnostic {
    pub level: DiagnosticLevel,
    pub code: []const u8,
    pub message: []u8,

    pub static fn init(allocator: std.mem.Allocator, level: DiagnosticLevel, code: []const u8, msg: []const u8): !DtorDiagnostic {
        return .{
            .level = level,
            .code = code,
            .message = try unsafe { allocator.dupe(u8, msg) },
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}[{s}]: {s}", .{ _.level.label(), _.code, _.message });
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.message); }
    }
}

/// Collection of diagnostics produced when auditing one or more `#[dtor]` items.
pub struct DtorAuditReport {
    pub items: std.ArrayList(DtorDiagnostic),

    pub static fn empty(): DtorAuditReport {
        return .{ .items = .empty };
    }

    pub fn push(*_, allocator: std.mem.Allocator, level: DiagnosticLevel, code: []const u8, msg: []const u8): !void {
        const d = try DtorDiagnostic.init(allocator, level, code, msg);
        try _.items.append(allocator, d);
    }

    pub fn errorCount(): usize {
        let count: usize = 0;
        for (it of _.items.items) {
            if (it.level == .Error) count += 1;
        }
        return count;
    }

    pub fn warningCount(): usize {
        let count: usize = 0;
        for (it of _.items.items) {
            if (it.level == .Warning) count += 1;
        }
        return count;
    }

    pub fn isClean(): bool {
        return _.errorCount() == 0;
    }

    pub fn totalCount(): usize {
        return _.items.items.len;
    }

    pub fn formatAll(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (i > 0) try out.appendByte('\n');
            const line = try _.items.items[i].format(allocator);
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        }
        return try out.toOwnedSlice();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) _.items.items[i].deinit(allocator);
        _.items.deinit(allocator);
    }
}

/// Reserved ELF `.fini_array` priority threshold (`0..=100` reserved for C runtime implementation).
pub const ELF_RESERVED_PRIORITY_MAX: u16 = 100;

/// Audit a single `#[dtor]` function and attribute against a target triple, recording errors/warnings/notes.
pub fn auditDtorItem(
    allocator: std.mem.Allocator,
    func: *const ParsedFn,
    attr: *const DtorAttr,
    target: TargetSpec,
): !DtorAuditReport {
    let report = DtorAuditReport.empty();
    errdefer report.deinit(allocator);

    if (func.is_async) {
        try report.push(allocator, .Error, "DTOR001", "async functions cannot be registered as global destructors");
    }
    if (func.is_const) {
        try report.push(allocator, .Error, "DTOR002", "const functions cannot be registered as global destructors");
    }
    if (func.has_generics) {
        try report.push(allocator, .Error, "DTOR003", "generic functions cannot be placed in linker destructor sections");
    }
    if (func.param_count != 0) {
        try report.push(allocator, .Error, "DTOR004", "destructor functions must take zero parameters");
    }
    if (!func.isValidDtorName()) {
        try report.push(allocator, .Error, "DTOR005", "destructor function name must be a valid ASCII identifier");
    }

    if (prio := attr.priority) {
        if (prio <= ELF_RESERVED_PRIORITY_MAX) {
            try report.push(allocator, .Warning, "DTOR101", "priority 0..=100 is reserved for the C runtime; prefer 101..=65535");
        }
        if (target.objectFormat() != .Elf) {
            try report.push(allocator, .Warning, "DTOR102", "numeric destructor priority is only supported on ELF targets");
        }
    }

    if (attr.at_module_exit and target.objectFormat() == .MachO) {
        try report.push(allocator, .Note, "DTOR201", "macOS __mod_term_func runs during dyld image teardown; avoid std::thread TLS access");
    }
    if (attr.at_module_exit and target.objectFormat() == .Coff) {
        try report.push(allocator, .Note, "DTOR202", "Windows .CRT$XPU runs inside DllMain/CRT shutdown; avoid loader-lock deadlocks");
    }
    if (attr.used_mode == .Linker and !target.has_used_linker) {
        try report.push(allocator, .Warning, "DTOR103", "used(linker) is not supported on this target and will fall back to #[used]");
    }
    if (target.objectFormat() == .Wasm) {
        try report.push(allocator, .Error, "DTOR006", "WebAssembly targets do not support native OS global destructors");
    }

    return report;
}

/// Check a slice of function names for duplicate non-anonymous destructor symbols.
pub fn hasDuplicateDtorName(names: []const []const u8): bool {
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        let j: usize = i + 1;
        while (j < names.len) : (j += 1) {
            if (std.mem.eql(u8, names[i], names[j])) return true;
        }
    }
    return false;
}
