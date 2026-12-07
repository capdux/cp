// Self-contained CSS selector parser, normalizer, reducer, and serializer
// providing the `parseley` interface consumed by `selderee`.
const std = @import("std");
import {
    Specificity,
    SeldereeError,
    AttrMatcherKind,
    CaseModifier,
    CombinatorKind,
    DecisionTreeOptions,
} from "./ast.cp";

/// Discriminator for parsed simple selector items.
pub enum SimpleSelectorKind {
    Tag,
    Class,
    Id,
    Universal,
    AttrPresence,
    AttrValue,
    PseudoClass,
    Combinator,
}

/// Parsed simple selector node.
pub struct SimpleSelector {
    pub kind: SimpleSelectorKind,
    pub name: []u8 = &.{},
    pub value: []u8 = &.{},
    pub matcher: AttrMatcherKind = AttrMatcherKind.Exact,
    pub modifier: CaseModifier = CaseModifier.None,
    pub combinator: CombinatorKind = CombinatorKind.Child,
    pub left: (*CompoundSelector)? = null,
    pub specificity: Specificity = .{ 0, 0, 0 },

    /// Clone this simple selector deeply into `allocator`.
    pub fn clone(allocator: std.mem.Allocator): !SimpleSelector {
        const n_dup = if (_.name.len > 0) try allocator.dupe(u8, _.name) else &.{};
        errdefer if (n_dup.len > 0) allocator.free(n_dup);
        const v_dup = if (_.value.len > 0) try allocator.dupe(u8, _.value) else &.{};
        errdefer if (v_dup.len > 0) allocator.free(v_dup);
        let left_dup: (*CompoundSelector)? = null;
        if (l := _.left) {
            let ptr = try allocator.create(CompoundSelector);
            errdefer allocator.destroy(ptr);
            ptr.* = try l.clone(allocator);
            left_dup = ptr;
        }
        return SimpleSelector{
            .kind = _.kind,
            .name = n_dup,
            .value = v_dup,
            .matcher = _.matcher,
            .modifier = _.modifier,
            .combinator = _.combinator,
            .left = left_dup,
            .specificity = _.specificity,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) allocator.free(_.name);
        if (_.value.len > 0) allocator.free(_.value);
        if (l := _.left) {
            l.deinit(allocator);
            allocator.destroy(l);
        }
    }
}

/// Parsed compound selector AST (`list` of simple selectors + total `specificity`).
pub struct CompoundSelector {
    pub list: std.ArrayList(SimpleSelector) = .empty,
    pub specificity: Specificity = .{ 0, 0, 0 },

    pub fn clone(allocator: std.mem.Allocator): !CompoundSelector {
        let out = CompoundSelector{ .specificity = _.specificity };
        errdefer out.deinit(allocator);
        for (item of _.list.items) {
            try out.list.append(allocator, try item.clone(allocator));
        }
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.list.items.len) {
            _.list.items[i].deinit(allocator);
            i += 1;
        }
        _.list.deinit(allocator);
    }
}

fn isIdentChar(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or
        (ch >= 'A' and ch <= 'Z') or
        (ch >= '0' and ch <= '9') or
        ch == '-' or
        ch == '_' or
        ch >= 0x80;
}

fn skipWs(src: []const u8, pos: *usize) {
    while (pos.* < src.len and (src[pos.*] == ' ' or src[pos.*] == '\t' or src[pos.*] == '\n' or src[pos.*] == '\r')) {
        pos.* += 1;
    }
}

fn readIdent(src: []const u8, pos: *usize): []const u8 {
    const start = pos.*;
    while (pos.* < src.len and isIdentChar(src[pos.*])) {
        pos.* += 1;
    }
    return src[start..pos.*];
}

fn addSpec(a: Specificity, b: Specificity): Specificity {
    return .{ a[0] + b[0], a[1] + b[1], a[2] + b[2] };
}

