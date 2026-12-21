// Source: npm/cheerio-select@2.1.0 (https://github.com/cheeriojs/cheerio-select, BSD-2-Clause) | Upstream LOC: 305 -> CP LOC: 362 (118.7%)

import { trim, strEq, eqIgnoreCase, isSpace } from "cap:ascii";
import { CssElement, matchesCompoundSelector } from "../../css-select/src/index.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const NO_LIMIT: usize = std.math.maxInt(usize);

pub fn isFilterName(name: string): bool {
    return eqIgnoreCase(name, "first") || eqIgnoreCase(name, "last") ||
        eqIgnoreCase(name, "eq") || eqIgnoreCase(name, "gt") ||
        eqIgnoreCase(name, "nth") || eqIgnoreCase(name, "lt") ||
        eqIgnoreCase(name, "even") || eqIgnoreCase(name, "odd");
}

fn findMatchingParen(s: string, open_idx: usize): usize {
    let depth: usize = 0;
    let i = open_idx;
    while (i < s.len) {
        if (s[i] == '(') { depth += 1; }
        else if (s[i] == ')') {
            if (depth <= 1) { return i; }
            depth -= 1;
        }
        i += 1;
    }
    return s.len;
}

pub fn hasPositionalFilter(selector: string): bool {
    let i: usize = 0;
    while (i < selector.len) {
        if (selector[i] == ':') {
            let end = i + 1;
            while (end < selector.len && selector[end] != '(' && selector[end] != ':' && !isSpace(selector[end]) && selector[end] != ',' && selector[end] != '>' && selector[end] != '+' && selector[end] != '~') {
                end += 1;
            }
            const pname = selector[(i + 1)..end];
            if (isFilterName(pname)) { return true; }
            if (eqIgnoreCase(pname, "not") && end < selector.len && selector[end] == '(') {
                if (hasPositionalFilter(selector[(end + 1)..findMatchingParen(selector, end)])) { return true; }
            }
            i = end;
            continue;
        }
        i += 1;
    }
    return false;
}

fn parseIntArg(data: string): i64? {
    const t = trim(data);
    if (t.len == 0) { return null; }
    return std.fmt.parseInt(i64, t, 10) catch null;
}

pub fn getLimit(filter_name: string, data: string, part_limit: usize): usize {
    if (eqIgnoreCase(filter_name, "first")) { return 1; }
    if (eqIgnoreCase(filter_name, "last") || eqIgnoreCase(filter_name, "not")) { return NO_LIMIT; }
    const num_opt = parseIntArg(data);
    if (eqIgnoreCase(filter_name, "nth") || eqIgnoreCase(filter_name, "eq")) {
        const num = num_opt orelse return 0;
        return if (num >= 0) @as(usize, @intCast(num)) + 1 else NO_LIMIT;
    }
    if (eqIgnoreCase(filter_name, "lt")) {
        const num = num_opt orelse return 0;
        if (num < 0) { return NO_LIMIT; }
        const u: usize = @intCast(num);
        return if (u < part_limit) u else part_limit;
    }
    if (eqIgnoreCase(filter_name, "gt")) { return if (num_opt != null) NO_LIMIT else 0; }
    if (eqIgnoreCase(filter_name, "odd")) { return if (part_limit > NO_LIMIT / 2) NO_LIMIT else part_limit * 2; }
    if (eqIgnoreCase(filter_name, "even")) {
        if (part_limit == 0) { return 0; }
        return if (part_limit > NO_LIMIT / 2) NO_LIMIT else part_limit * 2 - 1;
    }
    return NO_LIMIT;
}

pub struct DomNode {
    pub parent: usize? = null,
    pub children: []const usize = &.{},
    pub is_tag: bool = true,
    pub el: CssElement,
    pub text: string = "",
}

pub fn getDocumentRoot(nodes: []const DomNode, node_idx: usize): usize {
    let cur = node_idx;
    while (cur < nodes.len && nodes[cur].parent != null) { cur = nodes[cur].parent.?; }
    return cur;
}

pub struct GroupedSelectors {
    pub plain: std.ArrayListUnmanaged(string),
    pub filtered: std.ArrayListUnmanaged(string),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.plain.deinit(alloc);
        _.filtered.deinit(alloc);
    }
}

