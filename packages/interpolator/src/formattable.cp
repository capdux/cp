// Runtime Formattable value union and named/positional Context containers.
const std = @import("std");
import { Trait } from "./error.cp";

/// Runtime dynamically-typed value that records which formatting traits it implements.
pub union Formattable {
    /// UTF-8 string implementing both `Display` and `Debug`.
    str: []const u8,
    /// Display-only UTF-8 string (does not implement `Debug` or numeric traits).
    display_only: []const u8,
    /// Debug-only UTF-8 string (does not implement `Display`).
    debug_only: []const u8,
    /// Signed integer implementing `Display`, `Debug`, `Binary`, `Octal`, `LowerHex`, `UpperHex`, `LowerExp`, `UpperExp`.
    int: i128,
    /// Unsigned integer implementing `Display`, `Debug`, `Binary`, `Octal`, `LowerHex`, `UpperHex`, `LowerExp`, `UpperExp`.
    uint: u128,
    /// Floating-point number implementing `Display`, `Debug`, `LowerExp`, `UpperExp`.
    float: f64,
    /// Boolean value implementing `Display` and `Debug`.
    boolean: bool,
    /// Unicode scalar value implementing `Display` and `Debug`.
    char_val: u21,
    /// Memory address implementing `Pointer`, `Debug`, `LowerHex`, `UpperHex`.
    pointer: usize,
    /// Slice of nested `Formattable` items implementing `Iter` and `Debug`.
    list: []const Formattable,

    pub static fn fromStr(s: []const u8): Formattable {
        return Formattable { .str = s };
    }

    pub static fn display(s: []const u8): Formattable {
        return Formattable { .display_only = s };
    }

    pub static fn debug(s: []const u8): Formattable {
        return Formattable { .debug_only = s };
    }

    pub static fn debugDisplay(s: []const u8): Formattable {
        return Formattable { .str = s };
    }

    pub static fn integer(v: i128): Formattable {
        return Formattable { .int = v };
    }

    pub static fn fromI64(v: i64): Formattable {
        return Formattable { .int = @as(i128, v) };
    }

    pub static fn fromI32(v: i32): Formattable {
        return Formattable { .int = @as(i128, v) };
    }

    pub static fn unsignedInt(v: u128): Formattable {
        return Formattable { .uint = v };
    }

    pub static fn fromU64(v: u64): Formattable {
        return Formattable { .uint = @as(u128, v) };
    }

    pub static fn fromUsize(v: usize): Formattable {
        return Formattable { .uint = @as(u128, v) };
    }

    pub static fn fromFloat(v: f64): Formattable {
        return Formattable { .float = v };
    }

    pub static fn fromBool(v: bool): Formattable {
        return Formattable { .boolean = v };
    }

    pub static fn fromChar(c: u21): Formattable {
        return Formattable { .char_val = c };
    }

    pub static fn fromPointer(addr: usize): Formattable {
        return Formattable { .pointer = addr };
    }

    pub static fn iter(items: []const Formattable): Formattable {
        return Formattable { .list = items };
    }

    /// Returns true if this value implements the requested formatting trait.
    pub fn supportsTrait(t: Trait): bool {
        return switch (_.*) {
            .str => t == .display or t == .debug,
            .display_only => t == .display,
            .debug_only => t == .debug,
            .int, .uint => t == .display or t == .debug or t == .binary or t == .octal or
                t == .lower_hex or t == .upper_hex or t == .lower_exp or t == .upper_exp,
            .float => t == .display or t == .debug or t == .lower_exp or t == .upper_exp,
            .boolean => t == .display or t == .debug,
            .char_val => t == .display or t == .debug,
            .pointer => t == .pointer or t == .debug or t == .lower_hex or t == .upper_hex,
            .list => t == .iter or t == .debug,
        };
    }

    /// Extracts a non-negative `usize` when used as a dynamic width/precision parameter (`{width$}`).
    pub fn asUsize(): usize? {
        return switch (_.*) {
            .int => |v| if (v >= 0 and v <= std.math.maxInt(usize)) @as(usize, @intCast(v)) else null,
            .uint => |v| if (v <= std.math.maxInt(usize)) @as(usize, @intCast(v)) else null,
            else => null,
        };
    }

