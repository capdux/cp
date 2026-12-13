// nan::json_script — Nan::JSON, Nan::ScriptOrigin, Nan::BoundScript & Nan::UnboundScript
const std = @import("std");
import { NanMaybeLocal, NanValue } from "./value.cp";
import { nanToString } from "./converters.cp";

/// `Nan::ScriptOrigin` source metadata for compiled scripts.
pub struct NanScriptOrigin {
    pub resource_name: []const u8,
    pub line_offset: i32,
    pub column_offset: i32,
    pub is_shared_cross_origin: bool,
    pub script_id: i32,
    pub is_module: bool,
    pub is_wasm: bool,

    pub static fn init(resource_name: []const u8, line_offset: i32, col_offset: i32): NanScriptOrigin {
        return NanScriptOrigin{
            resource_name: resource_name,
            line_offset: line_offset,
            column_offset: col_offset,
            is_shared_cross_origin: false,
            script_id: 0,
            is_module: false,
            is_wasm: false,
        };
    }

    pub static fn moduleOrigin(resource_name: []const u8): NanScriptOrigin {
        return NanScriptOrigin{
            resource_name: resource_name,
            line_offset: 0,
            column_offset: 0,
            is_shared_cross_origin: true,
            script_id: 0,
            is_module: true,
            is_wasm: false,
        };
    }
}

/// Compiled script representation (`Nan::BoundScript` / `Nan::UnboundScript`).
pub struct NanCompiledScript {
    pub source: []const u8,
    pub origin: NanScriptOrigin,
    pub compiled_ok: bool,
    pub run_count: u64,

    pub static fn compile(source: []const u8, origin: NanScriptOrigin): NanCompiledScript {
        return NanCompiledScript{
            source: source,
            origin: origin,
            compiled_ok: validateBracketBalance(source),
            run_count: 0,
        };
    }

    /// Evaluate simple literal expressions (`true`, `false`, `null`, `undefined`, integers, floats, quoted strings).
    pub fn run(*_): NanMaybeLocal {
        if (!_.compiled_ok) return NanMaybeLocal.empty();
        _.run_count += 1;
        let trimmed = std.mem.trim(u8, _.source, " \t\r\n;");
        if (trimmed.len == 0 or std.mem.eql(u8, trimmed, "undefined")) {
            return NanMaybeLocal.of(NanValue.undefinedVal());
        }
        if (std.mem.eql(u8, trimmed, "null")) return NanMaybeLocal.of(NanValue.nullVal());
        if (std.mem.eql(u8, trimmed, "true")) return NanMaybeLocal.of(NanValue.fromBool(true));
        if (std.mem.eql(u8, trimmed, "false")) return NanMaybeLocal.of(NanValue.fromBool(false));
        if (trimmed.len >= 2 and ((trimmed[0] == '"' and trimmed[trimmed.len - 1] == '"') or (trimmed[0] == '\'' and trimmed[trimmed.len - 1] == '\''))) {
            return NanMaybeLocal.of(NanValue.fromString(trimmed[1 .. trimmed.len - 1]));
        }
        if (i_val := std.fmt.parseInt(i32, trimmed, 10) catch null) {
            return NanMaybeLocal.of(NanValue.fromInt32(i_val));
        }
        if (f_val := std.fmt.parseFloat(f64, trimmed) catch null) {
            return NanMaybeLocal.of(NanValue.fromNumber(f_val));
        }
        return NanMaybeLocal.of(NanValue.fromString(trimmed));
    }
}

fn validateBracketBalance(src: []const u8): bool {
    let paren: i32 = 0;
    let brace: i32 = 0;
    let bracket: i32 = 0;
    let in_str: u8 = 0;
    let escaped = false;
    for (b of src) {
        if (in_str != 0) {
            if (escaped) {
                escaped = false;
            } else if (b == '\\') {
                escaped = true;
            } else if (b == in_str) {
                in_str = 0;
            }
            continue;
        }
        if (b == '"' or b == '\'') {
            in_str = b;
        } else if (b == '(') {
            paren += 1;
        } else if (b == ')') {
            paren -= 1;
        } else if (b == '{') {
            brace += 1;
        } else if (b == '}') {
            brace -= 1;
        } else if (b == '[') {
            bracket += 1;
        } else if (b == ']') {
            bracket -= 1;
        }
        if (paren < 0 or brace < 0 or bracket < 0) return false;
    }
    return in_str == 0 and paren == 0 and brace == 0 and bracket == 0;
}

/// `Nan::JSON` helper providing `Parse` and `Stringify` for primitive `NanValue`s.
pub struct NanJSON {
    pub max_depth: usize,

    pub static fn init(): NanJSON {
        return NanJSON{ max_depth: 128 };
    }

    pub fn parse(json_str: []const u8): NanMaybeLocal {
        let trimmed = std.mem.trim(u8, json_str, " \t\r\n");
        if (trimmed.len == 0) return NanMaybeLocal.empty();
        if (std.mem.eql(u8, trimmed, "null")) return NanMaybeLocal.of(NanValue.nullVal());
        if (std.mem.eql(u8, trimmed, "true")) return NanMaybeLocal.of(NanValue.fromBool(true));
        if (std.mem.eql(u8, trimmed, "false")) return NanMaybeLocal.of(NanValue.fromBool(false));
        if (trimmed.len >= 2 and trimmed[0] == '"' and trimmed[trimmed.len - 1] == '"') {
            return NanMaybeLocal.of(NanValue.fromString(trimmed[1 .. trimmed.len - 1]));
        }
        if (i_val := std.fmt.parseInt(i32, trimmed, 10) catch null) {
            return NanMaybeLocal.of(NanValue.fromInt32(i_val));
        }
        if (f_val := std.fmt.parseFloat(f64, trimmed) catch null) {
            return NanMaybeLocal.of(NanValue.fromNumber(f_val));
        }
        return NanMaybeLocal.empty();
    }

    pub fn stringify(allocator: std.mem.Allocator, val: NanValue): ![]u8 {
        return switch (val.kind) {
            .undefined_val => try allocator.dupe(u8, "null"),
            .null_val => try allocator.dupe(u8, "null"),
            .boolean_val => try allocator.dupe(u8, if (val.bool_val) "true" else "false"),
            .int32_val, .uint32_val, .number_val => try nanToString(allocator, val),
            .string_val => blk: {
                let out: std.ArrayList(u8) = .empty;
                errdefer out.deinit(allocator);
                try out.append(allocator, '"');
                for (b of val.str_val) {
                    if (b == '"' or b == '\\') try out.append(allocator, '\\');
                    try out.append(allocator, b);
                }
                try out.append(allocator, '"');
                break :blk try out.toOwnedSlice(allocator);
            },
            else => try allocator.dupe(u8, "{}"),
        };
    }
}
