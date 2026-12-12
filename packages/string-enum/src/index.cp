// Source: crates.io/string_enum@2.0.0 (https://github.com/swc-project/swc.git, Apache-2.0) | Upstream LOC: 369 -> CP LOC: 325 (88.1%)
// String-backed enum runtime lookup & derive codegen (`as_str`, `FromStr`, `Debug`, `Display`, `Serialize`, `Deserialize`, aliases).

const std = @import("std");

pub const StringEnumError = error{
    MissingBacktickDocValue,
    UnknownVariant,
    DuplicateStringValue,
    OutOfMemory,
};

/// Single variant entry of a `#[derive(StringEnum)]` enum.
pub struct StringVariant {
    pub ident: []const u8,
    pub str_value: []const u8,
    pub aliases: []const []const u8,

    pub static fn init(ident: []const u8, str_value: []const u8): StringVariant {
        return StringVariant{
            .ident = ident,
            .str_value = str_value,
            .aliases = EMPTY_ALIASES,
        };
    }

    pub static fn withAliases(ident: []const u8, str_value: []const u8, aliases: []const []const u8): StringVariant {
        return StringVariant{
            .ident = ident,
            .str_value = str_value,
            .aliases = aliases,
        };
    }

    /// Return true if `input` matches either `str_value` or any declared `#[string_enum(alias("..."))]`.
    pub fn matches(input: []const u8): bool {
        if (std.mem.eql(u8, _.str_value, input)) return true;
        let i: usize = 0;
        while (i < _.aliases.len) {
            if (std.mem.eql(u8, _.aliases[i], input)) return true;
            i += 1;
        }
        return false;
    }
}

const EMPTY_ALIASES_BACKING: [1][]const u8 = .{""};
const EMPTY_ALIASES: []const []const u8 = EMPTY_ALIASES_BACKING[0..0];

/// Complete `#[derive(StringEnum)]` enum specification.
pub struct StringEnumSpec {
    pub ident: []const u8,
    pub generics: []const u8,
    pub variants: []const StringVariant,

    pub static fn init(ident: []const u8, variants: []const StringVariant): StringEnumSpec {
        return StringEnumSpec{
            .ident = ident,
            .generics = "",
            .variants = variants,
        };
    }

    /// Runtime `as_str()` lookup by variant index.
    pub fn asStr(index: usize): ([]const u8)? {
        if (index >= _.variants.len) return null;
        return _.variants[index].str_value;
    }

    /// Runtime `as_str()` lookup by variant identifier name.
    pub fn asStrByIdent(ident_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.variants.len) {
            if (std.mem.eql(u8, _.variants[i].ident, ident_name)) return _.variants[i].str_value;
            i += 1;
        }
        return null;
    }

    /// Runtime `FromStr` lookup returning the matching variant index (honoring aliases).
    pub fn fromStrIndex(input: []const u8): usize? {
        let i: usize = 0;
        while (i < _.variants.len) {
            if (_.variants[i].matches(input)) return i;
            i += 1;
        }
        return null;
    }

    /// Runtime `FromStr` lookup returning the matching variant identifier name.
    pub fn fromStrIdent(input: []const u8): ([]const u8)? {
        if (idx := _.fromStrIndex(input)) return _.variants[idx].ident;
        return null;
    }

    /// Validate that no two variants share the same primary string value.
    pub fn validateUnique(): !void {
        let i: usize = 0;
        while (i < _.variants.len) {
            let j = i + 1;
            while (j < _.variants.len) {
                if (std.mem.eql(u8, _.variants[i].str_value, _.variants[j].str_value)) {
                    return StringEnumError.DuplicateStringValue;
                }
                j += 1;
            }
            i += 1;
        }
    }
}

/// Extract a backtick-delimited string value from doc comment lines (e.g. `/// \`+\`` -> `"+"`).
pub fn extractDocStrValue(doc_lines: []const []const u8): ![]const u8 {
    let i: usize = 0;
    while (i < doc_lines.len) {
        let line = std.mem.trim(u8, doc_lines[i], " \t\r\n");
        if (std.mem.startsWith(u8, line, "///")) {
            line = std.mem.trim(u8, line[3..], " \t");
        }
        if (line.len >= 2 and line[0] == '`' and line[line.len - 1] == '`') {
            return line[1 .. line.len - 1];
        }
        i += 1;
    }
    return StringEnumError.MissingBacktickDocValue;
}

