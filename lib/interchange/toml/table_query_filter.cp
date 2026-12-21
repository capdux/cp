// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Predicate-based filtering, grouping, aggregation, and CSV export over TOML `[[array.of.tables]]` collections.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TomlValue, TomlValueKind, TomlTable, TomlArray } from "./map.cp";

/// Compile-time feature gate for `[[array.of.tables]]` predicate queries and aggregations.
const FEATURE_TOML_AOT_QUERY: bool = true;

/// Comparison operator for `TomlFilterPredicate`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlFilterOp: u8 {
    /// Field equals target value.
    Eq = 0,
    /// Field does not equal target value.
    Ne = 1,
    /// Numeric or string field is strictly greater than target.
    Gt = 2,
    /// Numeric or string field is greater than or equal to target.
    Ge = 3,
    /// Numeric or string field is strictly less than target.
    Lt = 4,
    /// Numeric or string field is less than or equal to target.
    Le = 5,
    /// String field contains substring target.
    Contains = 6,
    /// String field starts with prefix target.
    StartsWith = 7,
    /// String field ends with suffix target.
    EndsWith = 8,
    /// Key exists in table regardless of value.
    Exists = 9,
}

/// Declarative filter predicate evaluated against each `TomlTable` row in an `[[array.of.tables]]`.
@[Copy, Clone, Debug]
pub struct TomlFilterPredicate {
    /// Column / key name to inspect in each row table.
    pub field: []const u8 = "",
    /// Comparison operator.
    pub op: TomlFilterOp = .Eq,
    /// String operand (for string comparisons).
    pub str_operand: []const u8 = "",
    /// Integer operand (for integer comparisons).
    pub int_operand: i64 = 0,
    /// Float operand (for float comparisons).
    pub float_operand: f64 = 0.0,
    /// Boolean operand (for boolean comparisons).
    pub bool_operand: bool = false,
    /// Expected operand kind (`.String`, `.Integer`, `.Float`, `.Boolean`).
    pub operand_kind: TomlValueKind = .String,

    /// Creates a string equality predicate (`field == val`).
    pub static fn strEq(field: []const u8, val: []const u8): TomlFilterPredicate {
        return TomlFilterPredicate{ field: field, op: .Eq, str_operand: val, operand_kind: .String };
    }

    /// Creates a string substring predicate (`field contains needle`).
    pub static fn strContains(field: []const u8, needle: []const u8): TomlFilterPredicate {
        return TomlFilterPredicate{ field: field, op: .Contains, str_operand: needle, operand_kind: .String };
    }

    /// Creates an integer comparison predicate (`field <op> val`).
    pub static fn intCmp(field: []const u8, op: TomlFilterOp, val: i64): TomlFilterPredicate {
        return TomlFilterPredicate{ field: field, op: op, int_operand: val, operand_kind: .Integer };
    }

    /// Creates a float comparison predicate (`field <op> val`).
    pub static fn floatCmp(field: []const u8, op: TomlFilterOp, val: f64): TomlFilterPredicate {
        return TomlFilterPredicate{ field: field, op: op, float_operand: val, operand_kind: .Float };
    }

    /// Creates a boolean equality predicate (`field == val`).
    pub static fn boolEq(field: []const u8, val: bool): TomlFilterPredicate {
        return TomlFilterPredicate{ field: field, op: .Eq, bool_operand: val, operand_kind: .Boolean };
    }

    /// Creates an existence predicate (`field` present).
    pub static fn exists(field: []const u8): TomlFilterPredicate {
        return TomlFilterPredicate{ field: field, op: .Exists };
    }

