// Source: npm/aproba@2.1.0 (https://github.com/iarna/aproba, ISC) | Upstream LOC: 105 -> CP LOC: 123 (117.1%)
const std = @import("std");
import { strEq } from "cap:ascii";

pub enum ArgKind {
    string_val, number_val, boolean_val, array_val, object_val, function_val, error_val, null_val,
    pub fn label(): []const u8 {
        return switch (_) {
            .string_val => "string", .number_val => "number", .boolean_val => "boolean",
            .array_val => "array", .object_val => "object", .function_val => "function",
            .error_val => "error", .null_val => "null",
        };
    }
}

pub enum ErrorCode { EMISSINGARG, EUNKNOWNTYPE, EINVALIDTYPE, EWRONGARGCOUNT, ETOOMANYERRORTYPES }

pub struct ValidationError {
    pub code: ErrorCode,
    pub arg_index: usize = 0,
    pub message: [192]u8 = undefined,
    pub msg_len: usize = 0,
    pub fn msgSlice(): []const u8 { return _.message[0.._.msg_len]; }
}

pub fn typeLabel(code: u8): ([]const u8)? {
    return switch (code) {
        '*' => "any", 'A' => "array", 'S' => "string", 'N' => "number",
        'F' => "function", 'O' => "object", 'B' => "boolean", 'E' => "error", 'Z' => "null",
        else => null,
    };
}

pub fn matchesType(code: u8, kind: ArgKind): bool {
    return switch (code) {
        '*' => true, 'A' => kind == .array_val, 'S' => kind == .string_val,
        'N' => kind == .number_val, 'F' => kind == .function_val, 'O' => kind == .object_val,
        'B' => kind == .boolean_val, 'E' => kind == .error_val, 'Z' => kind == .null_val,
        else => false,
    };
}

fn makeErr(code: ErrorCode, arg_index: usize, text: []const u8): ValidationError {
    let e = ValidationError { code: code, arg_index: arg_index };
    const n = @min(text.len, e.message.len);
    @memcpy(e.message[0..n], text[0..n]);
    e.msg_len = n;
    return e;
}

fn addUnique(list: *[64][32]u8, lens: *[64]usize, count: *usize, schema: []const u8) {
    if (schema.len > 32 || count.* >= 64) return;
    for (i of 0..count.*) {
        if (strEq(list.*[i][0..lens.*[i]], schema)) return;
    }
    @memcpy(list.*[count.*][0..schema.len], schema);
    lens.*[count.*] = schema.len;
    count.* += 1;
}

pub fn validate(raw_schemas: []const u8, args: []const ArgKind): ValidationError? {
    if (raw_schemas.len == 0) return makeErr(.EMISSINGARG, 0, "Missing required argument #1");

    let expanded: [64][32]u8 = undefined;
    let exp_lens: [64]usize = undefined;
    let exp_count: usize = 0;

    let it = std.mem.splitScalar(u8, raw_schemas, '|');
    while (schema := it.next()) {
        let e_pos: usize? = null;
        for (ii of 0..schema.len) {
            const ch = schema[ii];
            if (typeLabel(ch) == null) {
                let buf: [96]u8 = undefined;
                const msg = std.fmt.bufPrint(&buf, "Unknown type {c} in argument #{d}", .{ ch, ii + 1 }) catch "Unknown type";
                return makeErr(.EUNKNOWNTYPE, ii, msg);
            }
            if (ch == 'E') {
                if (e_pos != null) return makeErr(.ETOOMANYERRORTYPES, ii, "Only one error type per argument signature is allowed");
                e_pos = ii;
            }
        }
        addUnique(&expanded, &exp_lens, &exp_count, schema);
        if (ep := e_pos) {
            addUnique(&expanded, &exp_lens, &exp_count, schema[0 .. ep + 1]);
            if (schema.len <= 32) {
                let z_buf: [32]u8 = undefined;
                @memcpy(z_buf[0..schema.len], schema);
                z_buf[ep] = 'Z';
                addUnique(&expanded, &exp_lens, &exp_count, z_buf[0..schema.len]);
            }
            if (schema.len == 1) addUnique(&expanded, &exp_lens, &exp_count, "");
        }
    }

    let active: [64]bool = undefined;
    let active_count: usize = 0;
    for (i of 0..exp_count) {
        active[i] = exp_lens[i] == args.len;
        if (active[i]) active_count += 1;
    }
    if (active_count == 0) {
        let buf: [128]u8 = undefined;
        const msg = std.fmt.bufPrint(&buf, "Wrong number of arguments: got {d}", .{args.len}) catch "Wrong number of arguments";
        return makeErr(.EWRONGARGCOUNT, 0, msg);
    }

    for (ii of 0..args.len) {
        let next_active: [64]bool = undefined;
        let next_count: usize = 0;
        for (i of 0..exp_count) {
            next_active[i] = active[i] && matchesType(expanded[i][ii], args[ii]);
            if (next_active[i]) next_count += 1;
        }
        if (next_count == 0) {
            let buf: [192]u8 = undefined;
            const msg = std.fmt.bufPrint(&buf, "Argument #{d}: unexpected {s}", .{ ii + 1, args[ii].label() }) catch "Invalid argument type";
            return makeErr(.EINVALIDTYPE, ii, msg);
        }
        active = next_active;
    }
    return null;
}
