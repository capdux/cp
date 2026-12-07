// Source: npm/invariant@2.2.4 (https://github.com/zertosh/invariant, MIT) | Upstream LOC: 51 -> CP LOC: 59 (115.7%)
const std = @import("std");

pub const MISSING_FORMAT_MESSAGE: string = "invariant requires an error message argument";
pub const MINIFIED_MESSAGE: string = "Minified exception occurred; use the non-minified dev environment for the full error message and additional helpful warnings.";
pub const VIOLATION_NAME: string = "Invariant Violation";
pub const InvariantError = error { MissingFormatArgument, InvariantViolation };

pub struct Violation {
    pub name: string,
    pub message: string,
    pub framesToPop: u32 = 1,
    pub owned: bool = false,
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) { allocator.free(_.message); _.owned = false; }
    }
}

let production_mode: bool = false;
pub fn setProduction(prod: bool) { production_mode = prod; }
pub fn isProduction(): bool { return production_mode; }

pub fn formatMessage(allocator: std.mem.Allocator, format: string, args: []const string): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let arg_idx: usize = 0;
    let i: usize = 0;
    while (i < format.len) {
        if (i + 1 < format.len && format[i] == '%' && format[i + 1] == 's') {
            try out.appendSlice(allocator, if (arg_idx < args.len) args[arg_idx] else "undefined");
            arg_idx += 1;
            i += 2;
        } else {
            try out.append(allocator, format[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn checkWithEnv(allocator: std.mem.Allocator, condition: bool, format: string?, args: []const string, is_prod: bool): !Violation? {
    if (!is_prod && format == null) {
        return Violation { name: "Error", message: MISSING_FORMAT_MESSAGE, framesToPop: 0, owned: false };
    }
    if (!condition) {
        if (format == null) return Violation { name: "Error", message: MINIFIED_MESSAGE, framesToPop: 1, owned: false };
        return Violation { name: VIOLATION_NAME, message: try formatMessage(allocator, format.?, args), framesToPop: 1, owned: true };
    }
    return null;
}

pub fn check(allocator: std.mem.Allocator, condition: bool, format: string?, args: []const string): !Violation? {
    return checkWithEnv(allocator, condition, format, args, production_mode);
}

pub fn invariant(condition: bool, format: string?, _args: []const string): ! {
    if (!production_mode && format == null) return error.MissingFormatArgument;
    if (!condition) return error.InvariantViolation;
}
