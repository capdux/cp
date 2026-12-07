// Decision tree builder (`DecisionTree`, `weave`, branching, grouping, and splicing).
// 1:1 port of `DecisionTree` and weaving algorithm from `selderee@0.12.0`.
const std = @import("std");
import {
    SeldereeError,
    CombinatorKind,
    ValueContainer,
    SelectorEntry,
    DecisionTreeOptions,
    DecisionTreeNodeKind,
    DecisionTreeNode,
    VariantNode,
    MatcherNode,
    freeNodes,
} from "./ast.cp";
import {
    SimpleSelectorKind,
    SimpleSelector,
    CompoundSelector,
    parse1,
    reduceSelectorVariants,
    normalizeAst,
    serializeAst,
} from "./selector_parser.cp";

struct AstTerminalPair {
    ast: CompoundSelector,
    terminal: DecisionTreeNode,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.ast.deinit(allocator);
        _.terminal.deinit(allocator);
    }
}

struct KeyCount {
    key: []u8,
    count: usize,
}

/// CSS selectors decision tree.
/// Weaves similar selectors together to minimize the number of checks required
/// to find all selectors matching an HTML element.
pub struct DecisionTree {
    allocator: std.mem.Allocator,
    pub branches: []DecisionTreeNode,

    /// Create a new `DecisionTree` from selector-value pairs and optional configuration.
    pub static fn init(
        allocator: std.mem.Allocator,
        input: []const SelectorEntry,
        options: DecisionTreeOptions,
    ): !DecisionTree {
        let pairs = try toAstTerminalPairs(allocator, input, options);
        errdefer {
            let i: usize = 0;
            while (i < pairs.items.len) {
                pairs.items[i].deinit(allocator);
                i += 1;
            }
            pairs.deinit(allocator);
        }

        const branches = try weave(allocator, &pairs);
        pairs.deinit(allocator);
        return DecisionTree{
            .allocator = allocator,
            .branches = branches,
        };
    }

    /// Release all memory owned by this decision tree.
    pub fn deinit(*_) {
        freeNodes(_.allocator, _.branches);
        _.branches = &.{};
    }
}

fn toAstTerminalPairs(
    allocator: std.mem.Allocator,
    entries: []const SelectorEntry,
    options: DecisionTreeOptions,
): !std.ArrayList(AstTerminalPair) {
    let results: std.ArrayList(AstTerminalPair) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < results.items.len) {
            results.items[i].deinit(allocator);
            i += 1;
        }
        results.deinit(allocator);
    }

    let i: usize = 0;
    while (i < entries.len) {
        const entry = entries[i];
        let ast = try parse1(allocator, entry.selector);
        errdefer ast.deinit(allocator);
        try reduceSelectorVariants(allocator, &ast);
        normalizeAst(&ast, options);

        const val_dup = try allocator.dupe(u8, entry.value);
        errdefer allocator.free(val_dup);

        try results.append(allocator, AstTerminalPair{
            .ast = ast,
            .terminal = DecisionTreeNode{
                .kind = DecisionTreeNodeKind.Terminal,
                .valueContainer = ValueContainer{
                    .index = i,
                    .specificity = ast.specificity,
                    .value = val_dup,
                },
                .owned_value = true,
            },
        });
        i += 1;
    }

    return results;
}

fn getSelectorKind(allocator: std.mem.Allocator, sel: *const SimpleSelector): ![]u8 {
    switch (sel.kind) {
        .Tag => return allocator.dupe(u8, "tag"),
        .AttrPresence => return std.fmt.allocPrint(allocator, "attrPresence {s}", .{sel.name}),
        .AttrValue => return std.fmt.allocPrint(allocator, "attrValue {s}", .{sel.name}),
        .PseudoClass => return std.fmt.allocPrint(allocator, "pc {s}", .{sel.name}),
        .Combinator => return std.fmt.allocPrint(allocator, "combinator {s}", .{sel.combinator.asStr()}),
        else => return allocator.dupe(u8, "unknown"),
    }
}