    /// Extracts the underlying slice when this value is a `.list`.
    pub fn asList(): ([]const Formattable)? {
        return switch (_.*) {
            .list => |items| items,
            else => null,
        };
    }

    /// Returns a human-readable type name for diagnostics.
    pub fn kindName(): []const u8 {
        return switch (_.*) {
            .str => "str",
            .display_only => "display",
            .debug_only => "debug",
            .int => "int",
            .uint => "uint",
            .float => "float",
            .boolean => "bool",
            .char_val => "char",
            .pointer => "pointer",
            .list => "iter",
        };
    }
}

/// Key-value pair for constructing a `Context` from a slice literal.
pub struct Entry {
    pub key: []const u8,
    pub value: Formattable,

    pub static fn new(key: []const u8, value: Formattable): Entry {
        return Entry { key: key, value: value };
    }
}

/// Formatting context mapping named keys and/or positional indices to `Formattable` values.
pub struct Context {
    pub map: std.StringHashMap(Formattable),
    pub positional: std.ArrayList(Formattable),
    /// Optional scoped override for the current `{}` element inside an `:i` iter loop.
    pub iter_current: Formattable?,

    pub static fn init(allocator: std.mem.Allocator): Context {
        return Context {
            map: std.StringHashMap(Formattable).init(allocator),
            positional: std.ArrayList(Formattable).empty,
            iter_current: null,
        };
    }

    pub static fn fromEntries(allocator: std.mem.Allocator, entries: []const Entry): Context! {
        let ctx = Context.init(allocator);
        errdefer ctx.deinit(allocator);
        for (i of 0..entries.len) {
            try ctx.put(entries[i].key, entries[i].value);
        }
        return ctx;
    }

    pub static fn fromPositional(allocator: std.mem.Allocator, items: []const Formattable): Context! {
        let ctx = Context.init(allocator);
        errdefer ctx.deinit(allocator);
        for (i of 0..items.len) {
            try ctx.push(allocator, items[i]);
        }
        return ctx;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.map.deinit();
        _.positional.deinit(allocator);
    }

    pub fn put(*_, key: []const u8, value: Formattable)! {
        try _.map.put(key, value);
    }

    pub fn push(*_, allocator: std.mem.Allocator, value: Formattable)! {
        try _.positional.append(allocator, value);
    }

    pub fn remove(*_, key: []const u8): bool {
        return _.map.remove(key);
    }

    pub fn contains(key: []const u8): bool {
        return _.map.contains(key);
    }

    pub fn namedCount(): usize {
        return _.map.count();
    }

    pub fn positionalCount(): usize {
        return _.positional.items.len;
    }

    /// Look up a value by key:
    /// 1. If `key` is empty and `iter_current` is set, returns `iter_current`.
    /// 2. Checks the named map first (supports numeric keys stored explicitly in map, e.g. `"0"`).
    /// 3. Falls back to positional slice if `key` parses as a `usize` index.
    pub fn get(key: []const u8): Formattable? {
        if (key.len == 0) {
            if (cur := _.iter_current) return cur;
        }
        if (v := _.map.get(key)) return v;
        if (idx := parseDecimalUsize(key)) {
            if (idx < _.positional.items.len) {
                return _.positional.items[idx];
            }
        }
        return null;
    }

    /// Look up a positional value by 0-based index, checking both `positional` and numeric map keys.
    pub fn getPositional(index: usize): Formattable? {
        if (index < _.positional.items.len) {
            return _.positional.items[index];
        }
        let buf: [24]u8 = undefined;
        const key = std.fmt.bufPrint(&buf, "{d}", .{ index }) catch return null;
        return _.map.get(key);
    }
}

fn parseDecimalUsize(s: []const u8): usize? {
    if (s.len == 0) return null;
    for (i of 0..s.len) {
        if (!std.ascii.isDigit(s[i])) return null;
    }
    return std.fmt.parseInt(usize, s, 10) catch null;
}
