const std = @import("std");
import { parseDateTime } from "jsprim";

pub const DashdashError = error {
    UnknownOption,
    MissingArgument,
    UnexpectedArgument,
    InvalidNumber,
    InvalidInteger,
    InvalidPositiveInteger,
    InvalidDate,
    OptionNameCollision,
    OptionEnvCollision,
    InvalidOptionSpec,
    OutOfMemory,
};

pub enum OptionTypeKind: u8 {
    bool_t,
    string_t,
    number_t,
    integer_t,
    positive_integer_t,
    date_t,
    array_of_bool_t,
    array_of_string_t,
    array_of_number_t,
    array_of_integer_t,
    array_of_positive_integer_t,
    array_of_date_t,
}

pub struct OptionTypeInfo {
    pub name: []const u8,
    pub takes_arg: bool,
    pub is_array: bool,
    pub help_arg: []const u8,
    pub completion_type: []const u8,
}

pub fn getOptionTypeInfo(kind: OptionTypeKind): OptionTypeInfo {
    switch (kind) {
        .bool_t => return OptionTypeInfo { name: "bool", takes_arg: false, is_array: false, help_arg: "", completion_type: "none" },
        .string_t => return OptionTypeInfo { name: "string", takes_arg: true, is_array: false, help_arg: "ARG", completion_type: "string" },
        .number_t => return OptionTypeInfo { name: "number", takes_arg: true, is_array: false, help_arg: "NUM", completion_type: "number" },
        .integer_t => return OptionTypeInfo { name: "integer", takes_arg: true, is_array: false, help_arg: "INT", completion_type: "integer" },
        .positive_integer_t => return OptionTypeInfo { name: "positiveInteger", takes_arg: true, is_array: false, help_arg: "INT", completion_type: "positiveInteger" },
        .date_t => return OptionTypeInfo { name: "date", takes_arg: true, is_array: false, help_arg: "DATE", completion_type: "date" },
        .array_of_bool_t => return OptionTypeInfo { name: "arrayOfBool", takes_arg: false, is_array: true, help_arg: "", completion_type: "none" },
        .array_of_string_t => return OptionTypeInfo { name: "arrayOfString", takes_arg: true, is_array: true, help_arg: "ARG", completion_type: "string" },
        .array_of_number_t => return OptionTypeInfo { name: "arrayOfNumber", takes_arg: true, is_array: true, help_arg: "NUM", completion_type: "number" },
        .array_of_integer_t => return OptionTypeInfo { name: "arrayOfInteger", takes_arg: true, is_array: true, help_arg: "INT", completion_type: "integer" },
        .array_of_positive_integer_t => return OptionTypeInfo { name: "arrayOfPositiveInteger", takes_arg: true, is_array: true, help_arg: "INT", completion_type: "positiveInteger" },
        .array_of_date_t => return OptionTypeInfo { name: "arrayOfDate", takes_arg: true, is_array: true, help_arg: "DATE", completion_type: "date" },
    }
}

pub fn optionTypeFromName(name: []const u8): OptionTypeKind? {
    if (std.mem.eql(u8, name, "bool")) return OptionTypeKind.bool_t;
    if (std.mem.eql(u8, name, "string")) return OptionTypeKind.string_t;
    if (std.mem.eql(u8, name, "number")) return OptionTypeKind.number_t;
    if (std.mem.eql(u8, name, "integer")) return OptionTypeKind.integer_t;
    if (std.mem.eql(u8, name, "positiveInteger")) return OptionTypeKind.positive_integer_t;
    if (std.mem.eql(u8, name, "date")) return OptionTypeKind.date_t;
    if (std.mem.eql(u8, name, "arrayOfBool")) return OptionTypeKind.array_of_bool_t;
    if (std.mem.eql(u8, name, "arrayOfString")) return OptionTypeKind.array_of_string_t;
    if (std.mem.eql(u8, name, "arrayOfNumber")) return OptionTypeKind.array_of_number_t;
    if (std.mem.eql(u8, name, "arrayOfInteger")) return OptionTypeKind.array_of_integer_t;
    if (std.mem.eql(u8, name, "arrayOfPositiveInteger")) return OptionTypeKind.array_of_positive_integer_t;
    if (std.mem.eql(u8, name, "arrayOfDate")) return OptionTypeKind.array_of_date_t;
    return null;
}