fn findTopKind(allocator: std.mem.Allocator, items: []const AstTerminalPair): ![]u8 {
    let counts: std.ArrayList(KeyCount) = .empty;
    defer {
        for (kc of counts.items) {
            allocator.free(kc.key);
        }
        counts.deinit(allocator);
    }

    for (item of items) {
        let seen: std.ArrayList([]u8) = .empty;
        defer {
            for (s of seen.items) allocator.free(s);
            seen.deinit(allocator);
        }

        for (sel of item.ast.list.items) {
            const k = try getSelectorKind(allocator, &sel);
            let dup = false;
            for (prev of seen.items) {
                if (std.mem.eql(u8, prev, k)) {
                    dup = true;
                    break;
                }
            }
            if (dup) {
                allocator.free(k);
            } else {
                try seen.append(allocator, k);
            }
        }

        for (k of seen.items) {
            let found = false;
            let ci: usize = 0;
            while (ci < counts.items.len) {
                if (std.mem.eql(u8, counts.items[ci].key, k)) {
                    counts.items[ci].count += 1;
                    found = true;
                    break;
                }
                ci += 1;
            }
            if (!found) {
                try counts.append(allocator, KeyCount{
                    .key = try allocator.dupe(u8, k),
                    .count = 1,
                });
            }
        }
    }

    let best: []const u8 = "";
    let best_count: usize = 0;
    for (kc of counts.items) {
        if (kc.count > best_count) {
            best_count = kc.count;
            best = kc.key;
        }
    }
    return allocator.dupe(u8, best);
}

fn weave(allocator: std.mem.Allocator, items: *std.ArrayList(AstTerminalPair)): ![]DecisionTreeNode {
    let branches: std.ArrayList(DecisionTreeNode) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < branches.items.len) {
            branches.items[i].deinit(allocator);
            i += 1;
        }
        branches.deinit(allocator);
    }

    while (items.items.len > 0) {
        const top_kind = try findTopKind(allocator, items.items);
        defer allocator.free(top_kind);

        let matches: std.ArrayList(AstTerminalPair) = .empty;
        let non_matches: std.ArrayList(AstTerminalPair) = .empty;
        let empty_list: std.ArrayList(AstTerminalPair) = .empty;

        for (item of items.items) {
            if (item.ast.list.items.len == 0) {
                try empty_list.append(allocator, item);
            } else {
                let is_match = false;
                for (sel of item.ast.list.items) {
                    const k = try getSelectorKind(allocator, &sel);
                    const eq = std.mem.eql(u8, k, top_kind);
                    allocator.free(k);
                    if (eq) {
                        is_match = true;
                        break;
                    }
                }
                if (is_match) {
                    try matches.append(allocator, item);
                } else {
                    try non_matches.append(allocator, item);
                }
            }
        }

        items.items.len = 0;
        for (nm of non_matches.items) {
            try items.append(allocator, nm);
        }
        non_matches.deinit(allocator);

        if (matches.items.len > 0) {
            const branch = try branchOfKind(allocator, top_kind, &matches);
            try branches.append(allocator, branch);
        }
        matches.deinit(allocator);

        if (empty_list.items.len > 0) {
            try terminateInto(allocator, &empty_list, &branches);
        }
        empty_list.deinit(allocator);
    }

    return branches.toOwnedSlice(allocator);
}

fn terminateInto(
    allocator: std.mem.Allocator,
    items: *std.ArrayList(AstTerminalPair),
    out: *std.ArrayList(DecisionTreeNode),
): !void {
    let i: usize = 0;
    while (i < items.items.len) {
        let pair = &items.items[i];
        pair.ast.deinit(allocator);
        if (pair.terminal.kind == DecisionTreeNodeKind.Terminal) {
            try out.append(allocator, pair.terminal);
        } else {
            // PopElement: hoist direct terminals up, keep remaining cont wrapped in PopElement.
            let rest: std.ArrayList(DecisionTreeNode) = .empty;
            for (child of pair.terminal.cont) {
                if (child.kind == DecisionTreeNodeKind.Terminal) {
                    try out.append(allocator, child);
                } else {
                    try rest.append(allocator, child);
                }
            }
            if (pair.terminal.cont.len > 0) {
                allocator.free(pair.terminal.cont);
            }
            if (rest.items.len > 0) {
                pair.terminal.cont = try rest.toOwnedSlice(allocator);
                try out.append(allocator, pair.terminal);
            } else {
                rest.deinit(allocator);
            }
        }
        i += 1;
    }
}