/// Generate `impl <Enum> { pub fn as_str(&self) -> &'static str { ... } }`.
pub fn generateAsStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    const hdr = try std.fmt.allocPrint(
        allocator,
        "impl{s} {s}{s} {{\n    pub fn as_str(&self) -> &'static str {{\n        match *self {{\n",
        .{ spec.generics, spec.ident, spec.generics },
    );
    defer allocator.free(hdr);
    try out.appendSlice(allocator, hdr);

    let i: usize = 0;
    while (i < spec.variants.len) {
        const v = spec.variants[i];
        const arm = try std.fmt.allocPrint(allocator, "            {s}::{s} => \"{s}\",\n", .{ spec.ident, v.ident, v.str_value });
        defer allocator.free(arm);
        try out.appendSlice(allocator, arm);
        i += 1;
    }
    try out.appendSlice(allocator, "        }\n    }\n}");
    return out.toOwnedSlice(allocator);
}

/// Generate `impl std::str::FromStr for <Enum>` including all `#[string_enum(alias("..."))]` patterns.
pub fn generateFromStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    const hdr = try std.fmt.allocPrint(
        allocator,
        "impl{s} ::std::str::FromStr for {s}{s} {{\n    type Err = ();\n    fn from_str(s: &str) -> Result<Self, ()> {{\n        match s {{\n",
        .{ spec.generics, spec.ident, spec.generics },
    );
    defer allocator.free(hdr);
    try out.appendSlice(allocator, hdr);

    let i: usize = 0;
    while (i < spec.variants.len) {
        const v = spec.variants[i];
        try out.appendSlice(allocator, "            \"");
        try out.appendSlice(allocator, v.str_value);
        try out.append(allocator, '"');
        let a: usize = 0;
        while (a < v.aliases.len) {
            try out.appendSlice(allocator, " | \"");
            try out.appendSlice(allocator, v.aliases[a]);
            try out.append(allocator, '"');
            a += 1;
        }
        const rhs = try std.fmt.allocPrint(allocator, " => Ok({s}::{s}),\n", .{ spec.ident, v.ident });
        defer allocator.free(rhs);
        try out.appendSlice(allocator, rhs);
        i += 1;
    }
    try out.appendSlice(allocator, "            _ => Err(()),\n        }\n    }\n}");
    return out.toOwnedSlice(allocator);
}

/// Generate `impl std::fmt::Display` or `impl std::fmt::Debug` delegating to `self.as_str()`.
pub fn generateFmtImpl(allocator: std.mem.Allocator, spec: StringEnumSpec, trait_path: []const u8): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "impl{s} {s} for {s}{s} {{\n    fn fmt(&self, f: &mut ::std::fmt::Formatter) -> ::std::fmt::Result {{\n        {s}::fmt(self.as_str(), f)\n    }}\n}}",
        .{ spec.generics, trait_path, spec.ident, spec.generics, trait_path },
    );
}

/// Generate `#[cfg(feature = "serde")] impl serde::Serialize` delegating to `serializer.serialize_str(self.as_str())`.
pub fn generateSerdeSerialize(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "#[cfg(feature = \"serde\")]\nimpl{s} ::serde::Serialize for {s}{s} {{\n    fn serialize<S: ::serde::Serializer>(&self, serializer: S) -> Result<S::Ok, S::Error> {{\n        serializer.serialize_str(self.as_str())\n    }}\n}}",
        .{ spec.generics, spec.ident, spec.generics },
    );
}

/// Generate `#[cfg(feature = "serde")] impl serde::Deserialize` delegating to `FromStr`.
pub fn generateSerdeDeserialize(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "#[cfg(feature = \"serde\")]\nimpl<'de> ::serde::Deserialize<'de> for {s} {{\n    fn deserialize<D: ::serde::Deserializer<'de>>(deserializer: D) -> Result<Self, D::Error> {{\n        let s = <&str as ::serde::Deserialize>::deserialize(deserializer)?;\n        s.parse().map_err(|_| ::serde::de::Error::unknown_variant(s, &[]))\n    }}\n}}",
        .{spec.ident},
    );
}

