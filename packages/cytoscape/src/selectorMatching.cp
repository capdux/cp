// Cytoscape Selector Matching Engine against GraphStore & Element
// Ported from cytoscape/src/selector/matching.mjs
const std = @import("std");
import {
    Selector, CompoundSelector, SimpleSelector, GroupFilter, DataFilter, DataOp,
    StateKind, Combinator, parseSelector,
} from "./selector.cp";
import { GraphStore, Element, ElementGroup, NO_ELEM } from "./element.cp";
import { StyleSheet, ComputedStyle } from "./styleSheet.cp";
import {
    Value, ValueTag, eqlIgnoreCase, startsWith, endsWith, startsWithIgnoreCase,
    endsWithIgnoreCase, containsIgnoreCase, compareValues,
} from "./util.cp";

pub fn matchesState(store: *const GraphStore, elem: *const Element, kind: StateKind): bool {
    switch (kind) {
        StateKind.Selected => return elem.selected,
        StateKind.Unselected => return !elem.selected,
        StateKind.Selectable => return elem.selectable,
        StateKind.Unselectable => return !elem.selectable,
        StateKind.Locked => return elem.locked,
        StateKind.Unlocked => return !elem.locked,
        StateKind.Grabbable => return elem.grabbable,
        StateKind.Ungrabbable => return !elem.grabbable,
        StateKind.Grabbed => return elem.grabbed,
        StateKind.Free => return !elem.grabbed,
        StateKind.Active => return elem.active,
        StateKind.Inactive => return !elem.active,
        StateKind.Visible => return elem.isVisible(),
        StateKind.Hidden => return elem.isHidden(),
        StateKind.Displayed => return elem.style.isDisplayed(),
        StateKind.Transparent => return elem.style.opacity <= 0.0,
        StateKind.Parent => return elem.isParent(),
        StateKind.Childless => return elem.isChildless(),
        StateKind.Child => return elem.isChild(),
        StateKind.Nonorphan => return elem.isChild(),
        StateKind.Orphan => return elem.isOrphan(),
        StateKind.Compound => return elem.isParent() || elem.isChild(),
        StateKind.Simple => return elem.isSimple(),
        StateKind.Loop => return elem.isLoop(),
        StateKind.Directed => return elem.isEdge() && !std.mem.eql(u8, elem.style.targetArrowShape, "none"),
        StateKind.Undirected => return elem.isEdge() && std.mem.eql(u8, elem.style.targetArrowShape, "none"),
        StateKind.Animated => return elem.animated,
        StateKind.Unanimated => return !elem.animated,
        StateKind.Inside => return !elem.removed,
        StateKind.Removed => return elem.removed,
        StateKind.Pannable => return elem.pannable,
        StateKind.Unpannable => return !elem.pannable,
        StateKind.Backgrounding => return false,
        StateKind.Nonbackgrounding => return true,
        StateKind.Touch => return false,
    }
}

fn getMetadataValue(store: *const GraphStore, elem: *const Element, field: []const u8): Value? {
    if (elem.isNode()) {
        if (eqlIgnoreCase(field, "degree")) return Value.makeInt(@as(i64, @intCast(store.nodeDegree(elem.index, true))));
        if (eqlIgnoreCase(field, "indegree")) return Value.makeInt(@as(i64, @intCast(store.nodeIndegree(elem.index, true))));
        if (eqlIgnoreCase(field, "outdegree")) return Value.makeInt(@as(i64, @intCast(store.nodeOutdegree(elem.index, true))));
    }
    return null;
}

