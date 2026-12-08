// Source: crates.io/macro_rules_attribute@0.2.3 (https://github.com/danielhenrymantilla/macro_rules_attribute-rs, Apache-2.0 OR MIT OR Zlib) | Upstream LOC: 568 -> CP LOC: 496 (87.3%)
// Declarative macro-as-attribute engine: `#[apply(macro!)]`, `#[macro_rules_attribute(macro!)]`, and `#[derive(macro_rules_derive!)]`.

const std = @import("std");

pub const MacroAttrError = error{
    EmptyMacroPath,
    InvalidMacroPath,
    TrailingBangUnsupported,
    EmptyDeriveList,
    InvalidCustomArgs,
    InvalidAttrSyntax,
    OutOfMemory,
};

/// Invocation style supported by `macro_rules_attribute`.
pub enum InvocationKind {
    Apply,
    MacroRulesAttribute,
    MacroRulesDerive,
}

/// Parsed macro target path and optional extra arguments from `#[apply(path::to::macro!)]` or `#[apply(my_macro, arg1)]`.
pub struct MacroTarget {
    pub path: []const u8,
    pub extra_args: ([]const u8)?,
    pub had_bang: bool,

    pub static fn parse(raw: []const u8): !MacroTarget {
        const s = std.mem.trim(u8, raw, " \t\n\r");
        if (s.len == 0) return MacroAttrError.EmptyMacroPath;

        // Support `path::to::macro!`, `path::to::macro`, or `path::to::macro!(extra_args)` / `path::to::macro, extra_args`
        if (bang := std.mem.indexOfScalar(u8, s, '!')) {
            const p = std.mem.trim(u8, s[0..bang], " \t");
            if (p.len == 0 or !isValidRustPath(p)) return MacroAttrError.InvalidMacroPath;
            const after = std.mem.trim(u8, s[bang + 1 ..], " \t");
            if (after.len == 0) {
                return MacroTarget{ .path = p, .extra_args = null, .had_bang = true };
            }
            if (after.len >= 2 and ((after[0] == '(' and after[after.len - 1] == ')') or
                (after[0] == '[' and after[after.len - 1] == ']') or
                (after[0] == '{' and after[after.len - 1] == '}')))
            {
                return MacroTarget{
                    .path = p,
                    .extra_args = std.mem.trim(u8, after[1 .. after.len - 1], " \t"),
                    .had_bang = true,
                };
            }
            return MacroAttrError.InvalidCustomArgs;
        }

        if (comma := std.mem.indexOfScalar(u8, s, ',')) {
            const p = std.mem.trim(u8, s[0..comma], " \t");
            if (p.len == 0 or !isValidRustPath(p)) return MacroAttrError.InvalidMacroPath;
            const rest = std.mem.trim(u8, s[comma + 1 ..], " \t");
            return MacroTarget{
                .path = p,
                .extra_args = if (rest.len > 0) rest else null,
                .had_bang = false,
            };
        }

        if (!isValidRustPath(s)) return MacroAttrError.InvalidMacroPath;
        return MacroTarget{ .path = s, .extra_args = null, .had_bang = false };
    }

    /// Format as canonical `<path>!` macro invocation prefix.
    pub fn formatMacroCall(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "{s}!", .{_.path});
    }
}

/// Expand `#[apply(macro_path)]` / `#[macro_rules_attribute(macro_path)]` around `item_src`.
/// Produces `<macro_path>! { <extra_args> <item_src> }` (or `<macro_path>! { <item_src> }`).
pub fn expandApply(
    allocator: std.mem.Allocator,
    attr_args: []const u8,
    item_src: []const u8,
): ![]u8 {
    const target = try MacroTarget.parse(attr_args);
    if (extra := target.extra_args) {
        if (extra.len > 0) {
            return std.fmt.allocPrint(allocator, "{s}! {{\n    {s},\n    {s}\n}}", .{
                target.path,
                extra,
                item_src,
            });
        }
    }
    return std.fmt.allocPrint(allocator, "{s}! {{\n    {s}\n}}", .{
        target.path,
        item_src,
    });
}

/// Alias matching upstream `macro_rules_attribute::macro_rules_attribute`.
pub fn expandMacroRulesAttribute(
    allocator: std.mem.Allocator,
    attr_args: []const u8,
    item_src: []const u8,
): ![]u8 {
    return expandApply(allocator, attr_args, item_src);
}