pub fn groupSelectors(alloc: std.mem.Allocator, selector_list: string): !GroupedSelectors {
    let plain = ManagedVec<string>.init(alloc);
    let filtered = ManagedVec<string>.init(alloc);
    let start: usize = 0;
    let depth: usize = 0;
    let i: usize = 0;
    while (i <= selector_list.len) {
        if (i < selector_list.len) {
            if (selector_list[i] == '(' || selector_list[i] == '[') { depth += 1; }
            else if ((selector_list[i] == ')' || selector_list[i] == ']') && depth > 0) { depth -= 1; }
        }
        if (i == selector_list.len || (selector_list[i] == ',' && depth == 0)) {
            const part = trim(selector_list[start..i]);
            if (part.len > 0) {
                if (hasPositionalFilter(part)) { try filtered.push(part); }
                else { try plain.push(part); }
            }
            start = i + 1;
        }
        i += 1;
    }
    return GroupedSelectors{ plain: plain, filtered: filtered };
}

fn collectSubtreeTags(alloc: std.mem.Allocator, nodes: []const DomNode, root_idx: usize, out: *std.ArrayListUnmanaged(usize)): !void {
    if (root_idx >= nodes.len) { return; }
    if (nodes[root_idx].is_tag) { try out.append(alloc, root_idx); }
    for (ci of 0..nodes[root_idx].children.len) {
        try collectSubtreeTags(alloc, nodes, nodes[root_idx].children[ci], out);
    }
}

fn prevElementSibling(nodes: []const DomNode, node_idx: usize): usize? {
    const p = nodes[node_idx].parent orelse return null;
    let prev: usize? = null;
    for (i of 0..nodes[p].children.len) {
        if (nodes[p].children[i] == node_idx) { return prev; }
        if (nodes[nodes[p].children[i]].is_tag) { prev = nodes[p].children[i]; }
    }
    return null;
}

fn matchesSingleStep(nodes: []const DomNode, node_idx: usize, compound: string): bool {
    const c = trim(compound);
    if (c.len == 0 || strEq(c, "*")) { return nodes[node_idx].is_tag; }
    return nodes[node_idx].is_tag && matchesCompoundSelector(c, nodes[node_idx].el);
}

enum Combinator { None, Descendant, Child, Adjacent, Sibling }
struct SelectorStep { comb: Combinator, compound: string }

fn parseSteps(alloc: std.mem.Allocator, sel: string): !std.ArrayListUnmanaged(SelectorStep) {
    let steps: std.ArrayListUnmanaged(SelectorStep) = .empty;
    let i: usize = 0;
    let next_comb = Combinator.None;
    while (i < sel.len) {
        while (i < sel.len && isSpace(sel[i])) { i += 1; }
        if (i >= sel.len) { break; }
        if (sel[i] == '>') { next_comb = Combinator.Child; i += 1; continue; }
        if (sel[i] == '+') { next_comb = Combinator.Adjacent; i += 1; continue; }
        if (sel[i] == '~') { next_comb = Combinator.Sibling; i += 1; continue; }
        const start = i;
        let depth: usize = 0;
        while (i < sel.len) {
            if (sel[i] == '(' || sel[i] == '[') { depth += 1; }
            else if ((sel[i] == ')' || sel[i] == ']') && depth > 0) { depth -= 1; }
            else if (depth == 0 && (isSpace(sel[i]) || sel[i] == '>' || sel[i] == '+' || sel[i] == '~')) { break; }
            i += 1;
        }
        try steps.append(alloc, SelectorStep{ comb: next_comb, compound: sel[start..i] });
        next_comb = Combinator.Descendant;
    }
    return steps;
}

fn matchesStepChain(nodes: []const DomNode, node_idx: usize, steps: []const SelectorStep, step_idx: usize): bool {
    if (!matchesSingleStep(nodes, node_idx, steps[step_idx].compound)) { return false; }
    if (step_idx == 0) { return true; }
    const comb = steps[step_idx].comb;
    if (comb == Combinator.Child) {
        const p = nodes[node_idx].parent orelse return false;
        return matchesStepChain(nodes, p, steps, step_idx - 1);
    }
    if (comb == Combinator.Descendant) {
        let cur = nodes[node_idx].parent;
        while (cur != null) {
            if (matchesStepChain(nodes, cur.?, steps, step_idx - 1)) { return true; }
            cur = nodes[cur.?].parent;
        }
        return false;
    }
    if (comb == Combinator.Adjacent) {
        const prev = prevElementSibling(nodes, node_idx) orelse return false;
        return matchesStepChain(nodes, prev, steps, step_idx - 1);
    }
    if (comb == Combinator.Sibling) {
        let prev = prevElementSibling(nodes, node_idx);
        while (prev != null) {
            if (matchesStepChain(nodes, prev.?, steps, step_idx - 1)) { return true; }
            prev = prevElementSibling(nodes, prev.?);
        }
        return false;
    }
    return false;
}

