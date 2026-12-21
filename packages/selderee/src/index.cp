// Source: npm/selderee@0.12.0 (https://github.com/mxxii/selderee, MIT) | Upstream LOC: 447 -> CP LOC: 504 (112.8%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Specificity,
    compareSpecificity,
    AttrMatcher,
    AttrModifier,
    CombinatorKind,
    SimpleSelector,
    CompoundSelector,
    parse,
} from "../../parseley/src/index.cp";

export { Specificity, compareSpecificity, AttrMatcher, AttrModifier, CombinatorKind } from "../../parseley/src/index.cp";

pub const SeldereeError = error{
    UnsupportedSelector,
    InvalidSelector,
    OutOfMemory,
};

pub struct SelectorEntry {
    pub selector: []const u8,
    pub value: []const u8,
}

pub struct DecisionTreeOptions {
    pub ignoreCase: bool = true,
}

pub struct ValueContainer {
    pub index: usize,
    pub specificity: Specificity,
    pub value: []const u8,
}

pub enum DecisionTreeNodeKind {
    Terminal,
    TagName,
    AttrPresence,
    AttrValue,
    PseudoClass,
    PushElement,
    PopElement,
}

pub struct VariantNode {
    pub value: []const u8,
    pub cont: []DecisionTreeNode,
}

pub struct MatcherNode {
    pub matcher: AttrMatcher,
    pub value: []const u8,
    pub modifier: AttrModifier?,
    pub cont: []DecisionTreeNode,

    pub fn matches(actual: []const u8): bool {
        return evalAttrPredicate(_.matcher, _.value, _.modifier, actual);
    }
}

pub struct DecisionTreeNode {
    pub kind: DecisionTreeNodeKind,
    pub name: []const u8 = "",
    pub combinator: CombinatorKind = .child,
    pub valueContainer: ValueContainer = ValueContainer{ .index = 0, .specificity = [0, 0, 0], .value = "" },
    pub variants: []VariantNode = &.{},
    pub matchers: []MatcherNode = &.{},
    pub cont: []DecisionTreeNode = &.{},
}

fn eqlCase(a: []const u8, b: []const u8, ci: bool): bool {
    return if (ci) std.ascii.eqlIgnoreCase(a, b) else std.mem.eql(u8, a, b);
}

fn startsWithCase(haystack: []const u8, prefix: []const u8, ci: bool): bool {
    if (prefix.len > haystack.len) return false;
    return eqlCase(haystack[0..prefix.len], prefix, ci);
}

fn endsWithCase(haystack: []const u8, suffix: []const u8, ci: bool): bool {
    if (suffix.len > haystack.len) return false;
    return eqlCase(haystack[haystack.len - suffix.len ..], suffix, ci);
}

