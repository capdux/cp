// Tabled derive helpers, display formatters, Col/Row combinator macros/helpers, and assertion utilities.
// Ported from `tabled/src/{tabled.rs, derive/mod.rs, derive/display/mod.rs, macros/col.rs, macros/row.rs, assert/mod.rs}`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { Position, getLineWidth, getTextDimension } from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Concat } from "./layout_ext.cp";
import { Table, TableOption } from "./tables.cp";

/// Schema describing column headers and field extraction for structured types.
/// Mirrors `tabled::Tabled` metadata (`LENGTH`, `headers()`, `fields()`).
pub struct TabledSchema {
    pub headers: []const []const u8,

    pub static fn init(headers: []const []const u8): TabledSchema {
        return TabledSchema { .headers = headers };
    }

    pub fn length(): usize {
        return _.headers.len;
    }

    /// Creates a `Builder` pre-populated with this schema's header row.
    pub fn toBuilder(alloc: std.mem.Allocator): !Builder {
        let b = Builder.new();
        errdefer b.deinit(alloc);
        * = try b.setHeader(alloc, _.headers);
        return b;
    }
}

/// Owned single row of formatted field strings produced by a `Tabled` struct.
pub struct TabledRow {
    pub fields: ManagedVec<[]u8>? = null,

    pub static fn init(): TabledRow {
        return TabledRow {};
    }

    fn ensureFields(*_, alloc: std.mem.Allocator): *ManagedVec<[]u8> {
        if (_.fields == null) {
            _.fields = ManagedVec<[]u8>.init(alloc);
        }
        return &_.fields.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.fields != null) {
            for (f of _.fields.?.items) unsafe { alloc.free(f); }
            _.fields.?.deinit();
            _.fields = null;
        }
    }

    pub fn pushStr(*_, alloc: std.mem.Allocator, val: []const u8): !void {
        try _.ensureFields(alloc).push(try unsafe { alloc.dupe(u8, val) });
    }

    pub fn pushInt(*_, alloc: std.mem.Allocator, val: i64): !void {
        try _.ensureFields(alloc).push(try std.fmt.allocPrint(alloc, "{d}", .{ val }));
    }

    pub fn pushUint(*_, alloc: std.mem.Allocator, val: u64): !void {
        try _.ensureFields(alloc).push(try std.fmt.allocPrint(alloc, "{d}", .{ val }));
    }

    pub fn pushFloat(*_, alloc: std.mem.Allocator, val: f64): !void {
        try _.ensureFields(alloc).push(try std.fmt.allocPrint(alloc, "{d:.2}", .{ val }));
    }

    pub fn pushBool(*_, alloc: std.mem.Allocator, val: bool): !void {
        try _.ensureFields(alloc).push(try unsafe { alloc.dupe(u8, if (val) "true" else "false") });
    }

    pub fn pushOptionStr(*_, alloc: std.mem.Allocator, val: ([]const u8)?, default_str: []const u8): !void {
        const s = displayOption(val, default_str);
        try _.ensureFields(alloc).push(try unsafe { alloc.dupe(u8, s) });
    }

    /// Appends this row into a `Builder`.
    pub fn pushToBuilder(alloc: std.mem.Allocator, builder: *Builder): !void {
        let slices = ManagedVec<[]const u8>.init(alloc);
        if (fs := _.fields) {
            for (f of fs.items) {
                try slices.push(f);
            }
        }
        * = try builder.pushRecord(alloc, slices.items);
    }
}

// ---- Display Helpers (mirroring `tabled::derive::display`) ----

/// Formats an optional string, returning `default_str` when `null`.
pub fn displayOption(opt: ([]const u8)?, default_str: []const u8): []const u8 {
    if (v := opt) return v;
    return default_str;
}

/// Formats an optional string, returning `""` when `null`.
pub fn displayOptionEmpty(opt: ([]const u8)?): []const u8 {
    return displayOption(opt, "");
}

/// Formats a boolean as `"true"` or `"false"`.
pub fn displayBool(v: bool): []const u8 {
    return if (v) "true" else "false";
}

/// Formats a signed 64-bit integer into an owned decimal string.
pub fn displayInt(alloc: std.mem.Allocator, v: i64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{d}", .{ v });
}

/// Formats an unsigned 64-bit integer into an owned decimal string.
pub fn displayUint(alloc: std.mem.Allocator, v: u64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{d}", .{ v });
}

