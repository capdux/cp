// @cap/json-schema — Pure-CP JSON Schema Draft 2020-12 validator & LLM tool-call argument repair-diagnostic generator.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");

pub const MAX_DEPTH: usize = 64;
pub const DEFAULT_MAX_ERRORS: usize = 32;

pub err JsonSchemaError {
    InvalidSchemaJson,
    InvalidInstanceJson,
    MaxDepthExceeded,
    OutOfMemory,
}

/// Configurable validation options.
pub struct ValidationOptions {
    max_errors: usize = DEFAULT_MAX_ERRORS,
    max_depth: usize = MAX_DEPTH,
}

/// A single structured JSON Schema validation violation with JSONPath, keyword, and concise repair guidance.
pub struct ValidationErrorItem {
    path: []u8,
    keyword: []u8,
    message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.path);
        alloc.free(_.keyword);
        alloc.free(_.message);
    }
}

/// Deterministic RAII validation report owning all collected `ValidationErrorItem` entries.
/// Supports both automatic scope-exit `~init()` and explicit idempotent `deinit()`.
pub struct ValidationReport {
    alloc: std.mem.Allocator,
    errors: std.ArrayListUnmanaged(ValidationErrorItem) = .empty,
    max_errors: usize = DEFAULT_MAX_ERRORS,
    total_errors: usize = 0,
    truncated: bool = false,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, max_errors: usize): ValidationReport {
        return ValidationReport {
            alloc: alloc,
            errors: .empty,
            max_errors: max_errors,
            total_errors: 0,
            truncated: false,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.errors.items.len) {
                _.errors.items[i].deinit(_.alloc);
                i += 1;
            }
            _.errors.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn isValid(): bool {
        return _.total_errors == 0;
    }

    pub fn errorCount(): usize {
        return _.errors.items.len;
    }

    pub fn totalErrorCount(): usize {
        return _.total_errors;
    }

    pub fn isTruncated(): bool {
        return _.truncated;
    }

    pub fn items(): []const ValidationErrorItem {
        return _.errors.items;
    }

    pub fn addError(*_, path: []const u8, keyword: []const u8, message: []const u8): void! {
        _.total_errors += 1;
        if (_.errors.items.len >= _.max_errors) {
            _.truncated = true;
            return;
        }
        const owned_path = _.alloc.dupe(u8, path) catch return JsonSchemaError.OutOfMemory;
        errdefer _.alloc.free(owned_path);
        const owned_kw = _.alloc.dupe(u8, keyword) catch return JsonSchemaError.OutOfMemory;
        errdefer _.alloc.free(owned_kw);
        const owned_msg = _.alloc.dupe(u8, message) catch return JsonSchemaError.OutOfMemory;
        errdefer _.alloc.free(owned_msg);

        _.errors.append(_.alloc, ValidationErrorItem {
            path: owned_path,
            keyword: owned_kw,
            message: owned_msg,
        }) catch return JsonSchemaError.OutOfMemory;
    }

    /// Formats all collected validation errors into a compact bullet list ready to return
    /// directly as an LLM tool-call error response so the model can self-heal in 1 turn.
    /// When `max_chars > 0`, output is strictly capped at `max_chars` bytes (with `...` suffix if truncated).
    /// Returns an empty slice when the report has 0 errors. Caller owns the returned slice.
    pub fn formatErrorsForLlm(alloc: std.mem.Allocator, max_chars: usize): ([]u8)! {
        if (_.total_errors == 0) {
            return alloc.alloc(u8, 0) catch return JsonSchemaError.OutOfMemory;
        }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        let hdr_buf: [96]u8 = undefined;
        const hdr = if (_.total_errors == 1)
            (std.fmt.bufPrint(hdr_buf[0..], "Validation failed (1 error):", .{}) catch return JsonSchemaError.OutOfMemory)
        else
            (std.fmt.bufPrint(hdr_buf[0..], "Validation failed ({d} errors):", .{_.total_errors}) catch return JsonSchemaError.OutOfMemory);
        out.appendSlice(alloc, hdr) catch return JsonSchemaError.OutOfMemory;

        let i: usize = 0;
        while (i < _.errors.items.len) {
            const item = _.errors.items[i];
            out.appendSlice(alloc, "\n- ") catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, item.path) catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, " [") catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, item.keyword) catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, "]: ") catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, item.message) catch return JsonSchemaError.OutOfMemory;
            i += 1;
        }

        if (_.truncated && _.total_errors > _.errors.items.len) {
            const extra = _.total_errors - _.errors.items.len;
            let tr_buf: [64]u8 = undefined;
            const tr = std.fmt.bufPrint(tr_buf[0..], "\n... (+{d} more errors)", .{extra}) catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, tr) catch return JsonSchemaError.OutOfMemory;
        }

        if (max_chars > 0 && out.items.len > max_chars) {
            if (max_chars >= 3) {
                let cut = max_chars - 3;
                // Avoid slicing in the middle of a multi-byte UTF-8 sequence.
                while (cut > 0 && (out.items[cut] & 0xC0) == 0x80) {
                    cut -= 1;
                }
                out.shrinkRetainingCapacity(cut);
                out.appendSlice(alloc, "...") catch return JsonSchemaError.OutOfMemory;
            } else {
                out.shrinkRetainingCapacity(max_chars);
            }
        }

        return out.toOwnedSlice(alloc) catch return JsonSchemaError.OutOfMemory;
    }
}