fn branchOfKind(
    allocator: std.mem.Allocator,
    kind: []const u8,
    items: *std.ArrayList(AstTerminalPair),
): !DecisionTreeNode {
    if (std.mem.eql(u8, kind, "tag")) {
        return tagNameBranch(allocator, items);
    }
    if (std.mem.startsWith(u8, kind, "attrValue ")) {
        return attrValueBranch(allocator, kind[10..], items);
    }
    if (std.mem.startsWith(u8, kind, "attrPresence ")) {
        return attrPresenceBranch(allocator, kind[13..], items);
    }
    if (std.mem.startsWith(u8, kind, "pc ")) {
        return pseudoClassBranch(allocator, kind[3..], items);
    }
    if (std.mem.eql(u8, kind, "combinator >")) {
        return combinatorBranch(allocator, CombinatorKind.Child, items);
    }
    if (std.mem.eql(u8, kind, "combinator +")) {
        return combinatorBranch(allocator, CombinatorKind.AdjacentSibling, items);
    }
    return SeldereeError.UnsupportedSelectorKind;
}

fn spliceMatchingTag(allocator: std.mem.Allocator, pair: *AstTerminalPair, tag_name: []const u8): bool {
    let found = false;
    let write_idx: usize = 0;
    let i: usize = 0;
    while (i < pair.ast.list.items.len) {
        let sel = pair.ast.list.items[i];
        if (sel.kind == SimpleSelectorKind.Tag and std.mem.eql(u8, sel.name, tag_name)) {
            sel.deinit(allocator);
            found = true;
        } else {
            pair.ast.list.items[write_idx] = sel;
            write_idx += 1;
        }
        i += 1;
    }
    pair.ast.list.items.len = write_idx;
    return found;
}

fn tagNameBranch(allocator: std.mem.Allocator, items: *std.ArrayList(AstTerminalPair)): !DecisionTreeNode {
    let variants: std.ArrayList(VariantNode) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < variants.items.len) {
            variants.items[i].deinit(allocator);
            i += 1;
        }
        variants.deinit(allocator);
    }

    while (items.items.len > 0) {
        // Find most frequent tag name among remaining items.
        let best_tag: []const u8 = "";
        let best_count: usize = 0;
        for (item of items.items) {
            for (sel of item.ast.list.items) {
                if (sel.kind == SimpleSelectorKind.Tag) {
                    let cnt: usize = 0;
                    for (other of items.items) {
                        for (osel of other.ast.list.items) {
                            if (osel.kind == SimpleSelectorKind.Tag and std.mem.eql(u8, osel.name, sel.name)) {
                                cnt += 1;
                                break;
                            }
                        }
                    }
                    if (cnt > best_count) {
                        best_count = cnt;
                        best_tag = sel.name;
                    }
                }
            }
        }
        if (best_count == 0) return SeldereeError.MissingSimpleSelector;
        const tag_dup = try allocator.dupe(u8, best_tag);
        errdefer allocator.free(tag_dup);

        let group: std.ArrayList(AstTerminalPair) = .empty;
        let rest: std.ArrayList(AstTerminalPair) = .empty;
        let i: usize = 0;
        while (i < items.items.len) {
            if (spliceMatchingTag(allocator, &items.items[i], tag_dup)) {
                try group.append(allocator, items.items[i]);
            } else {
                try rest.append(allocator, items.items[i]);
            }
            i += 1;
        }
        items.items.len = 0;
        for (r of rest.items) try items.append(allocator, r);
        rest.deinit(allocator);

        const cont = try weave(allocator, &group);
        group.deinit(allocator);
        try variants.append(allocator, VariantNode{
            .value = tag_dup,
            .cont = cont,
        });
    }

    return DecisionTreeNode{
        .kind = DecisionTreeNodeKind.TagName,
        .variants = try variants.toOwnedSlice(allocator),
    };
}