fn parseAttrSelector(allocator: std.mem.Allocator, src: []const u8, pos: *usize): !SimpleSelector {
    // Expect '['
    pos.* += 1;
    skipWs(src, pos);
    const attr_name_raw = readIdent(src, pos);
    if (attr_name_raw.len == 0) {
        return SeldereeError.InvalidSelector;
    }
    const attr_name = try allocator.dupe(u8, attr_name_raw);
    defer allocator.free(attr_name);
    skipWs(src, pos);

    if (pos.* < src.len and src[pos.*] == ']') {
        pos.* += 1;
        return SimpleSelector{
            .kind = SimpleSelectorKind.AttrPresence,
            .name = try allocator.dupe(u8, attr_name),
            .specificity = .{ 0, 1, 0 },
        };
    }

    // Parse matcher operator: =, ~=, |=, ^=, $=, *=
    let matcher = AttrMatcherKind.Exact;
    if (pos.* >= src.len) return SeldereeError.InvalidSelector;

    if (src[pos.*] == '=') {
        matcher = AttrMatcherKind.Exact;
        pos.* += 1;
    } else if (pos.* + 1 < src.len and src[pos.* + 1] == '=') {
        const prefix_ch = src[pos.*];
        if (prefix_ch == '~') {
            matcher = AttrMatcherKind.Includes;
        } else if (prefix_ch == '|') {
            matcher = AttrMatcherKind.DashMatch;
        } else if (prefix_ch == '^') {
            matcher = AttrMatcherKind.Prefix;
        } else if (prefix_ch == '$') {
            matcher = AttrMatcherKind.Suffix;
        } else if (prefix_ch == '*') {
            matcher = AttrMatcherKind.Substring;
        } else {
            return SeldereeError.InvalidSelector;
        }
        pos.* += 2;
    } else {
        return SeldereeError.InvalidSelector;
    }

    skipWs(src, pos);
    if (pos.* >= src.len) return SeldereeError.InvalidSelector;

    // Parse value (quoted or bare identifier)
    let raw_val: []const u8 = "";
    if (src[pos.*] == '"' or src[pos.*] == '\'') {
        const quote = src[pos.*];
        pos.* += 1;
        const v_start = pos.*;
        while (pos.* < src.len and src[pos.*] != quote) {
            pos.* += 1;
        }
        if (pos.* >= src.len) return SeldereeError.InvalidSelector;
        raw_val = src[v_start..pos.*];
        pos.* += 1;
    } else {
        const v_start = pos.*;
        while (pos.* < src.len and src[pos.*] != ']' and src[pos.*] != ' ' and src[pos.*] != '\t') {
            pos.* += 1;
        }
        raw_val = src[v_start..pos.*];
    }

    skipWs(src, pos);

    // Optional case modifier `i` or `s`
    let modifier = CaseModifier.None;
    if (pos.* < src.len and (src[pos.*] == 'i' or src[pos.*] == 'I')) {
        modifier = CaseModifier.Insensitive;
        pos.* += 1;
        skipWs(src, pos);
    } else if (pos.* < src.len and (src[pos.*] == 's' or src[pos.*] == 'S')) {
        modifier = CaseModifier.Sensitive;
        pos.* += 1;
        skipWs(src, pos);
    }

    if (pos.* >= src.len or src[pos.*] != ']') {
        return SeldereeError.InvalidSelector;
    }
    pos.* += 1;

    const n_dup = try allocator.dupe(u8, attr_name);
    errdefer allocator.free(n_dup);
    const v_dup = try allocator.dupe(u8, raw_val);

    return SimpleSelector{
        .kind = SimpleSelectorKind.AttrValue,
        .name = n_dup,
        .value = v_dup,
        .matcher = matcher,
        .modifier = modifier,
        .specificity = .{ 0, 1, 0 },
    };
}