// ============================================================================
// Nesting Depth Guard (O(N), zero heap allocation)
// ============================================================================

/// Verifies that JSON container nesting depth (`{` and `[`) does not exceed `max_depth`.
/// String literals and backslash escapes are skipped per RFC 8259.
pub fn checkJsonNestingDepth(src: []const u8, max_depth: usize): void! {
    let i: usize = 0;
    let depth: usize = 0;
    let in_string = false;
    while (i < src.len) {
        const c = src[i];
        if (in_string) {
            if (c == '\\') {
                i += 2;
                continue;
            }
            if (c == '"') {
                in_string = false;
            }
            i += 1;
            continue;
        }
        if (c == '"') {
            in_string = true;
        } else if (c == '{' || c == '[') {
            depth += 1;
            if (depth > max_depth) {
                return JsonSchemaError.MaxDepthExceeded;
            }
        } else if (c == '}' || c == ']') {
            if (depth > 0) {
                depth -= 1;
            }
        }
        i += 1;
    }
}

// ============================================================================
// JSON Value Type, Numeric, String & Deep Equality Helpers
// ============================================================================

fn jsonTypeName(val: std.json.Value): []const u8 {
    return switch (val) {
        .null => "null",
        .bool => "boolean",
        .integer => "integer",
        .float => "number",
        .number_string => "number",
        .string => "string",
        .array => "array",
        .object => "object",
    };
}

fn extractNumber(val: std.json.Value): f64? {
    return switch (val) {
        .integer => |n| @as(f64, @floatFromInt(n)),
        .float => |f| f,
        .number_string => |s| std.fmt.parseFloat(f64, s) catch null,
        else => null,
    };
}

fn isJsonInteger(val: std.json.Value): bool {
    return switch (val) {
        .integer => true,
        .float => |f| std.math.isFinite(f) && @trunc(f) == f,
        .number_string => |s| {
            const parsed_i = std.fmt.parseInt(i128, s, 10) catch null;
            if (parsed_i != null) {
                return true;
            }
            const parsed_f = std.fmt.parseFloat(f64, s) catch null;
            if (parsed_f != null) {
                const fv = parsed_f.?;
                return std.math.isFinite(fv) && @trunc(fv) == fv;
            }
            return false;
        },
        else => false,
    };
}