/// Expand `#[derive(macro_rules_derive!)]` / `#[macro_rules_derive(M1, M2)]`:
/// Keeps the original `item_src` intact AND emits `M1! { <item_src> }`, `M2! { <item_src> }`, ...
pub fn expandDerive(
    allocator: std.mem.Allocator,
    derive_list: []const u8,
    item_src: []const u8,
): ![]u8 {
    let targets = try parseTargetList(allocator, derive_list);
    defer targets.deinit(allocator);
    if (targets.items.len == 0) return MacroAttrError.EmptyDeriveList;

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, item_src);
    let i: usize = 0;
    while (i < targets.items.len) {
        const t = targets.items[i];
        const call = try std.fmt.allocPrint(allocator, "\n\n{s}! {{\n    {s}\n}}", .{ t.path, item_src });
        defer allocator.free(call);
        try out.appendSlice(allocator, call);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Parse a comma-separated list of macro targets (for `#[macro_rules_derive(A!, B, c::D!)]`).
pub fn parseTargetList(allocator: std.mem.Allocator, raw: []const u8): !std.ArrayListUnmanaged(MacroTarget) {
    let list: std.ArrayListUnmanaged(MacroTarget) = .empty;
    errdefer list.deinit(allocator);

    let pos: usize = 0;
    while (pos < raw.len) {
        const next_comma = std.mem.indexOfScalarPos(u8, raw, pos, ',') orelse raw.len;
        const seg = std.mem.trim(u8, raw[pos..next_comma], " \t\n\r");
        if (seg.len > 0) {
            const t = try MacroTarget.parse(seg);
            try list.append(allocator, t);
        }
        pos = if (next_comma < raw.len) next_comma + 1 else raw.len;
    }
    return list;
}

/// Configuration for `attribute_alias!` (mirrors `macro_rules_attribute::attribute_alias!`).
pub struct AttributeAlias {
    pub alias_name: []const u8,
    pub expanded_attrs: []const []const u8,

    pub static fn init(alias_name: []const u8, expanded_attrs: []const []const u8): AttributeAlias {
        return AttributeAlias{
            .alias_name = alias_name,
            .expanded_attrs = expanded_attrs,
        };
    }

    /// Generate the `macro_rules! <alias_name>` definition that expands to all bundled attributes + `$it`.
    pub fn generateMacroRules(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        const hdr = try std.fmt.allocPrint(allocator, "macro_rules! {s} {{\n    ( $($it:item)* ) => (\n", .{_.alias_name});
        defer allocator.free(hdr);
        try out.appendSlice(allocator, hdr);

        try out.appendSlice(allocator, "        $(\n");
        let i: usize = 0;
        while (i < _.expanded_attrs.len) {
            const line = try std.fmt.allocPrint(allocator, "            {s}\n", .{_.expanded_attrs[i]});
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
            i += 1;
        }
        try out.appendSlice(allocator, "            $it\n        )*\n    );\n}");
        return out.toOwnedSlice(allocator);
    }

    /// Directly apply this alias to `item_src` by prepending every bundled attribute.
    pub fn applyToItem(allocator: std.mem.Allocator, item_src: []const u8): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.expanded_attrs.len) {
            try out.appendSlice(allocator, _.expanded_attrs[i]);
            try out.append(allocator, '\n');
            i += 1;
        }
        try out.appendSlice(allocator, item_src);
        return out.toOwnedSlice(allocator);
    }
}

/// Registry of named `AttributeAlias` definitions for multi-attribute pipeline expansion.
pub struct AliasRegistry {
    pub aliases: std.ArrayListUnmanaged(AttributeAlias),