fn attrPresenceBranch(allocator: std.mem.Allocator, name: []const u8, items: *std.ArrayList(AstTerminalPair)): !DecisionTreeNode {
    let i: usize = 0;
    while (i < items.items.len) {
        let pair = &items.items[i];
        let write_idx: usize = 0;
        let j: usize = 0;
        while (j < pair.ast.list.items.len) {
            let sel = pair.ast.list.items[j];
            if (sel.kind == SimpleSelectorKind.AttrPresence and std.mem.eql(u8, sel.name, name)) {
                sel.deinit(allocator);
            } else {
                pair.ast.list.items[write_idx] = sel;
                write_idx += 1;
            }
            j += 1;
        }
        pair.ast.list.items.len = write_idx;
        i += 1;
    }

    const name_dup = try allocator.dupe(u8, name);
    errdefer allocator.free(name_dup);
    const cont = try weave(allocator, items);
    return DecisionTreeNode{
        .kind = DecisionTreeNodeKind.AttrPresence,
        .name = name_dup,
        .cont = cont,
        .owned_name = true,
    };
}

fn pseudoClassBranch(allocator: std.mem.Allocator, name: []const u8, items: *std.ArrayList(AstTerminalPair)): !DecisionTreeNode {
    if (!std.mem.eql(u8, name, "empty") and
        !std.mem.eql(u8, name, "only-child") and
        !std.mem.eql(u8, name, "first-child") and
        !std.mem.eql(u8, name, "last-child") and
        !std.mem.eql(u8, name, "any-link"))
    {
        return SeldereeError.UnsupportedPseudoClass;
    }

    let i: usize = 0;
    while (i < items.items.len) {
        let pair = &items.items[i];
        let write_idx: usize = 0;
        let j: usize = 0;
        while (j < pair.ast.list.items.len) {
            let sel = pair.ast.list.items[j];
            if (sel.kind == SimpleSelectorKind.PseudoClass and std.mem.eql(u8, sel.name, name)) {
                sel.deinit(allocator);
            } else {
                pair.ast.list.items[write_idx] = sel;
                write_idx += 1;
            }
            j += 1;
        }
        pair.ast.list.items.len = write_idx;
        i += 1;
    }

    const name_dup = try allocator.dupe(u8, name);
    errdefer allocator.free(name_dup);
    const cont = try weave(allocator, items);
    return DecisionTreeNode{
        .kind = DecisionTreeNodeKind.PseudoClass,
        .name = name_dup,
        .cont = cont,
        .owned_name = true,
    };
}

fn attrValueBranch(allocator: std.mem.Allocator, name: []const u8, items: *std.ArrayList(AstTerminalPair)): !DecisionTreeNode {
    let matchers: std.ArrayList(MatcherNode) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < matchers.items.len) {
            matchers.items[i].deinit(allocator);
            i += 1;
        }
        matchers.deinit(allocator);
    }

    while (items.items.len > 0) {
        let best_sel: SimpleSelector? = null;
        let best_count: usize = 0;

        for (item of items.items) {
            for (sel of item.ast.list.items) {
                if (sel.kind == SimpleSelectorKind.AttrValue and std.mem.eql(u8, sel.name, name)) {
                    let cnt: usize = 0;
                    for (other of items.items) {
                        for (osel of other.ast.list.items) {
                            if (osel.kind == SimpleSelectorKind.AttrValue and
                                std.mem.eql(u8, osel.name, name) and
                                osel.matcher == sel.matcher and
                                osel.modifier == sel.modifier and
                                std.mem.eql(u8, osel.value, sel.value))
                            {
                                cnt += 1;
                                break;
                            }
                        }
                    }
                    if (cnt > best_count) {
                        best_count = cnt;
                        best_sel = sel;
                    }
                }
            }
        }

        const chosen = best_sel orelse return SeldereeError.MissingSimpleSelector;
        const m_kind = chosen.matcher;
        const m_mod = chosen.modifier;
        const m_val = try allocator.dupe(u8, chosen.value);
        errdefer allocator.free(m_val);

        let group: std.ArrayList(AstTerminalPair) = .empty;
        let rest: std.ArrayList(AstTerminalPair) = .empty;
        let i: usize = 0;
        while (i < items.items.len) {
            let pair = &items.items[i];
            let matched = false;
            let write_idx: usize = 0;
            let j: usize = 0;
            while (j < pair.ast.list.items.len) {
                let sel = pair.ast.list.items[j];
                if (sel.kind == SimpleSelectorKind.AttrValue and
                    std.mem.eql(u8, sel.name, name) and
                    sel.matcher == m_kind and
                    sel.modifier == m_mod and
                    std.mem.eql(u8, sel.value, m_val))
                {
                    sel.deinit(allocator);
                    matched = true;
                } else {
                    pair.ast.list.items[write_idx] = sel;
                    write_idx += 1;
                }
                j += 1;
            }
            pair.ast.list.items.len = write_idx;
            if (matched) {
                try group.append(allocator, items.items[i]);
            } else {
                try rest.append(allocator, items.items[i]);
            }
            i += 1;
        }
        items.items.len = 0;
        for (r of rest.items) try items.append(allocator, r);
        rest.deinit(allocator);

        const cont = try weave(allocator, &group);
        group.deinit(allocator);
        try matchers.append(allocator, MatcherNode{
            .matcher = m_kind,
            .modifier = m_mod,
            .value = m_val,
            .cont = cont,
        });
    }

    const name_dup = try allocator.dupe(u8, name);
    errdefer allocator.free(name_dup);
    return DecisionTreeNode{
        .kind = DecisionTreeNodeKind.AttrValue,
        .name = name_dup,
        .matchers = try matchers.toOwnedSlice(allocator),
        .owned_name = true,
    };
}

