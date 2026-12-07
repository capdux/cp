// Decision tree AST node definitions and attribute value matcher predicates.
// Mirrors `selderee` Ast & Types definitions 1:1.
const std = @import("std");

/// Specificity as defined by the W3C Selectors specification: `[id, class, tag]`.
pub const Specificity = [3]i32;

/// Compare two specificities lexicographically (`> 0` if `a > b`, `< 0` if `a < b`, `0` if equal).
pub fn compareSpecificity(a: Specificity, b: Specificity): i32 {
    if (a[0] != b[0]) return a[0] - b[0];
    if (a[1] != b[1]) return a[1] - b[1];
    return a[2] - b[2];
}

/// Errors produced during selector parsing or decision tree construction.
pub const SeldereeError = error{
    InvalidSelector,
    UnsupportedSelectorKind,
    UnsupportedPseudoClass,
    MissingSimpleSelector,
    OutOfMemory,
};

/// Attribute value matching operator.
pub enum AttrMatcherKind {
    Exact,
    Includes,
    DashMatch,
    Prefix,
    Suffix,
    Substring,

    /// Return the CSS operator string (`=`, `~=`, `|=`, `^=`, `$=`, `*=`).
    pub fn asStr(): []const u8 {
        switch (_) {
            .Exact => return "=",
            .Includes => return "~=",
            .DashMatch => return "|=",
            .Prefix => return "^=",
            .Suffix => return "$=",
            .Substring => return "*=",
        }
    }
}

/// Case-sensitivity modifier for attribute value selectors (`i`, `s`, or none).
pub enum CaseModifier {
    None,
    Insensitive,
    Sensitive,

    /// Return the CSS modifier string (`"i"`, `"s"`, or `""`).
    pub fn asStr(): []const u8 {
        switch (_) {
            .None => return "",
            .Insensitive => return "i",
            .Sensitive => return "s",
        }
    }
}

/// Supported CSS combinator kinds (`>` and `+`).
pub enum CombinatorKind {
    Child,
    AdjacentSibling,

    /// Return the CSS combinator string (`">"` or `"+"`).
    pub fn asStr(): []const u8 {
        switch (_) {
            .Child => return ">",
            .AdjacentSibling => return "+",
        }
    }
}

/// Container for the associated value, selector specificity, and input index.
pub struct ValueContainer {
    pub index: usize,
    pub specificity: Specificity,
    pub value: []const u8,
}

/// Input `(selector, value)` pair passed to `DecisionTree.init`.
pub struct SelectorEntry {
    pub selector: []const u8,
    pub value: []const u8,
}

/// Options for `DecisionTree` construction.
pub struct DecisionTreeOptions {
    /// Attribute names whose values should be case-insensitive by default when no
    /// explicit `i`/`s` modifier is provided.
    pub attributesWithNormalizedValues: []const []const u8 = &.{},
}

/// Discriminator for decision tree AST nodes.
pub enum DecisionTreeNodeKind {
    Terminal,
    TagName,
    AttrPresence,
    AttrValue,
    PseudoClass,
    PushElement,
    PopElement,
}

/// String value variant branch under a `TagName` node.
pub struct VariantNode {
    pub value: []const u8,
    pub cont: []DecisionTreeNode,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.value);
        freeNodes(allocator, _.cont);
    }
}

/// Attribute value matcher branch under an `AttrValue` node.
pub struct MatcherNode {
    pub matcher: AttrMatcherKind,
    pub modifier: CaseModifier,
    pub value: []const u8,
    pub cont: []DecisionTreeNode,

    /// Evaluate the attribute value predicate against `actual` (1:1 port of `getAttrValuePredicate`).
    pub fn matches(actual: []const u8): bool {
        return evalAttrPredicate(_.matcher, _.modifier, _.value, actual);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.value);
        freeNodes(allocator, _.cont);
    }
}

