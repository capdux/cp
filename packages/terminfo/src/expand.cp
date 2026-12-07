// String capability expansion virtual machine
// 1:1 port of terminfo/src/expand.rs

const std = @import("std");
import { TerminfoError } from "./error.cp";
import {
    parseExpansion,
    ExpansionItem,
    Constant,
    Variable,
    Operation,
    Unary,
    Binary,
    Conditional,
    Print,
    Format,
} from "./parser_expansion.cp";

/// An expansion parameter passed to parametrized terminfo strings.
pub union(enum) Parameter {
    /// A 32-bit signed integer parameter.
    Number: i32,
    /// A byte-string parameter (borrowed slice).
    String: []const u8,

    /// Default parameter value (`Parameter.Number(0)`).
    pub static fn default() -> Parameter {
        return Parameter { .Number = 0 };
    }

    /// Creates a numeric parameter from an `i32`.
    pub static fn fromInt(val: i32) -> Parameter {
        return Parameter { .Number = val };
    }

    /// Creates a numeric parameter from a `bool`.
    pub static fn fromBool(val: bool) -> Parameter {
        return Parameter { .Number = if (val) 1 else 0 };
    }

    /// Creates a string parameter from a byte slice.
    pub static fn fromStr(val: []const u8) -> Parameter {
        return Parameter { .String = val };
    }
}

/// The expansion context holding static (`A`-`Z`) and dynamic (`a`-`z`) variables.
///
/// The same context should be passed across expansions for the same `Database`.
pub struct Context {
    pub fixed: [26]Parameter,
    pub dynamic: [26]Parameter,

    /// Creates a fresh zero-initialized `Context`.
    pub static fn init() -> Context {
        let fixed_arr: [26]Parameter = undefined;
        let dyn_arr: [26]Parameter = undefined;
        let i: usize = 0;
        while (i < 26) : (i += 1) {
            fixed_arr[i] = Parameter.default();
            dyn_arr[i] = Parameter.default();
        }
        return Context {
            fixed: fixed_arr,
            dynamic: dyn_arr,
        };
    }
}

