// Source: npm/fault@2.0.1 (https://github.com/wooorm/fault, MIT) | Upstream LOC: 41 -> CP LOC: 46 (112.2%)
const std = @import("std");

pub const FaultArg = union(enum) { str: []const u8, int: i64, float: f64, boolean: bool, json: []const u8, null_val: void };
pub struct FaultError { pub name: []const u8, pub message: []u8, pub fn deinit(*_, alloc: std.mem.Allocator) { unsafe { alloc.free(_.message); } } }

fn appendArg(out: *std.ArrayList(u8), alloc: std.mem.Allocator, arg: FaultArg): !void {
    switch (arg) {
        .str => |s| try out.appendSlice(alloc, s),
        .int => |v| { const s = try std.fmt.allocPrint(alloc, "{d}", .{v}); defer unsafe { alloc.free(s); } try out.appendSlice(alloc, s); },
        .float => |v| { const s = try std.fmt.allocPrint(alloc, "{d}", .{v}); defer unsafe { alloc.free(s); } try out.appendSlice(alloc, s); },
        .boolean => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
        .json => |j| try out.appendSlice(alloc, j),
        .null_val => try out.appendSlice(alloc, "null"),
    }
}

pub fn formatMessage(alloc: std.mem.Allocator, fmt: ([]const u8)?, values: []const FaultArg): ![]u8 {
    const f = fmt orelse return unsafe { alloc.dupe(u8, "") };
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    let arg_idx: usize = 0;
    while (i < f.len) {
        if (f[i] == '%' && i + 1 < f.len) {
            const spec = f[i + 1];
            if (spec == '%') { try out.append(alloc, '%'); i += 2; continue; }
            if ((spec == 's' || spec == 'd' || spec == 'i' || spec == 'f' || spec == 'j') && arg_idx < values.len) {
                try appendArg(&out, alloc, values[arg_idx]); arg_idx += 1; i += 2; continue;
            }
        }
        try out.append(alloc, f[i]); i += 1;
    }
    while (arg_idx < values.len) : (arg_idx += 1) { try out.append(alloc, ' '); try appendArg(&out, alloc, values[arg_idx]); }
    return out.toOwnedSlice(alloc);
}

pub struct FaultFactory { pub display_name: []const u8, pub fn format(alloc: std.mem.Allocator, fmt: ([]const u8)?, values: []const FaultArg): !FaultError { return FaultError { name: _.display_name, message: try formatMessage(alloc, fmt, values) }; } }
pub fn create(constructor_name: []const u8): FaultFactory { return FaultFactory { display_name: constructor_name }; }
pub const fault = create("Error");
pub const evalFault = create("EvalError");
pub const rangeFault = create("RangeError");
pub const referenceFault = create("ReferenceError");
pub const syntaxFault = create("SyntaxError");
pub const typeFault = create("TypeError");
pub const uriFault = create("URIError");
