// Source: crates.io/interpolate_name@0.2.4 (https://github.com/lu-zero/interpolate_name, MIT) | Upstream LOC: 204 -> CP LOC: 169 (82.8%)
// Procedural macro expanders `#[interpolate_name(spec)]` and `#[interpolate_test(spec, args...)]`.

const std = @import("std");

pub const InterpolateNameError = error{
    InvalidAttributeArgs,
    NotAFunction,
    MissingFunctionName,
    OutOfMemory,
};

fn isIdentChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
}

pub struct ParsedFnHeader {
    /// Leading attributes/visibility tokens before `fn`.
    pub prefix_attrs: []const u8,
    /// Function identifier immediately following `fn`.
    pub name: []const u8,
}

/// Extract leading tokens before `fn` and the function identifier from a Rust function item.
pub fn parseFnAttrsAndName(item: []const u8): !ParsedFnHeader {
    let i: usize = 0;
    while (i < item.len) {
        if (i + 2 <= item.len and std.mem.eql(u8, item[i .. i + 2], "fn")) {
            const left_ok = i == 0 or !isIdentChar(item[i - 1]);
            const right_ok = (i + 2 == item.len) or !isIdentChar(item[i + 2]);
            if (left_ok and right_ok) {
                const prefix = std.mem.trim(u8, item[0..i], " \t\r\n");
                let p = i + 2;
                while (p < item.len and (item[p] == ' ' or item[p] == '\t' or item[p] == '\r' or item[p] == '\n')) : (p += 1) {}
                const name_start = p;
                while (p < item.len and isIdentChar(item[p])) : (p += 1) {}
                if (p == name_start) return InterpolateNameError.MissingFunctionName;
                return .{ .prefix_attrs = prefix, .name = item[name_start..p] };
            }
        }
        i += 1;
    }
    return InterpolateNameError.NotAFunction;
}

/// Extract just the function name from a Rust function item.
pub fn fnName(item: []const u8): ![]const u8 {
    const parsed = try parseFnAttrsAndName(item);
    return parsed.name;
}

/// Partition leading outer attributes into `interpolate_test(...)` attributes and all other attributes.
pub struct PartitionedAttrs {
    pub interpolate_attrs: [][]const u8,
    pub other_attrs: [][]const u8,
    pub fn_body_without_attrs: []const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.interpolate_attrs.len > 0) allocator.free(_.interpolate_attrs);
        if (_.other_attrs.len > 0) allocator.free(_.other_attrs);
    }
}

pub fn partitionFnAttributes(allocator: std.mem.Allocator, item: []const u8): !PartitionedAttrs {
    let interp: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer interp.deinit(allocator);
    let other: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer other.deinit(allocator);

    let i: usize = 0;
    while (i < item.len) {
        while (i < item.len and (item[i] == ' ' or item[i] == '\t' or item[i] == '\r' or item[i] == '\n')) : (i += 1) {}
        if (i + 1 >= item.len or item[i] != '#' or item[i + 1] != '[') break;
        const start = i;
        let depth: usize = 0;
        i += 1;
        while (i < item.len) {
            if (item[i] == '[') depth += 1;
            if (item[i] == ']') {
                if (depth > 0) depth -= 1;
                if (depth == 0) {
                    i += 1;
                    break;
                }
            }
            i += 1;
        }
        const attr_raw = item[start..i];
        if (std.mem.indexOf(u8, attr_raw, "interpolate_test") != null) {
            try interp.append(allocator, attr_raw);
        } else {
            try other.append(allocator, attr_raw);
        }
    }

    return .{
        .interpolate_attrs = try interp.toOwnedSlice(allocator),
        .other_attrs = try other.toOwnedSlice(allocator),
        .fn_body_without_attrs = std.mem.trimStart(u8, item[i..], " \t\r\n"),
    };
}

/// Expand `#[interpolate_name(specifier)]` on `item`, wrapping it in `fn <name>_<specifier>()`.
pub fn interpolateName(allocator: std.mem.Allocator, attr: []const u8, item: []const u8): ![]u8 {
    const spec = std.mem.trim(u8, attr, " \t\r\n");
    if (spec.len == 0 or std.mem.indexOfAny(u8, spec, " \t\r\n,") != null) {
        return InterpolateNameError.InvalidAttributeArgs;
    }
    const parsed = try parseFnAttrsAndName(item);
    if (parsed.prefix_attrs.len > 0) {
        return std.fmt.allocPrint(
            allocator,
            "{s}\nfn {s}_{s}() {{\n    {s}\n    return {s}();\n}}",
            .{ parsed.prefix_attrs, parsed.name, spec, item, parsed.name },
        );
    }
    return std.fmt.allocPrint(
        allocator,
        "fn {s}_{s}() {{\n    {s}\n    return {s}();\n}}",
        .{ parsed.name, spec, item, parsed.name },
    );
}

/// Expand `#[interpolate_test(specifier, arg1, arg2, ...)]` on `item`,
/// generating a `#[test] fn <name>_<specifier>() { return <name>(arg1, arg2, ...); }`.
pub fn interpolateTest(allocator: std.mem.Allocator, attr: []const u8, item: []const u8): ![]u8 {
    const trimmed = std.mem.trim(u8, attr, " \t\r\n");
    const comma = std.mem.indexOfScalar(u8, trimmed, ',') orelse return InterpolateNameError.InvalidAttributeArgs;
    const spec = std.mem.trim(u8, trimmed[0..comma], " \t\r\n");
    const args = std.mem.trim(u8, trimmed[comma + 1 ..], " \t\r\n");
    if (spec.len == 0 or args.len == 0) return InterpolateNameError.InvalidAttributeArgs;

    let part = try partitionFnAttributes(allocator, item);
    defer part.deinit(allocator);
    const name = try fnName(part.fn_body_without_attrs);

    let item_out: std.ArrayListUnmanaged(u8) = .empty;
    defer item_out.deinit(allocator);
    let i: usize = 0;
    while (i < part.interpolate_attrs.len) {
        try item_out.appendSlice(allocator, part.interpolate_attrs[i]);
        try item_out.append(allocator, '\n');
        i += 1;
    }
    if (part.interpolate_attrs.len > 0) {
        let j: usize = 0;
        while (j < part.other_attrs.len) {
            try item_out.appendSlice(allocator, part.other_attrs[j]);
            try item_out.append(allocator, '\n');
            j += 1;
        }
    }
    try item_out.appendSlice(allocator, part.fn_body_without_attrs);

    let other_out: std.ArrayListUnmanaged(u8) = .empty;
    defer other_out.deinit(allocator);
    i = 0;
    while (i < part.other_attrs.len) {
        try other_out.appendSlice(allocator, part.other_attrs[i]);
        try other_out.append(allocator, '\n');
        i += 1;
    }

    return std.fmt.allocPrint(
        allocator,
        "{s}\n\n#[test]\n{s}fn {s}_{s}() {{\n    return {s}({s});\n}}",
        .{ item_out.items, other_out.items, name, spec, name, args },
    );
}