/// Unified decision tree node covering all 7 `selderee` AST node types.
pub struct DecisionTreeNode {
    pub kind: DecisionTreeNodeKind,
    pub valueContainer: ValueContainer = ValueContainer{
        .index = 0,
        .specificity = .{ 0, 0, 0 },
        .value = "",
    },
    pub name: []const u8 = "",
    pub combinator: CombinatorKind = CombinatorKind.Child,
    pub variants: []VariantNode = &.{},
    pub matchers: []MatcherNode = &.{},
    pub cont: []DecisionTreeNode = &.{},
    owned_name: bool = false,
    owned_value: bool = false,

    /// Release all heap memory owned by this node and its subtree.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_name and _.name.len > 0) {
            allocator.free(_.name);
        }
        if (_.owned_value and _.valueContainer.value.len > 0) {
            allocator.free(_.valueContainer.value);
        }
        let i: usize = 0;
        while (i < _.variants.len) {
            _.variants[i].deinit(allocator);
            i += 1;
        }
        if (_.variants.len > 0) {
            allocator.free(_.variants);
        }
        let j: usize = 0;
        while (j < _.matchers.len) {
            _.matchers[j].deinit(allocator);
            j += 1;
        }
        if (_.matchers.len > 0) {
            allocator.free(_.matchers);
        }
        freeNodes(allocator, _.cont);
    }
}

/// Free a slice of `DecisionTreeNode`s recursively.
pub fn freeNodes(allocator: std.mem.Allocator, nodes: []DecisionTreeNode) {
    let i: usize = 0;
    while (i < nodes.len) {
        nodes[i].deinit(allocator);
        i += 1;
    }
    if (nodes.len > 0) {
        allocator.free(nodes);
    }
}

fn asciiLower(ch: u8): u8 {
    if (ch >= 'A' and ch <= 'Z') {
        return ch + 32;
    }
    return ch;
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
        i += 1;
    }
    return true;
}

fn startsWithIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len > haystack.len) return false;
    return eqlIgnoreCase(haystack[0..needle.len], needle);
}

fn endsWithIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len > haystack.len) return false;
    return eqlIgnoreCase(haystack[haystack.len - needle.len ..], needle);
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn includesWord(haystack: []const u8, word: []const u8, ignore_case: bool): bool {
    if (word.len == 0) return false;
    let i: usize = 0;
    while (i < haystack.len) {
        while (i < haystack.len and (haystack[i] == ' ' or haystack[i] == '\t')) {
            i += 1;
        }
        const start = i;
        while (i < haystack.len and haystack[i] != ' ' and haystack[i] != '\t') {
            i += 1;
        }
        if (i > start) {
            const seg = haystack[start..i];
            const matched = if (ignore_case) eqlIgnoreCase(seg, word) else std.mem.eql(u8, seg, word);
            if (matched) return true;
        }
    }
    return false;
}

/// Evaluate a CSS attribute value predicate (`=`, `~=`, `^=`, `$=`, `*=`, `|=`)
/// with optional case-insensitive (`i`) modifier.
pub fn evalAttrPredicate(
    matcher: AttrMatcherKind,
    modifier: CaseModifier,
    expected: []const u8,
    actual: []const u8,
): bool {
    const ci = (modifier == CaseModifier.Insensitive);
    switch (matcher) {
        .Exact => return if (ci) eqlIgnoreCase(expected, actual) else std.mem.eql(u8, expected, actual),
        .Includes => return includesWord(actual, expected, ci),
        .Prefix => return if (ci) startsWithIgnoreCase(actual, expected) else std.mem.startsWith(u8, actual, expected),
        .Suffix => return if (ci) endsWithIgnoreCase(actual, expected) else std.mem.endsWith(u8, actual, expected),
        .Substring => return if (ci) containsIgnoreCase(actual, expected) else std.mem.indexOf(u8, actual, expected) != null,
        .DashMatch => {
            if (ci) {
                if (eqlIgnoreCase(expected, actual)) return true;
                return startsWithIgnoreCase(actual, expected) and actual.len > expected.len and actual[expected.len] == '-';
            } else {
                if (std.mem.eql(u8, expected, actual)) return true;
                return std.mem.startsWith(u8, actual, expected) and actual.len > expected.len and actual[expected.len] == '-';
            }
        },
    }
}