pub fn matchesDataFilter(store: *const GraphStore, elem: *const Element, df: *const DataFilter): bool {
    const valOpt = if (df.isMetadata)
        getMetadataValue(store, elem, df.field)
    else
        elem.data.get(df.field);

    switch (df.op) {
        DataOp.Exists => return valOpt != null,
        DataOp.NotExists => return valOpt == null,
        DataOp.Truthy => {
            if (v := valOpt) return v.isTruthy();
            return false;
        },
        DataOp.Falsy => {
            if (v := valOpt) return !v.isTruthy();
            return true;
        },
        else => {},
    }

    const v = valOpt orelse return (df.op == DataOp.NotEq || df.op == DataOp.NotContains || df.op == DataOp.NotStartsWith || df.op == DataOp.NotEndsWith);

    switch (df.op) {
        DataOp.Eq => {
            if (df.caseInsensitive && v.tag == ValueTag.Str && df.value.tag == ValueTag.Str) {
                return eqlIgnoreCase(v.strVal, df.value.strVal);
            }
            return v.eql(df.value);
        },
        DataOp.NotEq => {
            if (df.caseInsensitive && v.tag == ValueTag.Str && df.value.tag == ValueTag.Str) {
                return !eqlIgnoreCase(v.strVal, df.value.strVal);
            }
            return !v.eql(df.value);
        },
        DataOp.Gt => return compareValues(v, df.value) > 0,
        DataOp.Gte => return compareValues(v, df.value) >= 0,
        DataOp.Lt => return compareValues(v, df.value) < 0,
        DataOp.Lte => return compareValues(v, df.value) <= 0,
        DataOp.Contains => {
            const hay = v.asStr() orelse return false;
            const needle = df.value.asStr() orelse return false;
            if (df.caseInsensitive) return containsIgnoreCase(hay, needle);
            return std.mem.indexOf(u8, hay, needle) != null;
        },
        DataOp.NotContains => {
            const hay = v.asStr() orelse return true;
            const needle = df.value.asStr() orelse return true;
            if (df.caseInsensitive) return !containsIgnoreCase(hay, needle);
            return std.mem.indexOf(u8, hay, needle) == null;
        },
        DataOp.StartsWith => {
            const hay = v.asStr() orelse return false;
            const needle = df.value.asStr() orelse return false;
            if (df.caseInsensitive) return startsWithIgnoreCase(hay, needle);
            return startsWith(hay, needle);
        },
        DataOp.NotStartsWith => {
            const hay = v.asStr() orelse return true;
            const needle = df.value.asStr() orelse return true;
            if (df.caseInsensitive) return !startsWithIgnoreCase(hay, needle);
            return !startsWith(hay, needle);
        },
        DataOp.EndsWith => {
            const hay = v.asStr() orelse return false;
            const needle = df.value.asStr() orelse return false;
            if (df.caseInsensitive) return endsWithIgnoreCase(hay, needle);
            return endsWith(hay, needle);
        },
        DataOp.NotEndsWith => {
            const hay = v.asStr() orelse return true;
            const needle = df.value.asStr() orelse return true;
            if (df.caseInsensitive) return !endsWithIgnoreCase(hay, needle);
            return !endsWith(hay, needle);
        },
        else => return false,
    }
}

pub fn matchesSimpleSelector(store: *const GraphStore, elem: *const Element, seg: *const SimpleSelector): bool {
    switch (seg.group) {
        GroupFilter.Node => { if (!elem.isNode()) return false; },
        GroupFilter.Edge => { if (!elem.isEdge()) return false; },
        GroupFilter.Any => {},
    }

    for (idf of seg.ids.items) {
        const eq = std.mem.eql(u8, elem.id, idf.id);
        if (idf.negated) {
            if (eq) return false;
        } else {
            if (!eq) return false;
        }
    }

    for (clf of seg.classes.items) {
        const has = elem.hasClass(clf.name);
        if (clf.negated) {
            if (has) return false;
        } else {
            if (!has) return false;
        }
    }

    for (stf of seg.states.items) {
        const ok = matchesState(store, elem, stf.kind);
        if (stf.negated) {
            if (ok) return false;
        } else {
            if (!ok) return false;
        }
    }

    for (df of seg.dataFilters.items) {
        if (!matchesDataFilter(store, elem, &df)) return false;
    }

    return true;
}

/// Recursive ancestor matcher for segments to the left of `segIdx` in a compound selector.
fn matchLeftChain(store: *const GraphStore, elemIdx: usize, comp: *const CompoundSelector, segIdx: usize): bool {
    if (segIdx == 0) return true;
    const comb = comp.combinators.items[segIdx - 1];
    const parentSeg = &comp.segments.items[segIdx - 1];
    const elem = &store.elements.items[elemIdx];
    if (!elem.isNode()) return false;

    if (comb == Combinator.Child) {
        const pIdx = elem.parentIdx;
        if (pIdx == NO_ELEM || store.elements.items[pIdx].removed) return false;
        if (!matchesSimpleSelector(store, &store.elements.items[pIdx], parentSeg)) return false;
        return matchLeftChain(store, pIdx, comp, segIdx - 1);
    } else {
        // Descendant: any ancestor matches
        let cur = elem.parentIdx;
        let guard: usize = 0;
        while (cur != NO_ELEM && guard < store.elements.items.len) {
            if (!store.elements.items[cur].removed && matchesSimpleSelector(store, &store.elements.items[cur], parentSeg)) {
                if (matchLeftChain(store, cur, comp, segIdx - 1)) return true;
            }
            cur = store.elements.items[cur].parentIdx;
            guard += 1;
        }
        return false;
    }
}

/// Recursive descendant matcher for segments to the right of `segIdx` (used when `$` marks an ancestor as subject).
fn matchRightChain(store: *const GraphStore, elemIdx: usize, comp: *const CompoundSelector, segIdx: usize): bool {
    if (segIdx + 1 >= comp.segments.items.len) return true;
    const comb = comp.combinators.items[segIdx];
    const childSeg = &comp.segments.items[segIdx + 1];
    const elem = &store.elements.items[elemIdx];
    if (!elem.isNode()) return false;

    if (comb == Combinator.Child) {
        for (cIdx of elem.children.items) {
            if (!store.elements.items[cIdx].removed && matchesSimpleSelector(store, &store.elements.items[cIdx], childSeg)) {
                if (matchRightChain(store, cIdx, comp, segIdx + 1)) return true;
            }
        }
        return false;
    } else {
        // Descendant: BFS/DFS over children
        for (cIdx of elem.children.items) {
            if (store.elements.items[cIdx].removed) continue;
            if (matchesSimpleSelector(store, &store.elements.items[cIdx], childSeg)) {
                if (matchRightChain(store, cIdx, comp, segIdx + 1)) return true;
            }
            if (matchRightChainDescendant(store, cIdx, comp, segIdx)) return true;
        }
        return false;
    }
}

