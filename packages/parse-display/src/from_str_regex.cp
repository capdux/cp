// Type-directed regex inference for `#[from_str(regex_infer)]` (mirrors upstream `src/from_str_regex.rs`).

const std = @import("std");

/// Regular expression matching any string (non-greedy, dot matches newline). Equivalent to `"(?s:.*?)"`.
pub const ANY_REGEX: []const u8 = "(?s:.*?)";
pub const CHAR_REGEX: []const u8 = "(?s:.)";
pub const BOOL_REGEX: []const u8 = "true|false";
pub const UINT_REGEX: []const u8 = "[0-9]+";
pub const SINT_REGEX: []const u8 = "-?[0-9]+";
pub const FLOAT_REGEX: []const u8 = "[+-]?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?|[+-]?(?:inf|infinity|NaN)";
pub const IPV4_REGEX: []const u8 = "(?:[0-9]{1,3}\\.){3}[0-9]{1,3}";
pub const IPV6_REGEX: []const u8 = "[0-9a-fA-F:]+(?:\\.[0-9]{1,3}){0,3}";
pub const IP_REGEX: []const u8 = "(?:(?:[0-9]{1,3}\\.){3}[0-9]{1,3}|[0-9a-fA-F:]+)";
pub const SOCKET_V4_REGEX: []const u8 = "(?:[0-9]{1,3}\\.){3}[0-9]{1,3}:[0-9]+";
pub const SOCKET_V6_REGEX: []const u8 = "\\[[0-9a-fA-F:]+\\]:[0-9]+";
pub const SOCKET_REGEX: []const u8 = "(?:(?:[0-9]{1,3}\\.){3}[0-9]{1,3}|\\[[0-9a-fA-F:]+\\]):[0-9]+";

/// Return the inferred regex pattern for a comptime CP/Zig scalar or slice type `T`.
pub fn fromStrRegex(comptime T: type): []const u8 {
    if (T == bool) return BOOL_REGEX;
    if (T == u8 or T == u16 or T == u32 or T == u64 or T == u128 or T == usize) return UINT_REGEX;
    if (T == i8 or T == i16 or T == i32 or T == i64 or T == i128 or T == isize) return SINT_REGEX;
    if (T == f32 or T == f64) return FLOAT_REGEX;
    return ANY_REGEX;
}

/// Return the inferred regex pattern for a Rust/CP type name string (e.g. `"u32"`, `"i64"`, `"f64"`, `"Ipv4Addr"`, `"NonZero<u32>"`).
pub fn fromStrRegexByName(type_name: []const u8): []const u8 {
    const clean = unwrapNonZeroName(std.mem.trim(u8, type_name, " \t"));
    if (std.mem.eql(u8, clean, "char")) return CHAR_REGEX;
    if (std.mem.eql(u8, clean, "bool")) return BOOL_REGEX;
    if (isUnsignedIntName(clean)) return UINT_REGEX;
    if (isSignedIntName(clean)) return SINT_REGEX;
    if (std.mem.eql(u8, clean, "f32") or std.mem.eql(u8, clean, "f64")) return FLOAT_REGEX;
    if (std.mem.eql(u8, clean, "Ipv4Addr")) return IPV4_REGEX;
    if (std.mem.eql(u8, clean, "Ipv6Addr")) return IPV6_REGEX;
    if (std.mem.eql(u8, clean, "IpAddr")) return IP_REGEX;
    if (std.mem.eql(u8, clean, "SocketAddrV4")) return SOCKET_V4_REGEX;
    if (std.mem.eql(u8, clean, "SocketAddrV6")) return SOCKET_V6_REGEX;
    if (std.mem.eql(u8, clean, "SocketAddr")) return SOCKET_REGEX;
    return ANY_REGEX;
}