fn containsCase(haystack: []const u8, needle: []const u8, ci: bool): bool {
    if (needle.len == 0) return false;
    if (!ci) return std.mem.indexOf(u8, haystack, needle) != null;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

pub fn evalAttrPredicate(matcher: AttrMatcher, expected: []const u8, modifier: AttrModifier?, actual: []const u8): bool {
    const ci = modifier != null and modifier.? == .i;
    return switch (matcher) {
        .eq => eqlCase(actual, expected, ci),
        .includes => {
            if (expected.len == 0) return false;
            let it = std.mem.tokenizeAny(u8, actual, " \t\r\n\x0c");
            while (tok := it.next()) {
                if (eqlCase(tok, expected, ci)) return true;
            }
            return false;
        },
        .dash_match => eqlCase(actual, expected, ci) or (actual.len > expected.len and startsWithCase(actual, expected, ci) and actual[expected.len] == '-'),
        .prefix => expected.len > 0 and startsWithCase(actual, expected, ci),
        .suffix => expected.len > 0 and endsWithCase(actual, expected, ci),
        .substring => containsCase(actual, expected, ci),
    };
}

struct Step {
    kind: DecisionTreeNodeKind,
    name: []const u8 = "",
    value: []const u8 = "",
    matcher: AttrMatcher = .eq,
    modifier: AttrModifier? = null,
    combinator: CombinatorKind = .child,
}

fn flattenCompound(allocator: std.mem.Allocator, comp: CompoundSelector, steps: *std.ArrayList(Step)): !void {
    for (s of comp.list) {
        switch (s) {
            .universal => {},
            .tag(t) => try steps.append(allocator, Step{ .kind = .TagName, .value = t.name }),
            .id(id) => try steps.append(allocator, Step{ .kind = .AttrValue, .name = "id", .matcher = .eq, .value = id.name }),
            .class(c) => try steps.append(allocator, Step{ .kind = .AttrValue, .name = "class", .matcher = .includes, .value = c.name }),
            .attr_presence(a) => try steps.append(allocator, Step{ .kind = .AttrPresence, .name = a.name }),
            .attr_value(a) => try steps.append(allocator, Step{ .kind = .AttrValue, .name = a.name, .matcher = a.matcher, .value = a.value, .modifier = a.modifier }),
            .pc(p) => try steps.append(allocator, Step{ .kind = .PseudoClass, .name = p.name }),
            .combinator(c) => {
                if (c.combinator != .child and c.combinator != .adjacent and c.combinator != .descendant and c.combinator != .sibling) {
                    return SeldereeError.UnsupportedSelector;
                }
                try steps.append(allocator, Step{ .kind = .PushElement, .combinator = c.combinator });
                try flattenCompound(allocator, c.left.*, steps);
                try steps.append(allocator, Step{ .kind = .PopElement });
            },
            else => return SeldereeError.UnsupportedSelector,
        }
    }
}

fn buildChain(allocator: std.mem.Allocator, steps: []const Step, vctr: ValueContainer): ![]DecisionTreeNode {
    let cur = try unsafe { allocator.alloc(DecisionTreeNode, 1) };
    cur[0] = DecisionTreeNode{ .kind = .Terminal, .valueContainer = vctr };
    let idx: usize = steps.len;
    while (idx > 0) {
        idx -= 1;
        const st = steps[idx];
        let next = try unsafe { allocator.alloc(DecisionTreeNode, 1) };
        next[0] = switch (st.kind) {
            .TagName => blk: {
                let vs = try unsafe { allocator.alloc(VariantNode, 1) };
                vs[0] = VariantNode{ .value = st.value, .cont = cur };
                break :blk DecisionTreeNode{ .kind = .TagName, .variants = vs };
            },
            .AttrValue => blk: {
                let ms = try unsafe { allocator.alloc(MatcherNode, 1) };
                ms[0] = MatcherNode{ .matcher = st.matcher, .value = st.value, .modifier = st.modifier, .cont = cur };
                break :blk DecisionTreeNode{ .kind = .AttrValue, .name = st.name, .matchers = ms };
            },
            .AttrPresence => DecisionTreeNode{ .kind = .AttrPresence, .name = st.name, .cont = cur },
            .PseudoClass => DecisionTreeNode{ .kind = .PseudoClass, .name = st.name, .cont = cur },
            .PushElement => DecisionTreeNode{ .kind = .PushElement, .combinator = st.combinator, .cont = cur },
            .PopElement => DecisionTreeNode{ .kind = .PopElement, .cont = cur },
            .Terminal => DecisionTreeNode{ .kind = .Terminal, .valueContainer = vctr },
        };
        cur = next;
    }
    return cur;
}

fn insertBranch(allocator: std.mem.Allocator, nodes: *std.ArrayList(DecisionTreeNode), steps: []const Step, vctr: ValueContainer): !void {
    if (steps.len == 0) {
        try nodes.append(allocator, DecisionTreeNode{ .kind = .Terminal, .valueContainer = vctr });
        return;
    }
    const st = steps[0];
    const rest = steps[1..];
    for (*node of nodes.items) {
        if (node.kind != st.kind) continue;
        switch (st.kind) {
            .TagName => {
                for (*v of node.variants) {
                    if (std.ascii.eqlIgnoreCase(v.value, st.value)) {
                        let sub: std.ArrayList(DecisionTreeNode) = .empty;
                        try sub.appendSlice(allocator, v.cont);
                        try insertBranch(allocator, &sub, rest, vctr);
                        v.cont = try sub.toOwnedSlice(allocator);
                        return;
                    }
                }
                let vs: std.ArrayList(VariantNode) = .empty;
                try vs.appendSlice(allocator, node.variants);
                try vs.append(allocator, VariantNode{ .value = st.value, .cont = try buildChain(allocator, rest, vctr) });
                node.variants = try vs.toOwnedSlice(allocator);
                return;
            },
            .AttrValue => {
                if (!std.ascii.eqlIgnoreCase(node.name, st.name)) continue;
                for (*m of node.matchers) {
                    if (m.matcher == st.matcher and m.modifier == st.modifier and std.mem.eql(u8, m.value, st.value)) {
                        let sub: std.ArrayList(DecisionTreeNode) = .empty;
                        try sub.appendSlice(allocator, m.cont);
                        try insertBranch(allocator, &sub, rest, vctr);
                        m.cont = try sub.toOwnedSlice(allocator);
                        return;
                    }
                }
                let ms: std.ArrayList(MatcherNode) = .empty;
                try ms.appendSlice(allocator, node.matchers);
                try ms.append(allocator, MatcherNode{ .matcher = st.matcher, .value = st.value, .modifier = st.modifier, .cont = try buildChain(allocator, rest, vctr) });
                node.matchers = try ms.toOwnedSlice(allocator);
                return;
            },
            .AttrPresence, .PseudoClass => {
                if (!std.ascii.eqlIgnoreCase(node.name, st.name)) continue;
                let sub: std.ArrayList(DecisionTreeNode) = .empty;
                try sub.appendSlice(allocator, node.cont);
                try insertBranch(allocator, &sub, rest, vctr);
                node.cont = try sub.toOwnedSlice(allocator);
                return;
            },
            .PushElement => {
                if (node.combinator != st.combinator) continue;
                let sub: std.ArrayList(DecisionTreeNode) = .empty;
                try sub.appendSlice(allocator, node.cont);
                try insertBranch(allocator, &sub, rest, vctr);
                node.cont = try sub.toOwnedSlice(allocator);
                return;
            },
            .PopElement => {
                let sub: std.ArrayList(DecisionTreeNode) = .empty;
                try sub.appendSlice(allocator, node.cont);
                try insertBranch(allocator, &sub, rest, vctr);
                node.cont = try sub.toOwnedSlice(allocator);
                return;
            },
            .Terminal => {},
        }
    }
    const chain = try buildChain(allocator, steps, vctr);
    try nodes.appendSlice(allocator, chain);
}

pub struct DecisionTree {
    arena: std.heap.ArenaAllocator,
    pub branches: []DecisionTreeNode,

    pub static fn init(allocator: std.mem.Allocator, entries: []const SelectorEntry, opts: DecisionTreeOptions): !DecisionTree {
        * = opts;
        let arena = std.heap.ArenaAllocator.init(allocator);
        errdefer arena.deinit();
        const a = arena.allocator();

        let root: std.ArrayList(DecisionTreeNode) = .empty;
        let idx: usize = 0;
        for (entry of entries) {
            const list_sel = parse(a, entry.selector) catch return SeldereeError.InvalidSelector;
            for (comp of list_sel.list) {
                let steps: std.ArrayList(Step) = .empty;
                try flattenCompound(a, comp, &steps);
                const vctr = ValueContainer{ .index = idx, .specificity = comp.specificity, .value = entry.value };
                try insertBranch(a, &root, steps.items, vctr);
            }
            idx += 1;
        }
        return DecisionTree{ .arena = arena, .branches = try root.toOwnedSlice(a) };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
        _.branches = &.{};
    }
}

struct LineTemplate { mid_head: []const u8, mid_body: []const u8, tail_head: []const u8, tail_body: []const u8 }
const THIN_LINES = LineTemplate{ .mid_head = "├─", .mid_body = "│ ", .tail_head = "└─", .tail_body = "  " };
const HEAVY_LINES = LineTemplate{ .mid_head = "┠─", .mid_body = "┃ ", .tail_head = "┖─", .tail_body = "  " };
const DOUBLE_LINES = LineTemplate{ .mid_head = "╟─", .mid_body = "║ ", .tail_head = "╙─", .tail_body = "  " };

fn matcherStr(m: AttrMatcher): []const u8 {
    return switch (m) { .eq => "=", .includes => "~=", .dash_match => "|=", .prefix => "^=", .suffix => "$=", .substring => "*=" };
}

fn combStr(c: CombinatorKind): []const u8 {
    return switch (c) { .child => ">", .adjacent => "+", .descendant => " ", .sibling => "~", .column => "||" };
}

fn prefixItems(allocator: std.mem.Allocator, tpl: LineTemplate, items: []const []u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) try out.appendByte('\n');
        const is_tail = i + 1 == items.len;
        try out.appendSlice(if (is_tail) tpl.tail_head else tpl.mid_head);
        let it = std.mem.splitScalar(u8, items[i], '\n');
        let first = true;
        while (line := it.next()) {
            if (!first) {
                try out.appendByte('\n');
                try out.appendSlice(if (is_tail) tpl.tail_body else tpl.mid_body);
            }
            try out.appendSlice(line);
            first = false;
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

fn treeifyNode(allocator: std.mem.Allocator, node: *const DecisionTreeNode): ![]u8 {
    return switch (node.kind) {
        .Terminal => std.fmt.allocPrint(allocator, "◁ #{d} [{d},{d},{d}] {s}", .{
            node.valueContainer.index, node.valueContainer.specificity[0], node.valueContainer.specificity[1], node.valueContainer.specificity[2], node.valueContainer.value,
        }),
        .TagName => {
            let rendered = try unsafe { allocator.alloc([]u8, node.variants.len) };
            defer { for (r of rendered) unsafe { allocator.free(r); } unsafe { allocator.free(rendered); } }
            let i: usize = 0;
            for (v of node.variants) {
                const sub = try treeifyArray(allocator, v.cont, HEAVY_LINES);
                defer { unsafe { allocator.free(sub); } }
                rendered[i] = try std.fmt.allocPrint(allocator, "◇ = {s}\n{s}", .{ v.value, sub });
                i += 1;
            }
            const body = try prefixItems(allocator, DOUBLE_LINES, rendered);
            defer { unsafe { allocator.free(body); } }
            return std.fmt.allocPrint(allocator, "◻ Tag name\n{s}", .{body});
        },
        .AttrValue => {
            let rendered = try unsafe { allocator.alloc([]u8, node.matchers.len) };
            defer { for (r of rendered) unsafe { allocator.free(r); } unsafe { allocator.free(rendered); } }
            let i: usize = 0;
            for (m of node.matchers) {
                const sub = try treeifyArray(allocator, m.cont, HEAVY_LINES);
                defer { unsafe { allocator.free(sub); } }
                const mod_s: []const u8 = if (md := m.modifier) (if (md == .i) " i" else " s") else "";
                rendered[i] = try std.fmt.allocPrint(allocator, "◈ {s} \"{s}\"{s}\n{s}", .{ matcherStr(m.matcher), m.value, mod_s, sub });
                i += 1;
            }
            const body = try prefixItems(allocator, DOUBLE_LINES, rendered);
            defer { unsafe { allocator.free(body); } }
            return std.fmt.allocPrint(allocator, "▣ Attr value: {s}\n{s}", .{ node.name, body });
        },
        .AttrPresence => {
            const sub = try treeifyArray(allocator, node.cont, HEAVY_LINES);
            defer { unsafe { allocator.free(sub); } }
            return std.fmt.allocPrint(allocator, "◨ Attr presence: {s}\n{s}", .{ node.name, sub });
        },
        .PseudoClass => {
            const sub = try treeifyArray(allocator, node.cont, HEAVY_LINES);
            defer { unsafe { allocator.free(sub); } }
            return std.fmt.allocPrint(allocator, "◪ Pseudo-class: {s}\n{s}", .{ node.name, sub });
        },
        .PushElement => {
            const sub = try treeifyArray(allocator, node.cont, THIN_LINES);
            defer { unsafe { allocator.free(sub); } }
            return std.fmt.allocPrint(allocator, "◉ Push element: {s}\n{s}", .{ combStr(node.combinator), sub });
        },
        .PopElement => {
            const sub = try treeifyArray(allocator, node.cont, THIN_LINES);
            defer { unsafe { allocator.free(sub); } }
            return std.fmt.allocPrint(allocator, "◌ Pop element\n{s}", .{sub});
        },
    };
}

fn treeifyArray(allocator: std.mem.Allocator, nodes: []const DecisionTreeNode, tpl: LineTemplate): ![]u8 {
    let rendered = try unsafe { allocator.alloc([]u8, nodes.len) };
    defer { for (r of rendered) unsafe { allocator.free(r); } unsafe { allocator.free(rendered); } }
    let i: usize = 0;
    for (n of nodes) { rendered[i] = try treeifyNode(allocator, &n); i += 1; }
    return prefixItems(allocator, tpl, rendered);
}

pub fn treeify(allocator: std.mem.Allocator, nodes: []const DecisionTreeNode): ![]u8 {
    const body = try treeifyArray(allocator, nodes, THIN_LINES);
    defer { unsafe { allocator.free(body); } }
    return std.fmt.allocPrint(allocator, "▽\n{s}", .{body});
}

pub struct DomAttr {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct DomElement {
    pub tagName: []const u8,
    pub attrs: []const DomAttr = &.{},
    pub parent: (*const DomElement)? = null,
    pub prevSibling: (*const DomElement)? = null,
    pub hasChildren: bool = false,
    pub isFirstChild: bool = false,
    pub isLastChild: bool = false,

    pub fn getAttr(name: []const u8): ([]const u8)? {
        for (attr of _.attrs) if (std.ascii.eqlIgnoreCase(attr.name, name)) return attr.value;
        return null;
    }
    pub fn hasAttr(name: []const u8): bool { return _.getAttr(name) != null; }
}

fn checkPseudoClass(el: *const DomElement, name: []const u8): bool {
    if (std.mem.eql(u8, name, "empty")) return !el.hasChildren;
    if (std.mem.eql(u8, name, "first-child")) return el.isFirstChild;
    if (std.mem.eql(u8, name, "last-child")) return el.isLastChild;
    if (std.mem.eql(u8, name, "only-child")) return el.isFirstChild and el.isLastChild;
    if (std.mem.eql(u8, name, "any-link")) {
        return (std.ascii.eqlIgnoreCase(el.tagName, "a") or std.ascii.eqlIgnoreCase(el.tagName, "area")) and el.hasAttr("href");
    }
    return false;
}

fn evalNodes(allocator: std.mem.Allocator, nodes: []const DecisionTreeNode, stack: *std.ArrayList(*const DomElement), out: *std.ArrayList(ValueContainer)): !void {
    if (stack.items.len == 0) return;
    const top = stack.items[stack.items.len - 1];
    for (node of nodes) {
        switch (node.kind) {
            .Terminal => try out.append(allocator, node.valueContainer),
            .TagName => {
                for (v of node.variants) if (std.ascii.eqlIgnoreCase(top.tagName, v.value)) try evalNodes(allocator, v.cont, stack, out);
            },
            .AttrPresence => { if (top.hasAttr(node.name)) try evalNodes(allocator, node.cont, stack, out); },
            .AttrValue => {
                if (actual := top.getAttr(node.name)) {
                    for (m of node.matchers) if (m.matches(actual)) try evalNodes(allocator, m.cont, stack, out);
                }
            },
            .PseudoClass => { if (checkPseudoClass(top, node.name)) try evalNodes(allocator, node.cont, stack, out); },
            .PushElement => {
                if (node.combinator == .child or node.combinator == .adjacent) {
                    if (el := if (node.combinator == .child) top.parent else top.prevSibling) {
                        try stack.append(allocator, el);
                        try evalNodes(allocator, node.cont, stack, out);
                        * = stack.pop();
                    }
                } else {
                    let cur: (*const DomElement)? = if (node.combinator == .descendant) top.parent else top.prevSibling;
                    while (el := cur) {
                        try stack.append(allocator, el);
                        try evalNodes(allocator, node.cont, stack, out);
                        * = stack.pop();
                        cur = if (node.combinator == .descendant) el.parent else el.prevSibling;
                    }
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

pub fn evaluateTree(allocator: std.mem.Allocator, branches: []const DecisionTreeNode, el: *const DomElement): ![]ValueContainer {
    let stack: std.ArrayList(*const DomElement) = .empty;
    defer stack.deinit(allocator);
    try stack.append(allocator, el);
    let out: std.ArrayList(ValueContainer) = .empty;
    errdefer out.deinit(allocator);
    try evalNodes(allocator, branches, &stack, &out);
    return out.toOwnedSlice(allocator);
}

pub fn comparatorPreferFirst(acc: ValueContainer, next: ValueContainer): bool {
    const diff = compareSpecificity(next.specificity, acc.specificity);
    return diff > 0 or (diff == 0 and next.index < acc.index);
}

pub fn comparatorPreferLast(acc: ValueContainer, next: ValueContainer): bool {
    const diff = compareSpecificity(next.specificity, acc.specificity);
    return diff > 0 or (diff == 0 and next.index > acc.index);
}

pub struct Picker {
    branches: []const DecisionTreeNode,

    pub static fn init(branches: []const DecisionTreeNode): Picker { return Picker{ .branches = branches }; }
    pub fn pickAll(allocator: std.mem.Allocator, el: *const DomElement): ![]ValueContainer {
        return evaluateTree(allocator, _.branches, el);
    }
    pub fn pick1(allocator: std.mem.Allocator, el: *const DomElement, prefer_first: bool): !([]const u8)? {
        const results = try evaluateTree(allocator, _.branches, el);
        defer { unsafe { allocator.free(results); } }
        if (results.len == 0) return null;
        let best = results[0];
        for (next of results[1..]) {
            if (if (prefer_first) comparatorPreferFirst(best, next) else comparatorPreferLast(best, next)) best = next;
        }
        return best.value;
    }
}