/// Parse a single CSS complex selector (e.g. `div.card > a#top[href^="https" i]:first-child`)
/// into a `CompoundSelector` AST.
pub fn parse1(allocator: std.mem.Allocator, selector: []const u8): !CompoundSelector {
    let pos: usize = 0;
    skipWs(selector, &pos);
    if (pos >= selector.len) {
        return SeldereeError.InvalidSelector;
    }

    let current = CompoundSelector{};
    errdefer current.deinit(allocator);

    while (pos < selector.len) {
        const ch = selector[pos];
        if (ch == ' ' or ch == '\t' or ch == '\n' or ch == '\r' or ch == '>' or ch == '+') {
            skipWs(selector, &pos);
            if (pos >= selector.len) break;

            let comb_kind: CombinatorKind? = null;
            if (selector[pos] == '>') {
                comb_kind = CombinatorKind.Child;
                pos += 1;
                skipWs(selector, &pos);
            } else if (selector[pos] == '+') {
                comb_kind = CombinatorKind.AdjacentSibling;
                pos += 1;
                skipWs(selector, &pos);
            } else {
                return SeldereeError.UnsupportedSelectorKind;
            }

            let left_ptr = try allocator.create(CompoundSelector);
            left_ptr.* = current;
            const left_spec = left_ptr.specificity;
            current = CompoundSelector{ .specificity = left_spec };

            try current.list.append(allocator, SimpleSelector{
                .kind = SimpleSelectorKind.Combinator,
                .combinator = comb_kind.?,
                .left = left_ptr,
                .specificity = .{ 0, 0, 0 },
            });
            continue;
        }

        if (ch == '*') {
            pos += 1;
            try current.list.append(allocator, SimpleSelector{
                .kind = SimpleSelectorKind.Universal,
                .specificity = .{ 0, 0, 0 },
            });
        } else if (ch == '.') {
            pos += 1;
            const cls = readIdent(selector, &pos);
            if (cls.len == 0) return SeldereeError.InvalidSelector;
            const spec: Specificity = .{ 0, 1, 0 };
            current.specificity = addSpec(current.specificity, spec);
            try current.list.append(allocator, SimpleSelector{
                .kind = SimpleSelectorKind.Class,
                .name = try allocator.dupe(u8, cls),
                .specificity = spec,
            });
        } else if (ch == '#') {
            pos += 1;
            const id_name = readIdent(selector, &pos);
            if (id_name.len == 0) return SeldereeError.InvalidSelector;
            const spec: Specificity = .{ 1, 0, 0 };
            current.specificity = addSpec(current.specificity, spec);
            try current.list.append(allocator, SimpleSelector{
                .kind = SimpleSelectorKind.Id,
                .name = try allocator.dupe(u8, id_name),
                .specificity = spec,
            });
        } else if (ch == '[') {
            const attr_sel = try parseAttrSelector(allocator, selector, &pos);
            current.specificity = addSpec(current.specificity, attr_sel.specificity);
            try current.list.append(allocator, attr_sel);
        } else if (ch == ':') {
            pos += 1;
            const pc_name = readIdent(selector, &pos);
            if (pc_name.len == 0) return SeldereeError.InvalidSelector;
            const spec: Specificity = .{ 0, 1, 0 };
            current.specificity = addSpec(current.specificity, spec);
            try current.list.append(allocator, SimpleSelector{
                .kind = SimpleSelectorKind.PseudoClass,
                .name = try allocator.dupe(u8, pc_name),
                .specificity = spec,
            });
        } else if (isIdentChar(ch)) {
            const tag = readIdent(selector, &pos);
            const spec: Specificity = .{ 0, 0, 1 };
            current.specificity = addSpec(current.specificity, spec);
            try current.list.append(allocator, SimpleSelector{
                .kind = SimpleSelectorKind.Tag,
                .name = try allocator.dupe(u8, tag),
                .specificity = spec,
            });
        } else {
            return SeldereeError.InvalidSelector;
        }
    }

    return current;
}

/// Reduce `.class` -> `[class~=name]`, `#id` -> `[id=name]`, and drop `*` universal selectors.
/// Mirrors `reduceSelectorVariants(ast)` from `selderee`.
pub fn reduceSelectorVariants(allocator: std.mem.Allocator, ast: *CompoundSelector): !void {
    let new_list: std.ArrayList(SimpleSelector) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < new_list.items.len) {
            new_list.items[i].deinit(allocator);
            i += 1;
        }
        new_list.deinit(allocator);
    }

    let i: usize = 0;
    while (i < ast.list.items.len) {
        let sel = ast.list.items[i];
        switch (sel.kind) {
            .Class => {
                const attr_name = try allocator.dupe(u8, "class");
                try new_list.append(allocator, SimpleSelector{
                    .kind = SimpleSelectorKind.AttrValue,
                    .matcher = AttrMatcherKind.Includes,
                    .modifier = CaseModifier.None,
                    .name = attr_name,
                    .value = sel.name,
                    .specificity = sel.specificity,
                });
            },
            .Id => {
                const attr_name = try allocator.dupe(u8, "id");
                try new_list.append(allocator, SimpleSelector{
                    .kind = SimpleSelectorKind.AttrValue,
                    .matcher = AttrMatcherKind.Exact,
                    .modifier = CaseModifier.None,
                    .name = attr_name,
                    .value = sel.name,
                    .specificity = .{ 0, 1, 0 },
                });
            },
            .Combinator => {
                if (l := sel.left) {
                    try reduceSelectorVariants(allocator, l);
                }
                try new_list.append(allocator, sel);
            },
            .Universal => {
                sel.deinit(allocator);
            },
            else => {
                try new_list.append(allocator, sel);
            },
        }
        i += 1;
    }

    ast.list.deinit(allocator);
    ast.list = new_list;
}