pub fn filterByPosition(alloc: std.mem.Allocator, filter_name: string, data: string, nodes: []const DomNode, elems: []const usize): ![]usize {
    let out: std.ArrayListUnmanaged(usize) = .empty;
    if (eqIgnoreCase(filter_name, "first")) {
        if (elems.len > 0) { try out.append(alloc, elems[0]); }
    } else if (eqIgnoreCase(filter_name, "last")) {
        if (elems.len > 0) { try out.append(alloc, elems[elems.len - 1]); }
    } else if (eqIgnoreCase(filter_name, "eq") || eqIgnoreCase(filter_name, "nth")) {
        if (num := parseIntArg(data)) {
            const resolved: i64 = if (num < 0) @as(i64, @intCast(elems.len)) + num else num;
            if (resolved >= 0 && resolved < @as(i64, @intCast(elems.len))) {
                const idx_u: usize = @intCast(resolved);
                try out.append(alloc, elems[idx_u]);
            }
        }
    } else if (eqIgnoreCase(filter_name, "lt")) {
        if (num := parseIntArg(data)) {
            const end_i: i64 = if (num < 0) @as(i64, @intCast(elems.len)) + num else num;
            const bound: usize = if (end_i <= 0) 0 else @min(@as(usize, @intCast(end_i)), elems.len);
            for (i of 0..bound) { try out.append(alloc, elems[i]); }
        }
    } else if (eqIgnoreCase(filter_name, "gt")) {
        if (num := parseIntArg(data)) {
            const start_i: i64 = if (num < 0) @as(i64, @intCast(elems.len)) + num + 1 else num + 1;
            const start_u: usize = if (start_i <= 0) 0 else @min(@as(usize, @intCast(start_i)), elems.len);
            let i: usize = start_u;
            while (i < elems.len) { try out.append(alloc, elems[i]); i += 1; }
        }
    } else if (eqIgnoreCase(filter_name, "even")) {
        for (i of 0..elems.len) { if (@rem(i, 2) == 0) { try out.append(alloc, elems[i]); } }
    } else if (eqIgnoreCase(filter_name, "odd")) {
        for (i of 0..elems.len) { if (@rem(i, 2) == 1) { try out.append(alloc, elems[i]); } }
    } else if (eqIgnoreCase(filter_name, "not")) {
        const excluded = try filter(alloc, data, nodes, elems);
        defer { unsafe { alloc.free(excluded); } }
        for (i of 0..elems.len) {
            let found = false;
            for (j of 0..excluded.len) { if (excluded[j] == elems[i]) { found = true; break; } }
            if (!found) { try out.append(alloc, elems[i]); }
        }
    }
    return out.toOwnedSlice(alloc);
}