/// Formats a floating-point value into an owned string.
pub fn displayFloat(alloc: std.mem.Allocator, v: f64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{d}", .{ v });
}

/// Joins a slice of strings with `sep` (e.g. `", "`).
/// Mirrors `tabled::derive::display::display_slice`.
pub fn displaySlice(alloc: std.mem.Allocator, items: []const []const u8, sep: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < items.len) {
        defer i += 1;
        if (i > 0) {
            try out.appendSlice(sep);
        }
        try out.appendSlice(items[i]);
    }
    return try out.toOwnedSlice();
}

/// Key-value pair for `displayMap`.
pub struct MapEntry {
    pub key: []const u8,
    pub value: []const u8,
}

/// Formats a slice of key-value pairs as `k=v` lines separated by `entry_sep`.
pub fn displayMap(
    alloc: std.mem.Allocator,
    entries: []const MapEntry,
    kv_sep: []const u8,
    entry_sep: []const u8,
): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < entries.len) {
        defer i += 1;
        if (i > 0) {
            try out.appendSlice(entry_sep);
        }
        try out.appendSlice(entries[i].key);
        try out.appendSlice(kv_sep);
        try out.appendSlice(entries[i].value);
    }
    return try out.toOwnedSlice();
}

// ---- `Row` & `Col` Table Combinators (mirroring `row![]` and `col![]` macros) ----

/// Combines multiple `Table`s side-by-side in a single row (mirroring `tabled::row![t1, t2, ...]`).
pub struct Row {
    pub static fn combine(alloc: std.mem.Allocator, tables: []const *const Table): !Table {
        let result = try Table.empty(alloc);
        errdefer result.deinit(alloc);
        if (tables.len == 0) return result;

        result.records.deinit(alloc);
        result.records = try tables[0].records.clone(alloc);

        let i: usize = 1;
        while (i < tables.len) {
            defer i += 1;
            * = try result.with(alloc, TableOption.concat(Concat.horizontal(&tables[i].records)));
        }
        return result;
    }

    /// Creates a 1-row `Table` from a list of string cells.
    pub static fn fromCells(alloc: std.mem.Allocator, cells: []const []const u8): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);
        * = try b.pushRecord(alloc, cells);
        return try b.build(alloc);
    }
}

/// Stacks multiple `Table`s vertically in a single column (mirroring `tabled::col![t1, t2, ...]`).
pub struct Col {
    pub static fn combine(alloc: std.mem.Allocator, tables: []const *const Table): !Table {
        let result = try Table.empty(alloc);
        errdefer result.deinit(alloc);
        if (tables.len == 0) return result;

        result.records.deinit(alloc);
        result.records = try tables[0].records.clone(alloc);

        let i: usize = 1;
        while (i < tables.len) {
            defer i += 1;
            * = try result.with(alloc, TableOption.concat(Concat.vertical(&tables[i].records)));
        }
        return result;
    }

    /// Creates a 1-column `Table` from a list of string cells.
    pub static fn fromCells(alloc: std.mem.Allocator, cells: []const []const u8): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);
        * = try b.pushColumn(alloc, cells);
        return try b.build(alloc);
    }
}

// ---- Table Assertion Helpers (mirroring `tabled::assert`) ----

/// Verifies that a rendered table string has uniform line widths and matches expected dimensions.
pub fn assertTableWidth(rendered: []const u8, expected_width: usize): !void {
    const dim = getTextDimension(rendered);
    if (dim.max_width != expected_width) {
        return error.TableWidthMismatch;
    }
}

/// Verifies that a rendered table string has the expected number of lines.
pub fn assertTableHeight(rendered: []const u8, expected_height: usize): !void {
    const dim = getTextDimension(rendered);
    if (dim.count_lines != expected_height) {
        return error.TableHeightMismatch;
    }
}

/// Verifies that every line in a rendered table has the exact same display width.
pub fn assertTableUniformWidth(rendered: []const u8): !void {
    let it = std.mem.splitScalar(u8, rendered, '\n');
    let first_w: usize? = null;
    while (ln := it.next()) {
        const w = getLineWidth(ln);
        if (fw := first_w) {
            if (w != fw) return error.TableNonUniformWidth;
        } else {
            first_w = w;
        }
    }
}

/// Verifies that a rendered table string exactly equals `expected`.
pub fn assertTableEq(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        return error.TableOutputMismatch;
    }
}