fn toLowerInPlace(buf: []u8) {
    let i: usize = 0;
    while (i < buf.len) {
        if (buf[i] >= 'A' and buf[i] <= 'Z') {
            buf[i] += 32;
        }
        i += 1;
    }
}

fn containsAttrName(list: []const []const u8, name: []const u8): bool {
    for (item of list) {
        if (std.ascii.eqlIgnoreCase(item, name)) {
            return true;
        }
    }
    return false;
}

/// Normalize parsed selector AST in HTML mode: lowercases tag/attribute/pseudo-class names
/// and marks attributes listed in `options.attributesWithNormalizedValues` as case-insensitive
/// when no explicit modifier was given.
pub fn normalizeAst(ast: *CompoundSelector, options: DecisionTreeOptions) {
    let i: usize = 0;
    while (i < ast.list.items.len) {
        let sel = &ast.list.items[i];
        switch (sel.kind) {
            .Tag, .AttrPresence, .PseudoClass => {
                toLowerInPlace(sel.name);
            },
            .AttrValue => {
                toLowerInPlace(sel.name);
                if (sel.modifier == CaseModifier.None) {
                    if (containsAttrName(options.attributesWithNormalizedValues, sel.name)) {
                        sel.modifier = CaseModifier.Insensitive;
                    }
                }
            },
            .Combinator => {
                if (l := sel.left) {
                    normalizeAst(l, options);
                }
            },
            else => {},
        }
        i += 1;
    }
}

/// Serialize a `CompoundSelector` back into canonical CSS selector text
/// (used as the grouping key for combinator left-hand sides).
pub fn serializeAst(allocator: std.mem.Allocator, ast: *const CompoundSelector): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    for (sel of ast.list.items) {
        switch (sel.kind) {
            .Tag => try out.appendSlice(allocator, sel.name),
            .Class => {
                try out.append(allocator, '.');
                try out.appendSlice(allocator, sel.name);
            },
            .Id => {
                try out.append(allocator, '#');
                try out.appendSlice(allocator, sel.name);
            },
            .Universal => try out.append(allocator, '*'),
            .AttrPresence => {
                const s = try std.fmt.allocPrint(allocator, "[{s}]", .{sel.name});
                defer allocator.free(s);
                try out.appendSlice(allocator, s);
            },
            .AttrValue => {
                const mod_str = sel.modifier.asStr();
                const s = if (mod_str.len > 0)
                    try std.fmt.allocPrint(allocator, "[{s}{s}\"{s}\" {s}]", .{ sel.name, sel.matcher.asStr(), sel.value, mod_str })
                else
                    try std.fmt.allocPrint(allocator, "[{s}{s}\"{s}\"]", .{ sel.name, sel.matcher.asStr(), sel.value });
                defer allocator.free(s);
                try out.appendSlice(allocator, s);
            },
            .PseudoClass => {
                try out.append(allocator, ':');
                try out.appendSlice(allocator, sel.name);
            },
            .Combinator => {
                if (l := sel.left) {
                    const left_s = try serializeAst(allocator, l);
                    defer allocator.free(left_s);
                    const s = try std.fmt.allocPrint(allocator, "{s} {s} ", .{ left_s, sel.combinator.asStr() });
                    defer allocator.free(s);
                    try out.appendSlice(allocator, s);
                }
            },
        }
    }

    return out.toOwnedSlice(allocator);
}