pub enum OptValKind: u8 {
    none_v,
    bool_v,
    str_v,
    num_v,
    int_v,
    date_v,
    bool_arr_v,
    str_arr_v,
    num_arr_v,
    int_arr_v,
    date_arr_v,
}

pub struct OptVal {
    pub kind: OptValKind = OptValKind.none_v,
    pub bool_val: bool = false,
    pub str_val: []const u8 = "",
    pub num_val: f64 = 0.0,
    pub int_val: i64 = 0,
    pub date_val: i64 = 0,
    pub bool_arr: std.ArrayListUnmanaged(bool) = .empty,
    pub str_arr: std.ArrayListUnmanaged([]const u8) = .empty,
    pub num_arr: std.ArrayListUnmanaged(f64) = .empty,
    pub int_arr: std.ArrayListUnmanaged(i64) = .empty,
    pub date_arr: std.ArrayListUnmanaged(i64) = .empty,

    pub static fn makeBool(v: bool): OptVal {
        return OptVal { kind: OptValKind.bool_v, bool_val: v };
    }

    pub static fn makeStr(v: []const u8): OptVal {
        return OptVal { kind: OptValKind.str_v, str_val: v };
    }

    pub static fn makeNum(v: f64): OptVal {
        return OptVal { kind: OptValKind.num_v, num_val: v };
    }

    pub static fn makeInt(v: i64): OptVal {
        return OptVal { kind: OptValKind.int_v, int_val: v };
    }

    pub static fn makeDate(v: i64): OptVal {
        return OptVal { kind: OptValKind.date_v, date_val: v };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.bool_arr.deinit(allocator);
        _.str_arr.deinit(allocator);
        _.num_arr.deinit(allocator);
        _.int_arr.deinit(allocator);
        _.date_arr.deinit(allocator);
    }
}

pub struct OptionSpec {
    pub names: []const []const u8 = &.{},
    pub opt_type: OptionTypeKind = OptionTypeKind.bool_t,
    pub help: []const u8 = "",
    pub help_arg: ([]const u8)? = null,
    pub help_wrap: bool = true,
    pub env: []const []const u8 = &.{},
    pub default_val: OptVal? = null,
    pub hidden: bool = false,
    pub group: ([]const u8)? = null,
    pub completion_type: ([]const u8)? = null,
}

pub struct EnvEntry {
    pub key: []const u8,
    pub value: []const u8,
}

pub enum ValueSource: u8 {
    argv,
    env,
}

pub struct OrderItem {
    pub key: []u8,
    pub value: OptVal,
    pub source: ValueSource,
}

pub struct ParsedOptEntry {
    pub key: []u8,
    pub value: OptVal,
}

pub struct ParsedOpts {
    pub entries: std.ArrayListUnmanaged(ParsedOptEntry) = .empty,
    pub order: std.ArrayListUnmanaged(OrderItem) = .empty,
    pub args: std.ArrayListUnmanaged([]const u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            unsafe { allocator.free(_.entries.items[i].key); }
            _.entries.items[i].value.deinit(allocator);
        }
        _.entries.deinit(allocator);
        for (i of 0.._.order.items.len) {
            unsafe { allocator.free(_.order.items[i].key); }
            _.order.items[i].value.deinit(allocator);
        }
        _.order.deinit(allocator);
        _.args.deinit(allocator);
    }

    pub fn get(key: []const u8): OptVal? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    pub fn getBool(key: []const u8): bool? {
        const v = _.get(key) orelse return null;
        if (v.kind == OptValKind.bool_v) return v.bool_val;
        return null;
    }

    pub fn getString(key: []const u8): ([]const u8)? {
        const v = _.get(key) orelse return null;
        if (v.kind == OptValKind.str_v) return v.str_val;
        return null;
    }

    pub fn getNumber(key: []const u8): f64? {
        const v = _.get(key) orelse return null;
        if (v.kind == OptValKind.num_v) return v.num_val;
        return null;
    }

    pub fn getInt(key: []const u8): i64? {
        const v = _.get(key) orelse return null;
        if (v.kind == OptValKind.int_v) return v.int_val;
        return null;
    }

    pub fn getDate(key: []const u8): i64? {
        const v = _.get(key) orelse return null;
        if (v.kind == OptValKind.date_v) return v.date_val;
        return null;
    }

    pub fn getStringArray(key: []const u8): ([]const []const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key) and e.value.kind == OptValKind.str_arr_v) {
                return e.value.str_arr.items;
            }
        }
        return null;
    }

    pub fn getIntArray(key: []const u8): ([]const i64)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key) and e.value.kind == OptValKind.int_arr_v) {
                return e.value.int_arr.items;
            }
        }
        return null;
    }

    pub fn getBoolArray(key: []const u8): ([]const bool)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key) and e.value.kind == OptValKind.bool_arr_v) {
                return e.value.bool_arr.items;
            }
        }
        return null;
    }
}