fn matchRightChainDescendant(store: *const GraphStore, nodeIdx: usize, comp: *const CompoundSelector, segIdx: usize): bool {
    const childSeg = &comp.segments.items[segIdx + 1];
    for (cIdx of store.elements.items[nodeIdx].children.items) {
        if (store.elements.items[cIdx].removed) continue;
        if (matchesSimpleSelector(store, &store.elements.items[cIdx], childSeg)) {
            if (matchRightChain(store, cIdx, comp, segIdx + 1)) return true;
        }
        if (matchRightChainDescendant(store, cIdx, comp, segIdx)) return true;
    }
    return false;
}

pub fn matchesCompoundSelector(store: *const GraphStore, elemIdx: usize, comp: *const CompoundSelector): bool {
    if (comp.segments.items.len == 0) return false;
    const subj = comp.subjectIndex;
    const elem = &store.elements.items[elemIdx];
    if (!matchesSimpleSelector(store, elem, &comp.segments.items[subj])) return false;
    if (!matchLeftChain(store, elemIdx, comp, subj)) return false;
    if (!matchRightChain(store, elemIdx, comp, subj)) return false;
    return true;
}

pub fn matchesSelector(store: *const GraphStore, elemIdx: usize, sel: *const Selector): bool {
    if (sel.isInvalid) return false;
    if (sel.isUniversal) return true;
    for (comp of sel.compounds.items) {
        if (matchesCompoundSelector(store, elemIdx, &comp)) return true;
    }
    return false;
}

pub fn matchesSelectorString(allocator: std.mem.Allocator, store: *const GraphStore, elemIdx: usize, selectorStr: []const u8): !bool {
    let sel = try parseSelector(allocator, selectorStr);
    defer sel.deinit(allocator);
    return matchesSelector(store, elemIdx, &sel);
}

struct MatchedRule {
    ruleIdx: usize,
    spec: u32,
    order: usize,
}

/// Apply all matching stylesheet rules (in specificity + declaration order) and bypass styles to an element.
pub fn applyStyleSheetToElement(allocator: std.mem.Allocator, store: *GraphStore, sheet: *const StyleSheet, elemIdx: usize): !void {
    if (elemIdx >= store.elements.items.len) return;
    const isEdge = store.elements.items[elemIdx].isEdge();

    // Collect matching rules and sort by (specificity, order)
    let matched = std.ArrayListUnmanaged(MatchedRule).empty;
    defer matched.deinit(allocator);

    let rIdx: usize = 0;
    while (rIdx < sheet.rules.items.len) {
        if (matchesSelector(store, elemIdx, &sheet.rules.items[rIdx].selector)) {
            try matched.append(allocator, MatchedRule{
                ruleIdx: rIdx,
                spec: sheet.rules.items[rIdx].specificity(),
                order: sheet.rules.items[rIdx].order,
            });
        }
        rIdx += 1;
    }

    // Stable insertion sort by (spec, order)
    let i: usize = 1;
    while (i < matched.items.len) {
        const cur = matched.items[i];
        let j = i;
        while (j > 0 && (matched.items[j - 1].spec > cur.spec || (matched.items[j - 1].spec == cur.spec && matched.items[j - 1].order > cur.order))) {
            matched.items[j] = matched.items[j - 1];
            j -= 1;
        }
        matched.items[j] = cur;
        i += 1;
    }

    let computed = if (isEdge) ComputedStyle.defaultEdge() else ComputedStyle.defaultNode();
    errdefer computed.deinit(allocator);

    const elem = &store.elements.items[elemIdx];
    for (m of matched.items) {
        const rule = &sheet.rules.items[m.ruleIdx];
        for (decl of rule.declarations.items) {
            try computed.applyDecl(allocator, decl, elem.data, isEdge);
        }
    }
    // Apply per-element bypasses last (highest priority)
    for (bdecl of elem.bypassStyle.items) {
        try computed.applyDecl(allocator, bdecl, elem.data, isEdge);
    }

    store.elements.items[elemIdx].style.deinit(allocator);
    store.elements.items[elemIdx].style = computed;
    if (!isEdge) {
        store.elements.items[elemIdx].width = store.elements.items[elemIdx].style.width;
        store.elements.items[elemIdx].height = store.elements.items[elemIdx].style.height;
    }
}

/// Recompute styles for all active elements in the store.
pub fn updateAllStyles(allocator: std.mem.Allocator, store: *GraphStore, sheet: *const StyleSheet): !void {
    let i: usize = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed) {
            try applyStyleSheetToElement(allocator, store, sheet, i);
        }
        i += 1;
    }
}