fn matchesTypeName(val: std.json.Value, expected: []const u8): bool {
    if (std.mem.eql(u8, expected, "null")) {
        return switch (val) {
            .null => true,
            else => false,
        };
    }
    if (std.mem.eql(u8, expected, "boolean")) {
        return switch (val) {
            .bool => true,
            else => false,
        };
    }
    if (std.mem.eql(u8, expected, "integer")) {
        return isJsonInteger(val);
    }
    if (std.mem.eql(u8, expected, "number")) {
        return extractNumber(val) != null;
    }
    if (std.mem.eql(u8, expected, "string")) {
        return switch (val) {
            .string => true,
            else => false,
        };
    }
    if (std.mem.eql(u8, expected, "array")) {
        return switch (val) {
            .array => true,
            else => false,
        };
    }
    if (std.mem.eql(u8, expected, "object")) {
        return switch (val) {
            .object => true,
            else => false,
        };
    }
    return false;
}

fn countUtf8Codepoints(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if ((s[i] & 0xC0) != 0x80) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn extractNonNegativeUsize(val: std.json.Value): usize? {
    return switch (val) {
        .integer => |n| {
            if (n < 0) {
                return null;
            }
            return @as(usize, @intCast(n));
        },
        .float => |f| {
            if (!std.math.isFinite(f) || f < 0.0 || @trunc(f) != f) {
                return null;
            }
            return @as(usize, @intFromFloat(f));
        },
        else => null,
    };
}

fn jsonValuesEqualDepth(a: std.json.Value, b: std.json.Value, depth: usize): bool {
    if (depth > MAX_DEPTH) {
        return false;
    }
    switch (a) {
        .null => {
            return switch (b) {
                .null => true,
                else => false,
            };
        },
        .bool => |ba| {
            return switch (b) {
                .bool => |bb| ba == bb,
                else => false,
            };
        },
        .integer => |ia| {
            return switch (b) {
                .integer => |ib| ia == ib,
                .float => |fb| @as(f64, @floatFromInt(ia)) == fb,
                .number_string => |sb| {
                    const fb_opt = std.fmt.parseFloat(f64, sb) catch null;
                    if (fb_opt == null) {
                        return false;
                    }
                    return @as(f64, @floatFromInt(ia)) == fb_opt.?;
                },
                else => false,
            };
        },
        .float => |fa| {
            return switch (b) {
                .float => |fb| fa == fb,
                .integer => |ib| fa == @as(f64, @floatFromInt(ib)),
                .number_string => |sb| {
                    const fb_opt = std.fmt.parseFloat(f64, sb) catch null;
                    if (fb_opt == null) {
                        return false;
                    }
                    return fa == fb_opt.?;
                },
                else => false,
            };
        },
        .number_string => |sa| {
            const fa_opt = std.fmt.parseFloat(f64, sa) catch null;
            return switch (b) {
                .number_string => |sb| {
                    if (std.mem.eql(u8, sa, sb)) {
                        return true;
                    }
                    const fb_opt = std.fmt.parseFloat(f64, sb) catch null;
                    if (fa_opt != null && fb_opt != null) {
                        return fa_opt.? == fb_opt.?;
                    }
                    return false;
                },
                .integer => |ib| {
                    if (fa_opt == null) {
                        return false;
                    }
                    return fa_opt.? == @as(f64, @floatFromInt(ib));
                },
                .float => |fb| {
                    if (fa_opt == null) {
                        return false;
                    }
                    return fa_opt.? == fb;
                },
                else => false,
            };
        },
        .string => |sa| {
            return switch (b) {
                .string => |sb| std.mem.eql(u8, sa, sb),
                else => false,
            };
        },
        .array => |aa| {
            switch (b) {
                .array => |ab| {
                    if (aa.items.len != ab.items.len) {
                        return false;
                    }
                    let i: usize = 0;
                    while (i < aa.items.len) {
                        if (!jsonValuesEqualDepth(aa.items[i], ab.items[i], depth + 1)) {
                            return false;
                        }
                        i += 1;
                    }
                    return true;
                },
                else => return false,
            }
        },
        .object => |oa| {
            switch (b) {
                .object => |ob| {
                    if (oa.count() != ob.count()) {
                        return false;
                    }
                    let it = oa.iterator();
                    while (entry := it.next()) {
                        const other_opt = ob.get(entry.key_ptr.*);
                        if (other_opt == null) {
                            return false;
                        }
                        if (!jsonValuesEqualDepth(entry.value_ptr.*, other_opt.?, depth + 1)) {
                            return false;
                        }
                    }
                    return true;
                },
                else => return false,
            }
        },
    }
}

/// Deep JSON Schema Draft 2020-12 value equality (treats `1` and `1.0` as equal, object key order independent).
pub fn jsonValuesEqual(a: std.json.Value, b: std.json.Value): bool {
    return jsonValuesEqualDepth(a, b, 0);
}

// ============================================================================
// JSONPath & Compact Value Formatting Helpers
// ============================================================================

fn isSimpleIdentifierKey(key: []const u8): bool {
    if (key.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < key.len) {
        const c = key[i];
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn buildPropertyPath(alloc: std.mem.Allocator, base: []const u8, key: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, base) catch return JsonSchemaError.OutOfMemory;
    if (isSimpleIdentifierKey(key)) {
        out.append(alloc, '.') catch return JsonSchemaError.OutOfMemory;
        out.appendSlice(alloc, key) catch return JsonSchemaError.OutOfMemory;
    } else {
        out.appendSlice(alloc, "[\"") catch return JsonSchemaError.OutOfMemory;
        out.appendSlice(alloc, key) catch return JsonSchemaError.OutOfMemory;
        out.appendSlice(alloc, "\"]") catch return JsonSchemaError.OutOfMemory;
    }
    return out.toOwnedSlice(alloc) catch return JsonSchemaError.OutOfMemory;
}

fn buildIndexPath(alloc: std.mem.Allocator, base: []const u8, index: usize): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, base) catch return JsonSchemaError.OutOfMemory;
    let idx_buf: [32]u8 = undefined;
    const idx_str = std.fmt.bufPrint(idx_buf[0..], "[{d}]", .{index}) catch return JsonSchemaError.OutOfMemory;
    out.appendSlice(alloc, idx_str) catch return JsonSchemaError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return JsonSchemaError.OutOfMemory;
}