/// Expands a parametrized terminfo capability byte slice, appending output into `output`.
pub fn expandInto(
    allocator: std.mem.Allocator,
    template: []const u8,
    output: *std.ArrayList(u8),
    parameters: []const Parameter,
    context: *Context,
) -> TerminfoError!void {
    let input = template;
    let params: [9]Parameter = undefined;
    let pi: usize = 0;
    while (pi < 9) : (pi += 1) {
        if (pi < parameters.len) {
            params[pi] = parameters[pi];
        } else {
            params[pi] = Parameter.default();
        }
    }

    let stack: std.ArrayList(Parameter) = .empty;
    defer stack.deinit(allocator);

    let conditional = false;
    let incremented = false;

    while (input.len > 0) {
        const parsed = parseExpansion(input) orelse return TerminfoError.ExpandInvalid;
        input = parsed.rest;

        switch (parsed.item) {
            .ConditionalItem => |cond| {
                switch (cond) {
                    .If => {
                        conditional = true;
                    },
                    .End => {
                        if (!conditional) {
                            return TerminfoError.ExpandInvalid;
                        }
                        conditional = false;
                    },
                    .Then => {
                        if (!conditional) {
                            return TerminfoError.ExpandInvalid;
                        }
                        const top = stack.pop() orelse return TerminfoError.ExpandStackUnderflow;
                        const is_false = switch (top) {
                            .Number => |n| n == 0,
                            .String => false,
                        };
                        if (is_false) {
                            let level: usize = 0;
                            let found_branch = false;
                            while (input.len > 0) {
                                const skip_p = parseExpansion(input) orelse return TerminfoError.ExpandInvalid;
                                input = skip_p.rest;
                                switch (skip_p.item) {
                                    .ConditionalItem => |c2| {
                                        if ((c2 == Conditional.End or c2 == Conditional.Else) and level == 0) {
                                            if (c2 == Conditional.End) {
                                                conditional = false;
                                            }
                                            found_branch = true;
                                            break;
                                        }
                                        if (c2 == Conditional.If) {
                                            level += 1;
                                        } else if (c2 == Conditional.End and level > 0) {
                                            level -= 1;
                                        }
                                    },
                                    else => {},
                                }
                            }
                            if (!found_branch) {
                                return TerminfoError.ExpandInvalid;
                            }
                        }
                    },
                    .Else => {
                        if (!conditional) {
                            return TerminfoError.ExpandInvalid;
                        }
                        let level: usize = 0;
                        let found_end = false;
                        while (input.len > 0) {
                            const skip_p = parseExpansion(input) orelse return TerminfoError.ExpandInvalid;
                            input = skip_p.rest;
                            switch (skip_p.item) {
                                .ConditionalItem => |c2| {
                                    if (c2 == Conditional.End and level == 0) {
                                        conditional = false;
                                        found_end = true;
                                        break;
                                    }
                                    if (c2 == Conditional.If) {
                                        level += 1;
                                    } else if (c2 == Conditional.End and level > 0) {
                                        level -= 1;
                                    }
                                },
                                else => {},
                            }
                        }
                        if (!found_end) {
                            return TerminfoError.ExpandInvalid;
                        }
                    },
                }
            },

            .String => |s| {
                output.appendSlice(allocator, s) catch return TerminfoError.OutOfMemory;
            },

            .ConstantItem => |c| {
                const num: i32 = switch (c) {
                    .Character => |ch| @as(i32, @intCast(ch)),
                    .Integer => |val| val,
                };
                stack.append(allocator, Parameter { .Number = num }) catch return TerminfoError.OutOfMemory;
            },

            .VariableItem => |v| {
                switch (v) {
                    .Length => {
                        const top = stack.pop() orelse return TerminfoError.ExpandStackUnderflow;
                        switch (top) {
                            .String => |s| {
                                stack.append(allocator, Parameter { .Number = @as(i32, @intCast(s.len)) }) catch return TerminfoError.OutOfMemory;
                            },
                            .Number => return TerminfoError.ExpandTypeMismatch,
                        }
                    },
                    .Push => |idx| {
                        stack.append(allocator, params[@as(usize, @intCast(idx))]) catch return TerminfoError.OutOfMemory;
                    },
                    .Set => |sv| {
                        const top = stack.pop() orelse return TerminfoError.ExpandStackUnderflow;
                        const slot = @as(usize, @intCast(sv.index));
                        if (sv.dynamic) {
                            context.dynamic[slot] = top;
                        } else {
                            context.fixed[slot] = top;
                        }
                    },
                    .Get => |gv| {
                        const slot = @as(usize, @intCast(gv.index));
                        const val = if (gv.dynamic) context.dynamic[slot] else context.fixed[slot];
                        stack.append(allocator, val) catch return TerminfoError.OutOfMemory;
                    },
                }
            },

            .OperationItem => |op| {
                switch (op) {
                    .Increment => {
                        if (!incremented) {
                            incremented = true;
                            const p0 = switch (params[0]) {
                                .Number => |n| n,
                                .String => return TerminfoError.ExpandTypeMismatch,
                            };
                            const p1 = switch (params[1]) {
                                .Number => |n| n,
                                .String => return TerminfoError.ExpandTypeMismatch,
                            };
                            params[0] = Parameter { .Number = p0 + 1 };
                            params[1] = Parameter { .Number = p1 + 1 };
                        }
                    },
                    .BinaryOp => |bin| {
                        const rhs = stack.pop() orelse return TerminfoError.ExpandStackUnderflow;
                        const lhs = stack.pop() orelse return TerminfoError.ExpandStackUnderflow;
                        const y = switch (rhs) {
                            .Number => |n| n,
                            .String => return TerminfoError.ExpandTypeMismatch,
                        };
                        const x = switch (lhs) {
                            .Number => |n| n,
                            .String => return TerminfoError.ExpandTypeMismatch,
                        };
                        const res: i32 = switch (bin) {
                            .Add => x +% y,
                            .Subtract => x -% y,
                            .Multiply => x *% y,
                            .Divide => if (y != 0) @divTrunc(x, y) else 0,
                            .Remainder => if (y != 0) @rem(x, y) else 0,
                            .BitAnd => x & y,
                            .BitOr => x | y,
                            .BitXor => x ^ y,
                            .And => if (x != 0 and y != 0) 1 else 0,
                            .Or => if (x != 0 or y != 0) 1 else 0,
                            .Equal => if (x == y) 1 else 0,
                            .Greater => if (x > y) 1 else 0,
                            .Lesser => if (x < y) 1 else 0,
                        };
                        stack.append(allocator, Parameter { .Number = res }) catch return TerminfoError.OutOfMemory;
                    },
                    .UnaryOp => |un| {
                        const top = stack.pop() orelse return TerminfoError.ExpandStackUnderflow;
                        const x = switch (top) {
                            .Number => |n| n,
                            .String => return TerminfoError.ExpandTypeMismatch,
                        };
                        const res: i32 = switch (un) {
                            .Not => if (x == 0) 1 else 0,
                            .BitNot => ~x,
                        };
                        stack.append(allocator, Parameter { .Number = res }) catch return TerminfoError.OutOfMemory;
                    },
                }
            },

            .PrintItem => |p| {
                const top = stack.pop() orelse return TerminfoError.ExpandStackUnderflow;
                try writePrint(allocator, output, p, top);
            },
        }
    }
}