/// Generate the full `#[derive(StringEnum)]` output (`as_str`, `FromStr`, `Serialize`, `Deserialize`, `Debug`, `Display`).
pub fn deriveStringEnum(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8 {
    try spec.validateUnique();
    const s1 = try generateAsStr(allocator, spec);
    defer allocator.free(s1);
    const s2 = try generateFromStr(allocator, spec);
    defer allocator.free(s2);
    const s3 = try generateSerdeSerialize(allocator, spec);
    defer allocator.free(s3);
    const s4 = try generateSerdeDeserialize(allocator, spec);
    defer allocator.free(s4);
    const s5 = try generateFmtImpl(allocator, spec, "::std::fmt::Debug");
    defer allocator.free(s5);
    const s6 = try generateFmtImpl(allocator, spec, "::std::fmt::Display");
    defer allocator.free(s6);
    return std.fmt.allocPrint(allocator, "{s}\n\n{s}\n\n{s}\n\n{s}\n\n{s}\n\n{s}", .{ s1, s2, s3, s4, s5, s6 });
}

/// Format a comma-separated list of all canonical string values in `spec`.
pub fn formatExpectedValues(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < spec.variants.len) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        try out.append(allocator, '`');
        try out.appendSlice(allocator, spec.variants[i].str_value);
        try out.append(allocator, '`');
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Count total recognized strings across all variants (primary values + aliases).
pub fn totalMatchableStrings(spec: StringEnumSpec): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < spec.variants.len) {
        n += 1 + spec.variants[i].aliases.len;
        i += 1;
    }
    return n;
}

/// Return true if `input` is a valid string representation for any variant in `spec`.
pub fn isValidString(spec: StringEnumSpec, input: []const u8): bool {
    return spec.fromStrIndex(input) != null;
}

/// Format a variant as its Rust Debug string (`"value"`).
pub fn formatDebug(allocator: std.mem.Allocator, spec: StringEnumSpec, index: usize): ![]u8 {
    const s = spec.asStr(index) orelse return StringEnumError.UnknownVariant;
    return std.fmt.allocPrint(allocator, "\"{s}\"", .{s});
}

/// Generate a `TryFrom<&str>` impl delegating to `FromStr` for `spec`.
pub fn generateTryFromStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "impl ::std::convert::TryFrom<&str> for {s} {{\n    type Error = ();\n    fn try_from(s: &str) -> Result<Self, Self::Error> {{\n        ::std::str::FromStr::from_str(s)\n    }}\n}}",
        .{spec.enum_name},
    );
}

/// Generate `From<Enum> for &'static str` delegating to `as_str`.
pub fn generateIntoStaticStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "impl ::std::convert::From<{s}> for &'static str {{\n    fn from(v: {s}) -> &'static str {{\n        v.as_str()\n    }}\n}}",
        .{ spec.enum_name, spec.enum_name },
    );
}

/// Return the canonical primary string value for a variant by its identifier name.
pub fn primaryValueForIdent(spec: StringEnumSpec, ident: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < spec.variants.len) {
        if (std.mem.eql(u8, spec.variants[i].ident, ident)) {
            return spec.variants[i].str_value;
        }
        i += 1;
    }
    return null;
}

/// Check whether `spec` contains any duplicate primary or alias string values.
pub fn hasDuplicateStrings(spec: StringEnumSpec): bool {
    let i: usize = 0;
    while (i < spec.variants.len) {
        const vi = spec.variants[i];
        let j: usize = i + 1;
        while (j < spec.variants.len) {
            const vj = spec.variants[j];
            if (std.mem.eql(u8, vi.str_value, vj.str_value)) return true;
            let ai: usize = 0;
            while (ai < vi.aliases.len) {
                if (std.mem.eql(u8, vi.aliases[ai], vj.str_value)) return true;
                ai += 1;
            }
            let aj: usize = 0;
            while (aj < vj.aliases.len) {
                if (std.mem.eql(u8, vi.str_value, vj.aliases[aj])) return true;
                aj += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return false;
}