fn evalSingleSelector(alloc: std.mem.Allocator, selector: string, nodes: []const DomNode, candidates: []const usize, limit: usize): ![]usize {
    let colon_pos: usize? = null;
    let fname: string = "";
    let fdata: string = "";
    let fend: usize = 0;
    let i: usize = 0;
    while (i < selector.len) {
        if (selector[i] == ':') {
            let e = i + 1;
            while (e < selector.len && selector[e] != '(' && selector[e] != ':' && !isSpace(selector[e])) { e += 1; }
            const pname = selector[(i + 1)..e];
            if (isFilterName(pname) || (eqIgnoreCase(pname, "not") && e < selector.len && selector[e] == '(')) {
                colon_pos = i;
                fname = pname;
                if (e < selector.len && selector[e] == '(') {
                    const cp = findMatchingParen(selector, e);
                    fdata = selector[(e + 1)..cp];
                    fend = if (cp < selector.len) cp + 1 else selector.len;
                } else { fdata = ""; fend = e; }
                break;
            }
        }
        i += 1;
    }
    if (colon_pos == null) {
        let steps = try parseSteps(alloc, selector);
        defer steps.deinit(alloc);
        let out: std.ArrayListUnmanaged(usize) = .empty;
        if (steps.items.len == 0) { return out.toOwnedSlice(alloc); }
        for (ci of 0..candidates.len) {
            if (out.items.len >= limit) { break; }
            if (matchesStepChain(nodes, candidates[ci], steps.items, steps.items.len - 1)) {
                try out.append(alloc, candidates[ci]);
            }
        }
        return out.toOwnedSlice(alloc);
    }
    const prefix = trim(selector[0..colon_pos.?]);
    const eff_limit = getLimit(fname, fdata, if (fend >= selector.len) limit else NO_LIMIT);
    if (eff_limit == 0) { return unsafe { alloc.alloc(usize, 0) }; }
    const base_elems = if (prefix.len == 0) try unsafe { alloc.dupe(usize, candidates) } else try evalSingleSelector(alloc, prefix, nodes, candidates, eff_limit);
    defer { unsafe { alloc.free(base_elems); } }
    const filtered = try filterByPosition(alloc, fname, fdata, nodes, base_elems);
    if (fend >= selector.len || filtered.len == 0) {
        if (filtered.len > limit) {
            const trimmed = try unsafe { alloc.dupe(usize, filtered[0..limit]) };
            unsafe { alloc.free(filtered); }
            return trimmed;
        }
        return filtered;
    }
    defer { unsafe { alloc.free(filtered); } }
    return evalSingleSelector(alloc, trim(selector[fend..selector.len]), nodes, filtered, limit);
}

fn appendUnique(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(usize), val: usize): !void {
    for (i of 0..list.*.items.len) { if (list.*.items[i] == val) { return; } }
    try list.*.append(alloc, val);
}

fn filterWithLimit(alloc: std.mem.Allocator, selector: string, nodes: []const DomNode, elements: []const usize, limit: usize): ![]usize {
    let grouped = try groupSelectors(alloc, selector);
    defer grouped.deinit(alloc);
    let out: std.ArrayListUnmanaged(usize) = .empty;
    for (pi of 0..grouped.plain.items.len) {
        const res = try evalSingleSelector(alloc, grouped.plain.items[pi], nodes, elements, limit);
        defer { unsafe { alloc.free(res); } }
        for (ri of 0..res.len) { try appendUnique(alloc, &out, res[ri]); }
    }
    for (fi of 0..grouped.filtered.items.len) {
        const res = try evalSingleSelector(alloc, grouped.filtered.items[fi], nodes, elements, limit);
        defer { unsafe { alloc.free(res); } }
        for (ri of 0..res.len) { try appendUnique(alloc, &out, res[ri]); }
    }
    for (a of 0..out.items.len) {
        let b: usize = @intCast(a + 1);
        while (b < out.items.len) {
            if (out.items[b] < out.items[a]) {
                const tmp = out.items[a];
                out.items[a] = out.items[b];
                out.items[b] = tmp;
            }
            b += 1;
        }
    }
    if (out.items.len > limit) { out.items.len = limit; }
    return out.toOwnedSlice(alloc);
}

pub fn selectElements(alloc: std.mem.Allocator, selector: string, nodes: []const DomNode, root_idx: usize, limit: usize): ![]usize {
    let all_tags: std.ArrayListUnmanaged(usize) = .empty;
    defer all_tags.deinit(alloc);
    try collectSubtreeTags(alloc, nodes, root_idx, &all_tags);
    return filterWithLimit(alloc, selector, nodes, all_tags.items, limit);
}

pub fn filter(alloc: std.mem.Allocator, selector: string, nodes: []const DomNode, elements: []const usize): ![]usize {
    return filterWithLimit(alloc, selector, nodes, elements, NO_LIMIT);
}

pub fn some(alloc: std.mem.Allocator, elements: []const usize, selector: string, nodes: []const DomNode): !bool {
    const res = try filterWithLimit(alloc, selector, nodes, elements, 1);
    defer { unsafe { alloc.free(res); } }
    return res.len > 0;
}

pub fn is(alloc: std.mem.Allocator, elem_idx: usize, selector: string, nodes: []const DomNode): !bool {
    const single: [1]usize = [elem_idx];
    return some(alloc, &single, selector, nodes);
}