fn appendCompactJsonValue(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: std.json.Value): void! {
    let num_buf: [64]u8 = undefined;
    switch (val) {
        .null => out.appendSlice(alloc, "null") catch return JsonSchemaError.OutOfMemory,
        .bool => |b| out.appendSlice(alloc, if (b) "true" else "false") catch return JsonSchemaError.OutOfMemory,
        .integer => |n| {
            const s = std.fmt.bufPrint(num_buf[0..], "{d}", .{n}) catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, s) catch return JsonSchemaError.OutOfMemory;
        },
        .float => |f| {
            const s = std.fmt.bufPrint(num_buf[0..], "{d}", .{f}) catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, s) catch return JsonSchemaError.OutOfMemory;
        },
        .number_string => |s| out.appendSlice(alloc, s) catch return JsonSchemaError.OutOfMemory,
        .string => |s| {
            out.append(alloc, '"') catch return JsonSchemaError.OutOfMemory;
            out.appendSlice(alloc, s) catch return JsonSchemaError.OutOfMemory;
            out.append(alloc, '"') catch return JsonSchemaError.OutOfMemory;
        },
        .array => out.appendSlice(alloc, "[...]") catch return JsonSchemaError.OutOfMemory,
        .object => out.appendSlice(alloc, "{...}") catch return JsonSchemaError.OutOfMemory,
    }
}

fn formatNumberStr(buf: []u8, num: f64): []const u8 {
    if (std.math.isFinite(num) && @trunc(num) == num && num >= -9007199254740992.0 && num <= 9007199254740992.0) {
        const as_int: i64 = @intFromFloat(num);
        return std.fmt.bufPrint(buf, "{d}", .{as_int}) catch "0";
    }
    return std.fmt.bufPrint(buf, "{d}", .{num}) catch "0";
}

// ============================================================================
// Core Recursive JSON Schema Draft 2020-12 Validator
// ============================================================================