    pub static fn init(): AliasRegistry {
        return AliasRegistry{ .aliases = std.ArrayListUnmanaged(AttributeAlias).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.aliases.deinit(allocator);
    }

    pub fn register(*_, allocator: std.mem.Allocator, alias: AttributeAlias): !void {
        try _.aliases.append(allocator, alias);
    }

    pub fn find(name: []const u8): AttributeAlias? {
        let i: usize = 0;
        while (i < _.aliases.items.len) {
            if (std.mem.eql(u8, _.aliases.items[i].alias_name, name)) {
                return _.aliases.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Expand an alias by name onto `item_src`, falling back to `expandApply` if not registered as an alias.
    pub fn expandOrApply(allocator: std.mem.Allocator, name_or_macro: []const u8, item_src: []const u8): ![]u8 {
        if (al := _.find(name_or_macro)) {
            return al.applyToItem(allocator, item_src);
        }
        return expandApply(allocator, name_or_macro, item_src);
    }
}

/// Compose a chain of `#[apply(...)]` macro paths inside-out: `[outer, inner]` -> `outer! { inner! { item } }`.
pub fn expandApplyChain(
    allocator: std.mem.Allocator,
    macro_paths: []const []const u8,
    item_src: []const u8,
): ![]u8 {
    let current = try allocator.dupe(u8, item_src);
    errdefer allocator.free(current);

    let idx = macro_paths.len;
    while (idx > 0) {
        idx -= 1;
        const next_s = try expandApply(allocator, macro_paths[idx], current);
        allocator.free(current);
        current = next_s;
    }
    return current;
}

/// Parse a leading `#[apply(...)]` or `#[macro_rules_attribute(...)]` attribute from raw source text.
pub struct ParsedSourceAttr {
    pub kind: InvocationKind,
    pub args: []const u8,
    pub item_src: []const u8,
}

pub fn parseLeadingMacroAttr(src: []const u8): ParsedSourceAttr? {
    const start = skipWs(src, 0);
    if (start + 2 >= src.len or src[start] != '#' or src[start + 1] != '[') return null;
    const close_b = findClosingBracket(src, start + 1) orelse return null;
    const inside = std.mem.trim(u8, src[start + 2 .. close_b], " \t\n\r");
    const lparen = std.mem.indexOfScalar(u8, inside, '(') orelse return null;
    if (inside[inside.len - 1] != ')') return null;

    const attr_name = std.mem.trim(u8, inside[0..lparen], " \t");
    const args = std.mem.trim(u8, inside[lparen + 1 .. inside.len - 1], " \t");
    const kind: InvocationKind = if (std.mem.endsWith(u8, attr_name, "apply"))
        InvocationKind.Apply
    else if (std.mem.endsWith(u8, attr_name, "macro_rules_attribute"))
        InvocationKind.MacroRulesAttribute
    else if (std.mem.endsWith(u8, attr_name, "macro_rules_derive"))
        InvocationKind.MacroRulesDerive
    else
        return null;

    const rest_start = skipWs(src, close_b + 1);
    return ParsedSourceAttr{
        .kind = kind,
        .args = args,
        .item_src = src[rest_start..],
    };
}

/// Validate a Rust macro path (`foo`, `crate::foo`, `::a::b::c`).
pub fn isValidRustPath(path_str: []const u8): bool {
    if (path_str.len == 0) return false;
    let i: usize = 0;
    if (std.mem.startsWith(u8, path_str, "::")) i = 2;
    if (i >= path_str.len) return false;

    let expecting_ident = true;
    while (i < path_str.len) {
        if (expecting_ident) {
            const c0 = path_str[i];
            if (!((c0 >= 'a' and c0 <= 'z') or (c0 >= 'A' and c0 <= 'Z') or c0 == '_')) return false;
            i += 1;
            while (i < path_str.len and isIdentChar(path_str[i])) i += 1;
            expecting_ident = false;
        } else {
            if (i + 1 >= path_str.len or path_str[i] != ':' or path_str[i + 1] != ':') return false;
            i += 2;
            expecting_ident = true;
        }
    }
    return !expecting_ident;
}

/// Strip a trailing `!` from a macro path if present.
pub fn stripTrailingBang(raw: []const u8): []const u8 {
    const s = std.mem.trim(u8, raw, " \t");
    if (s.len > 0 and s[s.len - 1] == '!') return std.mem.trim(u8, s[0 .. s.len - 1], " \t");
    return s;
}

/// Expand a raw source snippet that starts with `#[apply(...)]` or `#[macro_rules_derive(...)]`.
pub fn expandSource(allocator: std.mem.Allocator, src: []const u8): ![]u8 {
    const parsed = parseLeadingMacroAttr(src) orelse return MacroAttrError.InvalidAttrSyntax;
    return switch (parsed.kind) {
        .Apply => expandApply(allocator, parsed.args, parsed.item_src),
        .MacroRulesAttribute => expandMacroRulesAttribute(allocator, parsed.args, parsed.item_src),
        .MacroRulesDerive => expandDerive(allocator, parsed.args, parsed.item_src),
    };
}

/// Return true if `src` starts with a recognized `macro_rules_attribute` attribute.
pub fn hasMacroRulesAttr(src: []const u8): bool {
    return parseLeadingMacroAttr(src) != null;
}

/// Count how many macro invocations (`<path>! {`) appear in an expanded output string.
pub fn countMacroInvocations(expanded: []const u8): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i + 2 < expanded.len) {
        if (expanded[i] == '!' and expanded[i + 1] == ' ' and expanded[i + 2] == '{') {
            n += 1;
            i += 3;
            continue;
        }
        i += 1;
    }
    return n;
}

/// Wrap an item in a synthetic `const _: () = { <expanded> };` scope (matching derive hygiene).
pub fn wrapInAnonymousConst(allocator: std.mem.Allocator, body: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "const _: () = {{\n{s}\n}};", .{body});
}

/// Generate a `#[macro_export]` re-export stub for a macro path.
pub fn generateReexport(allocator: std.mem.Allocator, macro_name: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "pub use {s};", .{stripTrailingBang(macro_name)});
}

/// Validate that all macro paths in a comma-separated list are syntactically valid.
pub fn validateMacroList(allocator: std.mem.Allocator, raw_list: []const u8): bool {
    let list = parseTargetList(allocator, raw_list) catch return false;
    defer list.deinit(allocator);
    return list.items.len > 0;
}