    /// Evaluates this predicate against a single `TomlTable` row.
    pub fn matches(row: *const TomlTable): bool {
        let idx_opt = row.indexOf(_.field);
        if (_.op == .Exists) {
            return idx_opt != null;
        }
        if (idx := idx_opt) {
            let v = &row.slots.items[idx].value;
            if (_.operand_kind == .String and v.kind == .String) {
                return evalStrOp(v.str_val, _.op, _.str_operand);
            }
            if (_.operand_kind == .Integer and v.kind == .Integer) {
                return evalIntOp(v.int_val, _.op, _.int_operand);
            }
            if (_.operand_kind == .Float and (v.kind == .Float or v.kind == .Integer)) {
                let actual: f64 = if (v.kind == .Float) { v.float_val } else { @floatFromInt(v.int_val) };
                return evalFloatOp(actual, _.op, _.float_operand);
            }
            if (_.operand_kind == .Boolean and v.kind == .Boolean) {
                if (_.op == .Eq) { return v.bool_val == _.bool_operand; }
                if (_.op == .Ne) { return v.bool_val != _.bool_operand; }
                return false;
            }
        }
        return false;
    }
}

fn evalStrOp(actual: []const u8, op: TomlFilterOp, target: []const u8): bool {
    switch (op) {
        .Eq => return std.mem.eql(u8, actual, target),
        .Ne => return !std.mem.eql(u8, actual, target),
        .Gt => return std.mem.order(u8, actual, target) == .gt,
        .Ge => {
            let ord = std.mem.order(u8, actual, target);
            return ord == .gt or ord == .eq;
        },
        .Lt => return std.mem.order(u8, actual, target) == .lt,
        .Le => {
            let ord = std.mem.order(u8, actual, target);
            return ord == .lt or ord == .eq;
        },
        .Contains => return std.mem.indexOf(u8, actual, target) != null,
        .StartsWith => return std.mem.startsWith(u8, actual, target),
        .EndsWith => return std.mem.endsWith(u8, actual, target),
        .Exists => return true,
    }
}

fn evalIntOp(actual: i64, op: TomlFilterOp, target: i64): bool {
    switch (op) {
        .Eq => return actual == target,
        .Ne => return actual != target,
        .Gt => return actual > target,
        .Ge => return actual >= target,
        .Lt => return actual < target,
        .Le => return actual <= target,
        else => return false,
    }
}

fn evalFloatOp(actual: f64, op: TomlFilterOp, target: f64): bool {
    switch (op) {
        .Eq => return actual == target,
        .Ne => return actual != target,
        .Gt => return actual > target,
        .Ge => return actual >= target,
        .Lt => return actual < target,
        .Le => return actual <= target,
        else => return false,
    }
}

/// Filters an `[[array.of.tables]]` (`TomlArray` of tables) retaining rows that satisfy ALL `predicates`.
@cfg(FEATURE_TOML_AOT_QUERY)
pub fn filterArrayOfTables(
    allocator: std.mem.Allocator,
    rows: *const TomlArray,
    predicates: []const TomlFilterPredicate,
): !TomlArray {
    let out = ManagedVec<TomlValue>.init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < rows.items.len) {
        if (rows.items[i].kind == .Table) {
            let all_ok = true;
            let p: usize = 0;
            while (p < predicates.len) {
                if (!predicates[p].matches(&rows.items[i].table_val)) {
                    all_ok = false;
                    break;
                }
                p += 1;
            }
            if (all_ok) {
                out.push(try rows.items[i].deepClone(allocator)) catch return error.OutOfMemory;
            }
        }
        i += 1;
    }
    return out;
}

/// Summary statistics produced by `aggregateIntColumn`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct IntColumnAggregate {
    /// Number of rows with an integer value in `field`.
    pub count: usize = 0,
    /// Sum of all integer values.
    pub sum: i64 = 0,
    /// Minimum observed value (valid when `count > 0`).
    pub min: i64 = 0,
    /// Maximum observed value (valid when `count > 0`).
    pub max: i64 = 0,

    /// Computes integer mean (or `0.0` when `count == 0`).
    pub fn average(): f64 {
        if (_.count == 0) {
            return 0.0;
        }
        let s: f64 = @floatFromInt(_.sum);
        let c: f64 = @floatFromInt(_.count);
        return s / c;
    }
}