fn validateNode(
    alloc: std.mem.Allocator,
    schema: std.json.Value,
    instance: std.json.Value,
    path: []const u8,
    depth: usize,
    opts: ValidationOptions,
    report: *ValidationReport,
): void! {
    if (depth > opts.max_depth) {
        return JsonSchemaError.MaxDepthExceeded;
    }

    // Boolean schemas (Draft 2020-12)
    switch (schema) {
        .bool => |allowed| {
            if (!allowed) {
                report.addError(path, "false", "value is disallowed by false schema")?;
            }
            return;
        },
        .object => {},
        else => {
            return;
        },
    }

    const schema_obj = schema.object;

    // 1. `type` (single string or array of strings)
    if (type_val := schema_obj.get("type")) {
        switch (type_val) {
            .string => |expected| {
                if (!matchesTypeName(instance, expected)) {
                    let msg_buf: [192]u8 = undefined;
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "expected type '{s}', got '{s}'",
                        .{ expected, jsonTypeName(instance) },
                    ) catch "type mismatch";
                    report.addError(path, "type", msg)?;
                }
            },
            .array => |type_arr| {
                let matched = false;
                let i: usize = 0;
                while (i < type_arr.items.len) {
                    switch (type_arr.items[i]) {
                        .string => |expected| {
                            if (matchesTypeName(instance, expected)) {
                                matched = true;
                                break;
                            }
                        },
                        else => {},
                    }
                    i += 1;
                }
                if (!matched) {
                    let msg_list: std.ArrayListUnmanaged(u8) = .empty;
                    defer msg_list.deinit(alloc);
                    msg_list.appendSlice(alloc, "expected type in [") catch return JsonSchemaError.OutOfMemory;
                    let j: usize = 0;
                    while (j < type_arr.items.len) {
                        if (j > 0) {
                            msg_list.appendSlice(alloc, ", ") catch return JsonSchemaError.OutOfMemory;
                        }
                        switch (type_arr.items[j]) {
                            .string => |s| msg_list.appendSlice(alloc, s) catch return JsonSchemaError.OutOfMemory,
                            else => {},
                        }
                        j += 1;
                    }
                    msg_list.appendSlice(alloc, "], got '") catch return JsonSchemaError.OutOfMemory;
                    msg_list.appendSlice(alloc, jsonTypeName(instance)) catch return JsonSchemaError.OutOfMemory;
                    msg_list.append(alloc, '\'') catch return JsonSchemaError.OutOfMemory;
                    report.addError(path, "type", msg_list.items)?;
                }
            },
            else => {},
        }
    }

    // 2. `const`
    if (const_val := schema_obj.get("const")) {
        if (!jsonValuesEqual(instance, const_val)) {
            let msg_list: std.ArrayListUnmanaged(u8) = .empty;
            defer msg_list.deinit(alloc);
            msg_list.appendSlice(alloc, "value must equal ") catch return JsonSchemaError.OutOfMemory;
            appendCompactJsonValue(alloc, *msg_list, const_val)?;
            report.addError(path, "const", msg_list.items)?;
        }
    }

    // 3. `enum`
    if (enum_val := schema_obj.get("enum")) {
        switch (enum_val) {
            .array => |enum_arr| {
                let found = false;
                let i: usize = 0;
                while (i < enum_arr.items.len) {
                    if (jsonValuesEqual(instance, enum_arr.items[i])) {
                        found = true;
                        break;
                    }
                    i += 1;
                }
                if (!found) {
                    let msg_list: std.ArrayListUnmanaged(u8) = .empty;
                    defer msg_list.deinit(alloc);
                    msg_list.appendSlice(alloc, "value must be one of: [") catch return JsonSchemaError.OutOfMemory;
                    let j: usize = 0;
                    while (j < enum_arr.items.len && j < 8) {
                        if (j > 0) {
                            msg_list.appendSlice(alloc, ", ") catch return JsonSchemaError.OutOfMemory;
                        }
                        appendCompactJsonValue(alloc, *msg_list, enum_arr.items[j])?;
                        j += 1;
                    }
                    if (enum_arr.items.len > 8) {
                        msg_list.appendSlice(alloc, ", ...") catch return JsonSchemaError.OutOfMemory;
                    }
                    msg_list.append(alloc, ']') catch return JsonSchemaError.OutOfMemory;
                    report.addError(path, "enum", msg_list.items)?;
                }
            },
            else => {},
        }
    }

    // 4. String keywords: `minLength`, `maxLength`
    switch (instance) {
        .string => |s| {
            const cp_len = countUtf8Codepoints(s);
            if (min_len_val := schema_obj.get("minLength")) {
                if (min_len := extractNonNegativeUsize(min_len_val)) {
                    if (cp_len < min_len) {
                        let msg_buf: [128]u8 = undefined;
                        const msg = std.fmt.bufPrint(
                            msg_buf[0..],
                            "string length {d} is less than minLength {d}",
                            .{ cp_len, min_len },
                        ) catch "string too short";
                        report.addError(path, "minLength", msg)?;
                    }
                }
            }
            if (max_len_val := schema_obj.get("maxLength")) {
                if (max_len := extractNonNegativeUsize(max_len_val)) {
                    if (cp_len > max_len) {
                        let msg_buf: [128]u8 = undefined;
                        const msg = std.fmt.bufPrint(
                            msg_buf[0..],
                            "string length {d} exceeds maxLength {d}",
                            .{ cp_len, max_len },
                        ) catch "string too long";
                        report.addError(path, "maxLength", msg)?;
                    }
                }
            }
        },
        else => {},
    }

    // 5. Numeric keywords: `minimum`, `maximum`, `exclusiveMinimum`, `exclusiveMaximum`
    if (num_val := extractNumber(instance)) {
        let v_buf: [48]u8 = undefined;
        let b_buf: [48]u8 = undefined;
        let msg_buf: [160]u8 = undefined;
        const v_str = formatNumberStr(v_buf[0..], num_val);

        if (min_val := schema_obj.get("minimum")) {
            if (min_num := extractNumber(min_val)) {
                if (num_val < min_num) {
                    const b_str = formatNumberStr(b_buf[0..], min_num);
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "value {s} is less than minimum {s}",
                        .{ v_str, b_str },
                    ) catch "below minimum";
                    report.addError(path, "minimum", msg)?;
                }
            }
        }
        if (max_val := schema_obj.get("maximum")) {
            if (max_num := extractNumber(max_val)) {
                if (num_val > max_num) {
                    const b_str = formatNumberStr(b_buf[0..], max_num);
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "value {s} exceeds maximum {s}",
                        .{ v_str, b_str },
                    ) catch "above maximum";
                    report.addError(path, "maximum", msg)?;
                }
            }
        }
        if (emin_val := schema_obj.get("exclusiveMinimum")) {
            if (emin_num := extractNumber(emin_val)) {
                if (num_val <= emin_num) {
                    const b_str = formatNumberStr(b_buf[0..], emin_num);
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "value {s} must be strictly greater than {s}",
                        .{ v_str, b_str },
                    ) catch "below exclusiveMinimum";
                    report.addError(path, "exclusiveMinimum", msg)?;
                }
            }
        }
        if (emax_val := schema_obj.get("exclusiveMaximum")) {
            if (emax_num := extractNumber(emax_val)) {
                if (num_val >= emax_num) {
                    const b_str = formatNumberStr(b_buf[0..], emax_num);
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "value {s} must be strictly less than {s}",
                        .{ v_str, b_str },
                    ) catch "above exclusiveMaximum";
                    report.addError(path, "exclusiveMaximum", msg)?;
                }
            }
        }
    }

    // 6. Array keywords: `minItems`, `maxItems`, `items`
    switch (instance) {
        .array => |inst_arr| {
            if (min_items_val := schema_obj.get("minItems")) {
                if (min_items := extractNonNegativeUsize(min_items_val)) {
                    if (inst_arr.items.len < min_items) {
                        let msg_buf: [128]u8 = undefined;
                        const msg = std.fmt.bufPrint(
                            msg_buf[0..],
                            "array length {d} is less than minItems {d}",
                            .{ inst_arr.items.len, min_items },
                        ) catch "too few items";
                        report.addError(path, "minItems", msg)?;
                    }
                }
            }
            if (max_items_val := schema_obj.get("maxItems")) {
                if (max_items := extractNonNegativeUsize(max_items_val)) {
                    if (inst_arr.items.len > max_items) {
                        let msg_buf: [128]u8 = undefined;
                        const msg = std.fmt.bufPrint(
                            msg_buf[0..],
                            "array length {d} exceeds maxItems {d}",
                            .{ inst_arr.items.len, max_items },
                        ) catch "too many items";
                        report.addError(path, "maxItems", msg)?;
                    }
                }
            }
            if (items_schema := schema_obj.get("items")) {
                let i: usize = 0;
                while (i < inst_arr.items.len) {
                    const child_path = buildIndexPath(alloc, path, i)?;
                    defer alloc.free(child_path);
                    validateNode(alloc, items_schema, inst_arr.items[i], child_path, depth + 1, opts, report)?;
                    i += 1;
                }
            }
        },
        else => {},
    }

    // 7. Object keywords: `required`, `properties`, `additionalProperties`
    switch (instance) {
        .object => |inst_obj| {
            if (req_val := schema_obj.get("required")) {
                switch (req_val) {
                    .array => |req_arr| {
                        let i: usize = 0;
                        while (i < req_arr.items.len) {
                            switch (req_arr.items[i]) {
                                .string => |req_key| {
                                    if (inst_obj.get(req_key) == null) {
                                        let msg_list: std.ArrayListUnmanaged(u8) = .empty;
                                        defer msg_list.deinit(alloc);
                                        msg_list.appendSlice(alloc, "missing required property '") catch return JsonSchemaError.OutOfMemory;
                                        msg_list.appendSlice(alloc, req_key) catch return JsonSchemaError.OutOfMemory;
                                        msg_list.append(alloc, '\'') catch return JsonSchemaError.OutOfMemory;
                                        report.addError(path, "required", msg_list.items)?;
                                    }
                                },
                                else => {},
                            }
                            i += 1;
                        }
                    },
                    else => {},
                }
            }

            let props_map_opt: std.json.ObjectMap? = null;
            if (props_val := schema_obj.get("properties")) {
                switch (props_val) {
                    .object => |pm| {
                        props_map_opt = pm;
                        let pit = pm.iterator();
                        while (entry := pit.next()) {
                            const key = entry.key_ptr.*;
                            if (inst_prop := inst_obj.get(key)) {
                                const child_path = buildPropertyPath(alloc, path, key)?;
                                defer alloc.free(child_path);
                                validateNode(alloc, entry.value_ptr.*, inst_prop, child_path, depth + 1, opts, report)?;
                            }
                        }
                    },
                    else => {},
                }
            }

            if (add_val := schema_obj.get("additionalProperties")) {
                let iit = inst_obj.iterator();
                while (entry := iit.next()) {
                    const key = entry.key_ptr.*;
                    let is_known = false;
                    if (props_map_opt != null) {
                        if (props_map_opt.?.get(key) != null) {
                            is_known = true;
                        }
                    }
                    if (!is_known) {
                        const child_path = buildPropertyPath(alloc, path, key)?;
                        defer alloc.free(child_path);
                        switch (add_val) {
                            .bool => |allowed| {
                                if (!allowed) {
                                    let msg_list: std.ArrayListUnmanaged(u8) = .empty;
                                    defer msg_list.deinit(alloc);
                                    msg_list.appendSlice(alloc, "additional property '") catch return JsonSchemaError.OutOfMemory;
                                    msg_list.appendSlice(alloc, key) catch return JsonSchemaError.OutOfMemory;
                                    msg_list.appendSlice(alloc, "' is not allowed") catch return JsonSchemaError.OutOfMemory;
                                    report.addError(child_path, "additionalProperties", msg_list.items)?;
                                }
                            },
                            .object => {
                                validateNode(alloc, add_val, entry.value_ptr.*, child_path, depth + 1, opts, report)?;
                            },
                            else => {},
                        }
                    }
                }
            }
        },
        else => {},
    }

    // 8. Combinators: `allOf`, `anyOf`, `oneOf`
    if (all_val := schema_obj.get("allOf")) {
        switch (all_val) {
            .array => |all_arr| {
                let i: usize = 0;
                while (i < all_arr.items.len) {
                    validateNode(alloc, all_arr.items[i], instance, path, depth + 1, opts, report)?;
                    i += 1;
                }
            },
            else => {},
        }
    }

    if (any_val := schema_obj.get("anyOf")) {
        switch (any_val) {
            .array => |any_arr| {
                let matched = false;
                let i: usize = 0;
                while (i < any_arr.items.len) {
                    let probe = ValidationReport.init(alloc, 1);
                    defer probe.deinit();
                    validateNode(alloc, any_arr.items[i], instance, path, depth + 1, opts, *probe)?;
                    if (probe.isValid()) {
                        matched = true;
                        break;
                    }
                    i += 1;
                }
                if (!matched) {
                    let msg_buf: [128]u8 = undefined;
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "value did not match any of the {d} allowed schemas in anyOf",
                        .{any_arr.items.len},
                    ) catch "failed anyOf";
                    report.addError(path, "anyOf", msg)?;
                }
            },
            else => {},
        }
    }

    if (one_val := schema_obj.get("oneOf")) {
        switch (one_val) {
            .array => |one_arr| {
                let match_count: usize = 0;
                let i: usize = 0;
                while (i < one_arr.items.len) {
                    let probe = ValidationReport.init(alloc, 1);
                    defer probe.deinit();
                    validateNode(alloc, one_arr.items[i], instance, path, depth + 1, opts, *probe)?;
                    if (probe.isValid()) {
                        match_count += 1;
                    }
                    i += 1;
                }
                if (match_count != 1) {
                    let msg_buf: [128]u8 = undefined;
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "value matched {d} schemas in oneOf (expected exactly 1)",
                        .{match_count},
                    ) catch "failed oneOf";
                    report.addError(path, "oneOf", msg)?;
                }
            },
            else => {},
        }
    }
}