pub struct ParserConfig {
    pub options: []const OptionSpec,
    pub allow_unknown: bool = false,
    pub interspersed: bool = true,
}

pub struct ParseInputs {
    pub argv: []const []const u8 = &.{},
    pub slice: usize = 0,
    pub env: []const EnvEntry = &.{},
}

pub struct HelpConfig {
    pub indent: usize = 4,
    pub heading_indent: usize? = null,
    pub sort_by_length: bool = true,
    pub max_col: usize = 80,
    pub help_col: usize? = null,
    pub min_help_col: usize = 20,
    pub max_help_col: usize = 40,
    pub include_env: bool = false,
    pub include_default: bool = false,
    pub help_wrap: bool = true,
}

pub struct BashCompletionArgs {
    pub name: []const u8,
    pub context: []const u8 = "",
    pub include_hidden: bool = false,
    pub spec_extra: ([]const u8)? = null,
    pub argtypes: []const []const u8 = &.{},
}

/// Transform option name to key by replacing '-' with '_'.
pub fn optionKeyFromName(allocator: std.mem.Allocator, name: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, name.len) };
    for (i of 0..name.len) {
        out[i] = if (name[i] == '-') '_' else name[i];
    }
    return out;
}

pub fn parseBool(arg: bool): bool {
    return arg;
}

pub fn parseString(arg: []const u8): []const u8 {
    return arg;
}

pub fn parseNumber(arg: []const u8): DashdashError!f64 {
    const trimmed = std.mem.trim(u8, arg, " \t\r\n");
    if (trimmed.len == 0) return DashdashError.InvalidNumber;
    const val = std.fmt.parseFloat(f64, trimmed) catch return DashdashError.InvalidNumber;
    if (std.math.isNan(val)) return DashdashError.InvalidNumber;
    return val;
}

pub fn parseInteger(arg: []const u8): DashdashError!i64 {
    if (arg.len == 0) return DashdashError.InvalidInteger;
    let i: usize = 0;
    if (arg[0] == '-') {
        if (arg.len == 1) return DashdashError.InvalidInteger;
        i = 1;
    }
    while (i < arg.len) {
        if (arg[i] < '0' or arg[i] > '9') return DashdashError.InvalidInteger;
        i += 1;
    }
    return std.fmt.parseInt(i64, arg, 10) catch return DashdashError.InvalidInteger;
}

pub fn parsePositiveInteger(arg: []const u8): DashdashError!i64 {
    if (arg.len == 0) return DashdashError.InvalidPositiveInteger;
    for (c of arg) {
        if (c < '0' or c > '9') return DashdashError.InvalidPositiveInteger;
    }
    const val = std.fmt.parseInt(i64, arg, 10) catch return DashdashError.InvalidPositiveInteger;
    if (val <= 0) return DashdashError.InvalidPositiveInteger;
    return val;
}

/// Parse epoch seconds (all digits) or ISO 8601 date string into Unix epoch milliseconds.
pub fn parseDate(arg: []const u8): DashdashError!i64 {
    if (arg.len == 0) return DashdashError.InvalidDate;
    let all_digits = true;
    for (c of arg) {
        if (c < '0' or c > '9') {
            all_digits = false;
            break;
        }
    }
    if (all_digits) {
        const secs = std.fmt.parseInt(i64, arg, 10) catch return DashdashError.InvalidDate;
        return secs * 1000;
    }
    // Support YYYY-MM-DD shorthand as midnight UTC
    if (arg.len == 10 and arg[4] == '-' and arg[7] == '-') {
        let buf: [24]u8 = undefined;
        @memcpy(buf[0..10], arg[0..10]);
        @memcpy(buf[10..20], "T00:00:00Z");
        return parseDateTime(buf[0..20]) catch return DashdashError.InvalidDate;
    }
    return parseDateTime(arg) catch return DashdashError.InvalidDate;
}