/// Aggregates an integer column across all table rows in `rows`.
@cfg(FEATURE_TOML_AOT_QUERY)
pub fn aggregateIntColumn(rows: *const TomlArray, field: []const u8): IntColumnAggregate {
    let agg = IntColumnAggregate{};
    let i: usize = 0;
    while (i < rows.items.len) {
        if (rows.items[i].kind == .Table) {
            if (idx := rows.items[i].table_val.indexOf(field)) {
                let v = &rows.items[i].table_val.slots.items[idx].value;
                if (v.kind == .Integer) {
                    if (agg.count == 0) {
                        agg.min = v.int_val;
                        agg.max = v.int_val;
                    } else {
                        if (v.int_val < agg.min) { agg.min = v.int_val; }
                        if (v.int_val > agg.max) { agg.max = v.int_val; }
                    }
                    agg.sum += v.int_val;
                    agg.count += 1;
                }
            }
        }
        i += 1;
    }
    return agg;
}

/// Exports selected `columns` of an `[[array.of.tables]]` into RFC 4180 CSV format.
@cfg(FEATURE_TOML_AOT_QUERY)
pub fn exportArrayOfTablesToCsv(
    allocator: std.mem.Allocator,
    rows: *const TomlArray,
    columns: []const []const u8,
): ![]u8 {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    // Header row
    let c: usize = 0;
    while (c < columns.len) {
        if (c > 0) { out.appendByte(',') catch return error.OutOfMemory; }
        try writeCsvCell(allocator, columns[c], &out);
        c += 1;
    }
    out.appendByte('\n') catch return error.OutOfMemory;

    // Data rows
    let r: usize = 0;
    while (r < rows.items.len) {
        if (rows.items[r].kind == .Table) {
            let tbl = &rows.items[r].table_val;
            let col: usize = 0;
            while (col < columns.len) {
                if (col > 0) { out.appendByte(',') catch return error.OutOfMemory; }
                if (idx := tbl.indexOf(columns[col])) {
                    try writeCsvValue(allocator, &tbl.slots.items[idx].value, &out);
                }
                col += 1;
            }
            out.appendByte('\n') catch return error.OutOfMemory;
        }
        r += 1;
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

fn writeCsvValue(allocator: std.mem.Allocator, v: *const TomlValue, out: *OwnedBytes): !void {
    switch (v.kind) {
        .String => try writeCsvCell(allocator, v.str_val, out),
        .Boolean => {
            if (v.bool_val) { out.appendSlice("true") catch return error.OutOfMemory; } else { out.appendSlice("false") catch return error.OutOfMemory; }
        },
        .Integer => {
            let tmp: [32]u8 = undefined;
            let s = std.fmt.bufPrint(&tmp, "{d}", .{v.int_val}) catch return error.OutOfMemory;
            out.appendSlice(s) catch return error.OutOfMemory;
        },
        .Float => {
            let tmp: [64]u8 = undefined;
            let s = std.fmt.bufPrint(&tmp, "{d}", .{v.float_val}) catch return error.OutOfMemory;
            out.appendSlice(s) catch return error.OutOfMemory;
        },
        .Datetime => {
            let s = try v.datetime_val.toTomlString(allocator);
            defer {
                unsafe {
                    allocator.free(s);
                }
            }
            try writeCsvCell(allocator, s, out);
        },
        else => {},
    }
}

fn writeCsvCell(allocator: std.mem.Allocator, text: []const u8, out: *OwnedBytes): !void {
    let needs_quote = false;
    let i: usize = 0;
    while (i < text.len) {
        let b = text[i];
        if (b == ',' or b == '"' or b == '\n' or b == '\r') {
            needs_quote = true;
            break;
        }
        i += 1;
    }
    if (!needs_quote) {
        out.appendSlice(text) catch return error.OutOfMemory;
        return;
    }
    out.appendByte('"') catch return error.OutOfMemory;
    let j: usize = 0;
    while (j < text.len) {
        if (text[j] == '"') {
            out.appendSlice("\"\"") catch return error.OutOfMemory;
        } else {
            out.appendByte(text[j]) catch return error.OutOfMemory;
        }
        j += 1;
    }
    out.appendByte('"') catch return error.OutOfMemory;
}