/// Convenience helper that expands `template` into a freshly allocated owned byte slice.
pub fn expandToOwned(
    allocator: std.mem.Allocator,
    template: []const u8,
    parameters: []const Parameter,
    context_opt: (*Context)?,
) -> TerminfoError![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let default_ctx = Context.init();
    let ctx_ptr: *Context = if (context_opt != null) unsafe { @ptrCast(context_opt.?) } else &default_ctx;
    try expandInto(allocator, template, &out, parameters, ctx_ptr);
    return out.toOwnedSlice(allocator) catch return TerminfoError.OutOfMemory;
}

fn writePadding(allocator: std.mem.Allocator, output: *std.ArrayList(u8), count: usize, pad_char: u8) -> TerminfoError!void {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        output.append(allocator, pad_char) catch return TerminfoError.OutOfMemory;
    }
}

fn writePrint(
    allocator: std.mem.Allocator,
    output: *std.ArrayList(u8),
    p: Print,
    top: Parameter,
) -> TerminfoError!void {
    const pad_char: u8 = if (p.flags.space) ' ' else '0';
    switch (p.format) {
        .Str => {
            const raw = switch (top) {
                .String => |s| s,
                .Number => return TerminfoError.ExpandTypeMismatch,
            };
            const slice = if (p.flags.precision > 0 and p.flags.precision < raw.len)
                raw[0..p.flags.precision]
            else
                raw;
            if (!p.flags.left and p.flags.width > slice.len) {
                try writePadding(allocator, output, p.flags.width - slice.len, pad_char);
            }
            output.appendSlice(allocator, slice) catch return TerminfoError.OutOfMemory;
            if (p.flags.left and p.flags.width > slice.len) {
                try writePadding(allocator, output, p.flags.width - slice.len, pad_char);
            }
        },
        .Chr => {
            const n = switch (top) {
                .Number => |v| v,
                .String => return TerminfoError.ExpandTypeMismatch,
            };
            const ch: u8 = @as(u8, @truncate(@as(u32, @bitCast(n))));
            output.append(allocator, ch) catch return TerminfoError.OutOfMemory;
        },
        .Uni => {
            const n = switch (top) {
                .Number => |v| v,
                .String => return TerminfoError.ExpandTypeMismatch,
            };
            if (n < 0 or n > 0x10FFFF) {
                return TerminfoError.ExpandTypeMismatch;
            }
            let utf8_buf: [4]u8 = undefined;
            const len = std.unicode.utf8Encode(@as(u21, @intCast(n)), &utf8_buf) catch return TerminfoError.ExpandTypeMismatch;
            output.appendSlice(allocator, utf8_buf[0..len]) catch return TerminfoError.OutOfMemory;
        },
        .Decimal, .Oct, .Hex, .HexUpper => {
            const val = switch (top) {
                .Number => |v| v,
                .String => return TerminfoError.ExpandTypeMismatch,
            };
            let num_buf: [64]u8 = undefined;
            const digits: []const u8 = switch (p.format) {
                .Decimal => std.fmt.bufPrint(&num_buf, "{d}", .{ if (val < 0) -val else val }) catch return TerminfoError.ExpandInvalid,
                .Oct => std.fmt.bufPrint(&num_buf, "{o}", .{ @as(u32, @bitCast(val)) }) catch return TerminfoError.ExpandInvalid,
                .Hex => std.fmt.bufPrint(&num_buf, "{x}", .{ @as(u32, @bitCast(val)) }) catch return TerminfoError.ExpandInvalid,
                .HexUpper => std.fmt.bufPrint(&num_buf, "{X}", .{ @as(u32, @bitCast(val)) }) catch return TerminfoError.ExpandInvalid,
                else => unreachable,
            };
            const prec_zeros: usize = if (p.flags.precision > digits.len) (p.flags.precision - digits.len) else 0;
            const prefix: []const u8 = if (p.format == Format.Decimal)
                (if (val < 0) "-" else if (p.flags.sign) "+" else "")
            else if (p.flags.alternate)
                (switch (p.format) {
                    .Oct => "0",
                    .Hex => "0x",
                    .HexUpper => "0X",
                    else => "",
                })
            else
                "";

            const total_len = prefix.len + prec_zeros + digits.len;
            if (!p.flags.left and p.flags.width > total_len) {
                try writePadding(allocator, output, p.flags.width - total_len, pad_char);
            }
            output.appendSlice(allocator, prefix) catch return TerminfoError.OutOfMemory;
            try writePadding(allocator, output, prec_zeros, '0');
            output.appendSlice(allocator, digits) catch return TerminfoError.OutOfMemory;
            if (p.flags.left and p.flags.width > total_len) {
                try writePadding(allocator, output, p.flags.width - total_len, pad_char);
            }
        },
    }
}