fn combinatorBranch(
    allocator: std.mem.Allocator,
    comb: CombinatorKind,
    items: *std.ArrayList(AstTerminalPair),
): !DecisionTreeNode {
    let left_items: std.ArrayList(AstTerminalPair) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < left_items.items.len) {
            left_items.items[i].deinit(allocator);
            i += 1;
        }
        left_items.deinit(allocator);
    }

    while (items.items.len > 0) {
        // Pick the first combinator's serialized left AST as group key.
        let target_key: ([]u8)? = null;
        let sample_left: (*CompoundSelector)? = null;
        for (item of items.items) {
            for (sel of item.ast.list.items) {
                if (sel.kind == SimpleSelectorKind.Combinator and sel.combinator == comb) {
                    if (l := sel.left) {
                        target_key = try serializeAst(allocator, l);
                        sample_left = l;
                        break;
                    }
                }
            }
            if (target_key != null) break;
        }
        const key_str = target_key orelse return SeldereeError.MissingSimpleSelector;
        defer allocator.free(key_str);

        const left_ast_clone = try sample_left.?.clone(allocator);

        let group: std.ArrayList(AstTerminalPair) = .empty;
        let rest: std.ArrayList(AstTerminalPair) = .empty;
        let i: usize = 0;
        while (i < items.items.len) {
            let pair = &items.items[i];
            let matched = false;
            let write_idx: usize = 0;
            let j: usize = 0;
            while (j < pair.ast.list.items.len) {
                let sel = pair.ast.list.items[j];
                let eq = false;
                if (sel.kind == SimpleSelectorKind.Combinator and sel.combinator == comb) {
                    if (l := sel.left) {
                        const s = try serializeAst(allocator, l);
                        eq = std.mem.eql(u8, s, key_str);
                        allocator.free(s);
                    }
                }
                if (eq) {
                    sel.deinit(allocator);
                    matched = true;
                } else {
                    pair.ast.list.items[write_idx] = sel;
                    write_idx += 1;
                }
                j += 1;
            }
            pair.ast.list.items.len = write_idx;
            if (matched) {
                try group.append(allocator, items.items[i]);
            } else {
                try rest.append(allocator, items.items[i]);
            }
            i += 1;
        }
        items.items.len = 0;
        for (r of rest.items) try items.append(allocator, r);
        rest.deinit(allocator);

        const right_cont = try weave(allocator, &group);
        group.deinit(allocator);
        try left_items.append(allocator, AstTerminalPair{
            .ast = left_ast_clone,
            .terminal = DecisionTreeNode{
                .kind = DecisionTreeNodeKind.PopElement,
                .cont = right_cont,
            },
        });
    }

    const cont = try weave(allocator, &left_items);
    left_items.deinit(allocator);
    return DecisionTreeNode{
        .kind = DecisionTreeNodeKind.PushElement,
        .combinator = comb,
        .cont = cont,
    };
}
