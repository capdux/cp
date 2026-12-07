// DOM element matcher and `Picker` class (`pickAll`, `pick1`).
// 1:1 port of `Picker` from `selderee@0.12.0`.
const std = @import("std");
import {
    CombinatorKind,
    ValueContainer,
    DecisionTreeNode,
    DecisionTreeNodeKind,
    compareSpecificity,
} from "./ast.cp";

/// Name-value attribute pair on a `DomElement`.
pub struct DomAttr {
    pub name: []const u8,
    pub value: []const u8,
}

/// Lightweight HTML element representation for evaluating a `DecisionTree` with `Picker`.
pub struct DomElement {
    pub tagName: []const u8,
    pub attrs: []const DomAttr = &.{},
    pub parent: (*const DomElement)? = null,
    pub prevSibling: (*const DomElement)? = null,
    pub hasChildren: bool = false,
    pub isFirstChild: bool = false,
    pub isLastChild: bool = false,

    /// Look up an attribute value by name (case-insensitive for HTML).
    pub fn getAttr(name: []const u8): ([]const u8)? {
        for (attr of _.attrs) {
            if (std.ascii.eqlIgnoreCase(attr.name, name)) {
                return attr.value;
            }
        }
        return null;
    }

    /// Return whether an attribute with `name` is present.
    pub fn hasAttr(name: []const u8): bool {
        return _.getAttr(name) != null;
    }
}

fn checkPseudoClass(el: *const DomElement, name: []const u8): bool {
    if (std.mem.eql(u8, name, "empty")) {
        return !el.hasChildren;
    }
    if (std.mem.eql(u8, name, "first-child")) {
        return el.isFirstChild;
    }
    if (std.mem.eql(u8, name, "last-child")) {
        return el.isLastChild;
    }
    if (std.mem.eql(u8, name, "only-child")) {
        return el.isFirstChild and el.isLastChild;
    }
    if (std.mem.eql(u8, name, "any-link")) {
        const is_link_tag = std.ascii.eqlIgnoreCase(el.tagName, "a") or
            std.ascii.eqlIgnoreCase(el.tagName, "area");
        return is_link_tag and el.hasAttr("href");
    }
    return false;
}

fn evalNodes(
    allocator: std.mem.Allocator,
    nodes: []const DecisionTreeNode,
    stack: *std.ArrayList(*const DomElement),
    out: *std.ArrayList(ValueContainer),
): !void {
    if (stack.items.len == 0) return;
    const top = stack.items[stack.items.len - 1];

    for (node of nodes) {
        switch (node.kind) {
            .Terminal => {
                try out.append(allocator, node.valueContainer);
            },
            .TagName => {
                for (v of node.variants) {
                    if (std.ascii.eqlIgnoreCase(top.tagName, v.value)) {
                        try evalNodes(allocator, v.cont, stack, out);
                    }
                }
            },
            .AttrPresence => {
                if (top.hasAttr(node.name)) {
                    try evalNodes(allocator, node.cont, stack, out);
                }
            },
            .AttrValue => {
                if (actual := top.getAttr(node.name)) {
                    for (m of node.matchers) {
                        if (m.matches(actual)) {
                            try evalNodes(allocator, m.cont, stack, out);
                        }
                    }
                }
            },
            .PseudoClass => {
                if (checkPseudoClass(top, node.name)) {
                    try evalNodes(allocator, node.cont, stack, out);
                }
            },
            .PushElement => {
                const next_el: (*const DomElement)? = switch (node.combinator) {
                    .Child => top.parent,
                    .AdjacentSibling => top.prevSibling,
                };
                if (el := next_el) {
                    try stack.append(allocator, el);
                    try evalNodes(allocator, node.cont, stack, out);
                    * = stack.pop();
                }
            },
            .PopElement => {
                if (stack.items.len > 1) {
                    const saved = stack.pop().?;
                    try evalNodes(allocator, node.cont, stack, out);
                    try stack.append(allocator, saved);
                }
            },
        }
    }
}

/// Evaluate a decision tree's root branches against a `DomElement`, returning all matched `ValueContainer`s.
pub fn evaluateTree(
    allocator: std.mem.Allocator,
    branches: []const DecisionTreeNode,
    el: *const DomElement,
): ![]ValueContainer {
    let stack: std.ArrayList(*const DomElement) = .empty;
    defer stack.deinit(allocator);
    try stack.append(allocator, el);

    let out: std.ArrayList(ValueContainer) = .empty;
    errdefer out.deinit(allocator);

    try evalNodes(allocator, branches, &stack, &out);
    return out.toOwnedSlice(allocator);
}

/// Tie-breaking comparator preferring the selector that appeared earlier in input.
pub fn comparatorPreferFirst(acc: ValueContainer, next: ValueContainer): bool {
    const diff = compareSpecificity(next.specificity, acc.specificity);
    return diff > 0 or (diff == 0 and next.index < acc.index);
}

/// Tie-breaking comparator preferring the selector that appeared later in input.
pub fn comparatorPreferLast(acc: ValueContainer, next: ValueContainer): bool {
    const diff = compareSpecificity(next.specificity, acc.specificity);
    return diff > 0 or (diff == 0 and next.index > acc.index);
}

/// Wrapper around decision tree matching providing `pickAll` and `pick1`
/// (1:1 port of `Picker` from `selderee@0.12.0`).
pub struct Picker {
    branches: []const DecisionTreeNode,

    /// Create a new `Picker` from a `DecisionTree`'s compiled branches.
    pub static fn init(branches: []const DecisionTreeNode): Picker {
        return Picker{ .branches = branches };
    }

    /// Run the decision tree against one element and return all matched `ValueContainer`s.
    /// Caller owns the returned slice and must free it with `allocator`.
    pub fn pickAll(allocator: std.mem.Allocator, el: *const DomElement): ![]ValueContainer {
        return evaluateTree(allocator, _.branches, el);
    }

    /// Run the decision tree against one element and choose the value from the most
    /// specific matched selector, or `null` if nothing matched.
    pub fn pick1(allocator: std.mem.Allocator, el: *const DomElement, prefer_first: bool): !([]const u8)? {
        const results = try evaluateTree(allocator, _.branches, el);
        defer allocator.free(results);

        if (results.len == 0) {
            return null;
        }
        if (results.len == 1) {
            return results[0].value;
        }

        let best = results[0];
        let i: usize = 1;
        while (i < results.len) {
            const next = results[i];
            const better = if (prefer_first)
                comparatorPreferFirst(best, next)
            else
                comparatorPreferLast(best, next);
            if (better) {
                best = next;
            }
            i += 1;
        }
        return best.value;
    }
}