// ============================================================================
// Public Entrypoints
// ============================================================================

/// Validates an already-parsed `std.json.Value` instance against a parsed JSON Schema `std.json.Value`.
pub fn validateValueAgainstSchema(
    alloc: std.mem.Allocator,
    schema_val: std.json.Value,
    instance_val: std.json.Value,
    opts: ValidationOptions,
): ValidationReport! {
    let report = ValidationReport.init(alloc, opts.max_errors);
    errdefer report.deinit();
    validateNode(alloc, schema_val, instance_val, "$", 0, opts, *report)?;
    return report;
}

/// Parses and validates `instance_json` against `schema_json` using custom `ValidationOptions`.
/// Enforces `opts.max_depth` on both schema and instance JSON before parsing and during recursive validation.
pub fn validateJsonAgainstSchemaWithOptions(
    alloc: std.mem.Allocator,
    schema_json: []const u8,
    instance_json: []const u8,
    opts: ValidationOptions,
): ValidationReport! {
    checkJsonNestingDepth(schema_json, opts.max_depth)?;
    checkJsonNestingDepth(instance_json, opts.max_depth)?;

    let parsed_schema = std.json.parseFromSlice(std.json.Value, alloc, schema_json, .{}) catch {
        return JsonSchemaError.InvalidSchemaJson;
    };
    defer parsed_schema.deinit();

    let parsed_instance = std.json.parseFromSlice(std.json.Value, alloc, instance_json, .{}) catch {
        return JsonSchemaError.InvalidInstanceJson;
    };
    defer parsed_instance.deinit();

    return validateValueAgainstSchema(alloc, parsed_schema.value, parsed_instance.value, opts);
}

/// Parses and validates `instance_json` against `schema_json` with default options (`MAX_DEPTH = 64`, `DEFAULT_MAX_ERRORS = 32`).
pub fn validateJsonAgainstSchema(
    alloc: std.mem.Allocator,
    schema_json: []const u8,
    instance_json: []const u8,
): ValidationReport! {
    return validateJsonAgainstSchemaWithOptions(alloc, schema_json, instance_json, ValidationOptions {});
}