/// Strip `NonZero<...>` or `NonZeroU32` / `NonZeroI64` wrapper names to their underlying integer name.
pub fn unwrapNonZeroName(type_name: []const u8): []const u8 {
    if (std.mem.startsWith(u8, type_name, "NonZero<") and type_name[type_name.len - 1] == '>') {
        return std.mem.trim(u8, type_name[8 .. type_name.len - 1], " \t");
    }
    if (std.mem.eql(u8, type_name, "NonZeroU8")) return "u8";
    if (std.mem.eql(u8, type_name, "NonZeroU16")) return "u16";
    if (std.mem.eql(u8, type_name, "NonZeroU32")) return "u32";
    if (std.mem.eql(u8, type_name, "NonZeroU64")) return "u64";
    if (std.mem.eql(u8, type_name, "NonZeroU128")) return "u128";
    if (std.mem.eql(u8, type_name, "NonZeroUsize")) return "usize";
    if (std.mem.eql(u8, type_name, "NonZeroI8")) return "i8";
    if (std.mem.eql(u8, type_name, "NonZeroI16")) return "i16";
    if (std.mem.eql(u8, type_name, "NonZeroI32")) return "i32";
    if (std.mem.eql(u8, type_name, "NonZeroI64")) return "i64";
    if (std.mem.eql(u8, type_name, "NonZeroI128")) return "i128";
    if (std.mem.eql(u8, type_name, "NonZeroIsize")) return "isize";
    return type_name;
}

pub fn isUnsignedIntName(name: []const u8): bool {
    return std.mem.eql(u8, name, "u8") or
        std.mem.eql(u8, name, "u16") or
        std.mem.eql(u8, name, "u32") or
        std.mem.eql(u8, name, "u64") or
        std.mem.eql(u8, name, "u128") or
        std.mem.eql(u8, name, "usize");
}

pub fn isSignedIntName(name: []const u8): bool {
    return std.mem.eql(u8, name, "i8") or
        std.mem.eql(u8, name, "i16") or
        std.mem.eql(u8, name, "i32") or
        std.mem.eql(u8, name, "i64") or
        std.mem.eql(u8, name, "i128") or
        std.mem.eql(u8, name, "isize");
}

/// Escape regex metacharacters in a literal template fragment so it matches verbatim.
pub fn escapeRegexLiteral(allocator: std.mem.Allocator, literal: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < literal.len) {
        const ch = literal[i];
        const special = ch == '\\' or ch == '.' or ch == '+' or ch == '*' or ch == '?' or
            ch == '(' or ch == ')' or ch == '|' or ch == '[' or ch == ']' or
            ch == '{' or ch == '}' or ch == '^' or ch == '$';
        if (special) try out.append(allocator, '\\');
        try out.append(allocator, ch);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Check whether `value` matches the scalar pattern for `type_name` (unsigned int, signed int, bool, float, char).
pub fn matchesTypePattern(type_name: []const u8, value: []const u8): bool {
    const clean = unwrapNonZeroName(type_name);
    if (std.mem.eql(u8, clean, "bool")) {
        return std.mem.eql(u8, value, "true") or std.mem.eql(u8, value, "false");
    }
    if (std.mem.eql(u8, clean, "char")) {
        return value.len == 1;
    }
    if (isUnsignedIntName(clean)) {
        if (value.len == 0) return false;
        let i: usize = 0;
        while (i < value.len) {
            if (value[i] < '0' or value[i] > '9') return false;
            i += 1;
        }
        return true;
    }
    if (isSignedIntName(clean)) {
        if (value.len == 0) return false;
        let i: usize = if (value[0] == '-' or value[0] == '+') 1 else 0;
        if (i >= value.len) return false;
        while (i < value.len) {
            if (value[i] < '0' or value[i] > '9') return false;
            i += 1;
        }
        return true;
    }
    if (std.mem.eql(u8, clean, "f32") or std.mem.eql(u8, clean, "f64")) {
        * = std.fmt.parseFloat(f64, value) catch return false;
        return true;
    }
    return true;
}

/// Custom field format adapter entry pairing a type/field name with a regex pattern.
pub struct CustomFormatEntry {
    pub name: []const u8,
    pub pattern: []const u8,
}

/// Registry mapping custom format names to regex patterns (mirrors `FromStrFormat::regex_pattern`).
pub struct RegexRegistry {
    pub entries: std.ArrayListUnmanaged(CustomFormatEntry),

    pub static fn init(): RegexRegistry {
        return RegexRegistry{ .entries = std.ArrayListUnmanaged(CustomFormatEntry).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn register(*_, allocator: std.mem.Allocator, name: []const u8, pattern: []const u8): !void {
        try _.entries.append(allocator, CustomFormatEntry{ .name = name, .pattern = pattern });
    }

    pub fn lookup(name: []const u8): []const u8 {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                return _.entries.items[i].pattern;
            }
            i += 1;
        }
        return fromStrRegexByName(name);
    }
}