fn isIdentChar(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '_';
}

fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t' or s[i] == '\n' or s[i] == '\r')) i += 1;
    return i;
}

fn findClosingBracket(s: []const u8, open_idx: usize): usize? {
    let depth: usize = 0;
    let i = open_idx;
    while (i < s.len) {
        if (s[i] == '[') {
            depth += 1;
        } else if (s[i] == ']') {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

/// Format an attribute invocation string `#[apply(<macro_path>!)]`.
pub fn formatApplyAttr(allocator: std.mem.Allocator, macro_path: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "#[apply({s}!)]", .{stripTrailingBang(macro_path)});
}

/// Format a derive attribute invocation string `#[macro_rules_derive(<list>)]`.
pub fn formatDeriveAttr(allocator: std.mem.Allocator, derive_list: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "#[macro_rules_derive({s})]", .{derive_list});
}

/// Normalize a macro path by trimming whitespace and ensuring a single trailing `!`.
pub fn normalizeMacroPath(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const clean = stripTrailingBang(raw);
    if (!isValidRustPath(clean)) return MacroAttrError.InvalidMacroPath;
    return std.fmt.allocPrint(allocator, "{s}!", .{clean});
}

/// Count path segments in a Rust macro path (`a::b::c` -> `3`).
pub fn pathSegmentCount(path_str: []const u8): usize {
    const clean = stripTrailingBang(path_str);
    if (clean.len == 0) return 0;
    let count: usize = 1;
    let i: usize = if (std.mem.startsWith(u8, clean, "::")) 2 else 0;
    while (i + 1 < clean.len) {
        if (clean[i] == ':' and clean[i + 1] == ':') {
            count += 1;
            i += 2;
            continue;
        }
        i += 1;
    }
    return count;
}

/// Extract the final macro identifier from a qualified path (`crate::macros::my_attr!` -> `"my_attr"`).
pub fn macroBaseName(path_str: []const u8): []const u8 {
    const clean = stripTrailingBang(path_str);
    let i = clean.len;
    while (i >= 2) {
        if (clean[i - 2] == ':' and clean[i - 1] == ':') {
            return clean[i..];
        }
        i -= 1;
    }
    return clean;
}

/// Check if an attribute alias name matches any standard `macro_rules_attribute` built-in.
pub fn isBuiltinAttrName(name: []const u8): bool {
    return std.mem.eql(u8, name, "apply") or
        std.mem.eql(u8, name, "macro_rules_attribute") or
        std.mem.eql(u8, name, "macro_rules_derive") or
        std.mem.eql(u8, name, "attribute_alias");
}

/// Build a comma-separated list of normalized macro paths from a slice of names.
pub fn joinMacroList(allocator: std.mem.Allocator, names: []const []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < names.len) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        const norm = try normalizeMacroPath(allocator, names[i]);
        defer allocator.free(norm);
        try out.appendSlice(allocator, norm);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Split an expanded `#[macro_rules_derive]` output into non-empty block count.
pub fn hasDeriveExpansion(expanded: []const u8, macro_name: []const u8): bool {
    const base = macroBaseName(macro_name);
    return std.mem.indexOf(u8, expanded, base) != null and countMacroInvocations(expanded) > 0;
}

/// Check whether `target` carries extra arguments alongside the macro path.
pub fn hasExtraArgs(target: MacroTarget): bool {
    if (e := target.extra_args) return e.len > 0;
    return false;
}

/// Convenience helper: apply an `AttributeAlias` and also wrap in a macro call.
pub fn applyAliasAndMacro(
    allocator: std.mem.Allocator,
    alias: AttributeAlias,
    macro_path: []const u8,
    item_src: []const u8,
): ![]u8 {
    const aliased = try alias.applyToItem(allocator, item_src);
    defer allocator.free(aliased);
    return expandApply(allocator, macro_path, aliased);
}

/// Build a diagnostic error message for an invalid `#[apply(...)]` attribute.
pub fn errorDescription(err_code: MacroAttrError): []const u8 {
    return switch (err_code) {
        MacroAttrError.EmptyMacroPath => "empty macro path in #[apply(...)]",
        MacroAttrError.InvalidMacroPath => "invalid Rust macro path syntax",
        MacroAttrError.TrailingBangUnsupported => "unexpected trailing '!'",
        MacroAttrError.EmptyDeriveList => "empty derive list in #[macro_rules_derive(...)]",
        MacroAttrError.InvalidCustomArgs => "malformed custom macro arguments",
        MacroAttrError.InvalidAttrSyntax => "expected #[apply(...)], #[macro_rules_attribute(...)], or #[macro_rules_derive(...)]",
        MacroAttrError.OutOfMemory => "out of memory during macro attribute expansion",
    };
}
