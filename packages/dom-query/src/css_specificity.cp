// CSS Selector specificity computation, CSS string serialization (ToCss), and extended pseudo-class helpers.
// Mirrors crates.io/dom_query css.rs & selectors specificity/formatting.
const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    Combinator,
    AttrOperator,
    PseudoKind,
    SimpleSelectorKind,
    NthExpr,
    SimpleSelector,
    CompoundSelector,
    ComplexSelector,
    SelectorList,
} from "./selector_parser.cp";
import { NodeId } from "./node_data.cp";
import { Tree } from "./tree.cp";
import { parentElementOf } from "./traversal.cp";

/// CSS Selector specificity tuple `(ids, classes/attrs/pseudos, types)`.
pub struct Specificity {
    ids: u32,
    classes: u32,
    types: u32,

    pub static fn zero(): Specificity {
        return Specificity { ids: 0, classes: 0, types: 0 };
    }

    pub fn add(other: Specificity): Specificity {
        return Specificity {
            ids: _.ids + other.ids,
            classes: _.classes + other.classes,
            types: _.types + other.types,
        };
    }

    pub fn order(other: Specificity): std.math.Order {
        if (_.ids != other.ids) return if (_.ids < other.ids) .lt else .gt;
        if (_.classes != other.classes) return if (_.classes < other.classes) .lt else .gt;
        if (_.types != other.types) return if (_.types < other.types) .lt else .gt;
        return .eq;
    }

    pub fn eql(other: Specificity): bool {
        return _.ids == other.ids && _.classes == other.classes && _.types == other.types;
    }

    pub fn toScore(): u64 {
        return (@as(u64, _.ids) << 32) | (@as(u64, _.classes) << 16) | @as(u64, _.types);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "({d},{d},{d})", .{ _.ids, _.classes, _.types });
    }
}

/// Compute specificity of a single `SimpleSelector` (including `:not(...)`, `:is(...)`, `:where(...)`).
pub fn simpleSpecificity(s: *const SimpleSelector): Specificity {
    switch (s.kind) {
        SimpleSelectorKind.Universal => return Specificity.zero(),
        SimpleSelectorKind.Tag => return Specificity { ids: 0, classes: 0, types: 1 },
        SimpleSelectorKind.Id => return Specificity { ids: 1, classes: 0, types: 0 },
        SimpleSelectorKind.Class, SimpleSelectorKind.Attr => return Specificity { ids: 0, classes: 1, types: 0 },
        SimpleSelectorKind.Pseudo => {
            if (s.pseudo_kind == PseudoKind.Where) return Specificity.zero();
            if (s.pseudo_kind == PseudoKind.Not || s.pseudo_kind == PseudoKind.Is || s.pseudo_kind == PseudoKind.Has) {
                if (sub := s.sub_selector) return maxListSpecificity(sub);
                return Specificity.zero();
            }
            return Specificity { ids: 0, classes: 1, types: 0 };
        },
    }
}

/// Compute total specificity of a `CompoundSelector`.
pub fn compoundSpecificity(comp: *const CompoundSelector): Specificity {
    let total = Specificity.zero();
    let i: usize = 0;
    while (i < comp.simples.items.len) {
        total = total.add(simpleSpecificity(&comp.simples.items[i]));
        i += 1;
    }
    return total;
}

/// Compute total specificity of a `ComplexSelector`.
pub fn complexSpecificity(complex: *const ComplexSelector): Specificity {
    let total = Specificity.zero();
    let i: usize = 0;
    while (i < complex.segments.items.len) {
        total = total.add(compoundSpecificity(&complex.segments.items[i].compound));
        i += 1;
    }
    return total;
}

/// Compute the maximum specificity across all selectors in a `SelectorList`.
pub fn maxListSpecificity(list: *const SelectorList): Specificity {
    let best = Specificity.zero();
    let i: usize = 0;
    while (i < list.selectors.items.len) {
        const sp = complexSpecificity(&list.selectors.items[i]);
        if (sp.order(best) == .gt) best = sp;
        i += 1;
    }
    return best;
}

/// Serialize a `SelectorList` back into canonical CSS selector syntax (`ToCss`).
pub fn selectorListToCss(alloc: std.mem.Allocator, list: *const SelectorList): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try writeSelectorListCss(alloc, list, &out);
    return try out.toOwnedSlice();
}

fn writeSelectorListCss(alloc: std.mem.Allocator, list: *const SelectorList, out: *OwnedBytes): !void {
    let i: usize = 0;
    while (i < list.selectors.items.len) {
        if (i > 0) try out.appendSlice(", ");
        try writeComplexCss(alloc, &list.selectors.items[i], out);
        i += 1;
    }
}

fn writeComplexCss(alloc: std.mem.Allocator, complex: *const ComplexSelector, out: *OwnedBytes): !void {
    let i: usize = 0;
    while (i < complex.segments.items.len) {
        const seg = &complex.segments.items[i];
        if (comb := seg.combinator) {
            switch (comb) {
                Combinator.Descendant => try out.appendByte(' '),
                Combinator.Child => try out.appendSlice(" > "),
                Combinator.NextSibling => try out.appendSlice(" + "),
                Combinator.SubsequentSibling => try out.appendSlice(" ~ "),
            }
        }
        try writeCompoundCss(alloc, &seg.compound, out);
        i += 1;
    }
}

fn writeCompoundCss(alloc: std.mem.Allocator, comp: *const CompoundSelector, out: *OwnedBytes): !void {
    let i: usize = 0;
    while (i < comp.simples.items.len) {
        try writeSimpleCss(alloc, &comp.simples.items[i], out);
        i += 1;
    }
}

fn writeNthCss(alloc: std.mem.Allocator, nth: NthExpr, out: *OwnedBytes): !void {
    if (nth.a == 0) {
        const s = try std.fmt.allocPrint(alloc, "{d}", .{nth.b});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(s);
        return;
    }
    if (nth.a == 2 && nth.b == 1) {
        try out.appendSlice("odd");
        return;
    }
    if (nth.a == 2 && nth.b == 0) {
        try out.appendSlice("even");
        return;
    }
    if (nth.a == 1) {
        try out.appendByte('n');
    } else if (nth.a == -1) {
        try out.appendSlice("-n");
    } else {
        const a_s = try std.fmt.allocPrint(alloc, "{d}n", .{nth.a});
        defer { unsafe { alloc.free(a_s); } }
        try out.appendSlice(a_s);
    }
    if (nth.b > 0) {
        const b_s = try std.fmt.allocPrint(alloc, "+{d}", .{nth.b});
        defer { unsafe { alloc.free(b_s); } }
        try out.appendSlice(b_s);
    } else if (nth.b < 0) {
        const b_s = try std.fmt.allocPrint(alloc, "{d}", .{nth.b});
        defer { unsafe { alloc.free(b_s); } }
        try out.appendSlice(b_s);
    }
}

fn writeSimpleCss(alloc: std.mem.Allocator, s: *const SimpleSelector, out: *OwnedBytes): !void {
    switch (s.kind) {
        SimpleSelectorKind.Universal => try out.appendByte('*'),
        SimpleSelectorKind.Tag => try out.appendSlice(s.name),
        SimpleSelectorKind.Id => {
            try out.appendByte('#');
            try out.appendSlice(s.name);
        },
        SimpleSelectorKind.Class => {
            try out.appendByte('.');
            try out.appendSlice(s.name);
        },
        SimpleSelectorKind.Attr => {
            try out.appendByte('[');
            try out.appendSlice(s.name);
            if (s.attr_op != AttrOperator.Exists) {
                const op_s: []const u8 = switch (s.attr_op) {
                    AttrOperator.Exists => "",
                    AttrOperator.Equals => "=",
                    AttrOperator.Includes => "~=",
                    AttrOperator.DashMatch => "|=",
                    AttrOperator.Prefix => "^=",
                    AttrOperator.Suffix => "$=",
                    AttrOperator.Substring => "*=",
                };
                try out.appendSlice(op_s);
                try out.appendByte('"');
                try out.appendSlice(s.attr_val);
                try out.appendByte('"');
                if (s.case_insensitive) try out.appendSlice(" i");
            }
            try out.appendByte(']');
        },
        SimpleSelectorKind.Pseudo => {
            switch (s.pseudo_kind) {
                PseudoKind.FirstChild => try out.appendSlice(":first-child"),
                PseudoKind.LastChild => try out.appendSlice(":last-child"),
                PseudoKind.OnlyChild => try out.appendSlice(":only-child"),
                PseudoKind.FirstOfType => try out.appendSlice(":first-of-type"),
                PseudoKind.LastOfType => try out.appendSlice(":last-of-type"),
                PseudoKind.OnlyOfType => try out.appendSlice(":only-of-type"),
                PseudoKind.Empty => try out.appendSlice(":empty"),
                PseudoKind.Root => try out.appendSlice(":root"),
                PseudoKind.Enabled => try out.appendSlice(":enabled"),
                PseudoKind.Disabled => try out.appendSlice(":disabled"),
                PseudoKind.Checked => try out.appendSlice(":checked"),
                PseudoKind.Link => try out.appendSlice(":link"),
                PseudoKind.AnyLink => try out.appendSlice(":any-link"),
                PseudoKind.NthChild => {
                    try out.appendSlice(":nth-child(");
                    try writeNthCss(alloc, s.nth, out);
                    try out.appendByte(')');
                },
                PseudoKind.NthLastChild => {
                    try out.appendSlice(":nth-last-child(");
                    try writeNthCss(alloc, s.nth, out);
                    try out.appendByte(')');
                },
                PseudoKind.NthOfType => {
                    try out.appendSlice(":nth-of-type(");
                    try writeNthCss(alloc, s.nth, out);
                    try out.appendByte(')');
                },
                PseudoKind.NthLastOfType => {
                    try out.appendSlice(":nth-last-of-type(");
                    try writeNthCss(alloc, s.nth, out);
                    try out.appendByte(')');
                },
                PseudoKind.Not => {
                    try out.appendSlice(":not(");
                    if (sub := s.sub_selector) try writeSelectorListCss(alloc, sub, out);
                    try out.appendByte(')');
                },
                PseudoKind.Is => {
                    try out.appendSlice(":is(");
                    if (sub := s.sub_selector) try writeSelectorListCss(alloc, sub, out);
                    try out.appendByte(')');
                },
                PseudoKind.Where => {
                    try out.appendSlice(":where(");
                    if (sub := s.sub_selector) try writeSelectorListCss(alloc, sub, out);
                    try out.appendByte(')');
                },
                PseudoKind.Has => {
                    try out.appendSlice(":has(");
                    if (sub := s.sub_selector) try writeSelectorListCss(alloc, sub, out);
                    try out.appendByte(')');
                },
                PseudoKind.Contains => {
                    try out.appendSlice(":contains(\"");
                    try out.appendSlice(s.attr_val);
                    try out.appendSlice("\")");
                },
                PseudoKind.ContainsOwn => {
                    try out.appendSlice(":contains-own(\"");
                    try out.appendSlice(s.attr_val);
                    try out.appendSlice("\")");
                },
            }
        },
    }
}

/// Resolve effective `lang` attribute of `node_id` by walking up ancestors (for CSS `:lang(...)`).
pub fn effectiveLang(tree: *const Tree, node_id: NodeId): ([]const u8)? {
    let cur: NodeId? = node_id;
    while (cid := cur) {
        const n = tree.get(cid) orelse break;
        if (lang := n.getAttr("lang")) {
            if (lang.len > 0) return lang;
        }
        cur = parentElementOf(tree, cid);
    }
    return null;
}

/// Check if `node_id` matches a BCP-47 language prefix (e.g. `lang="en-US"` matches `"en"`).
pub fn matchesLang(tree: *const Tree, node_id: NodeId, target_lang: []const u8): bool {
    const lang = effectiveLang(tree, node_id) orelse return false;
    if (std.ascii.eqlIgnoreCase(lang, target_lang)) return true;
    return lang.len > target_lang.len &&
        std.ascii.eqlIgnoreCase(lang[0..target_lang.len], target_lang) &&
        lang[target_lang.len] == '-';
}

/// Resolve effective text direction (`"ltr"` or `"rtl"`) by walking up `dir` attributes.
pub fn effectiveDir(tree: *const Tree, node_id: NodeId): []const u8 {
    let cur: NodeId? = node_id;
    while (cid := cur) {
        const n = tree.get(cid) orelse break;
        if (d := n.getAttr("dir")) {
            if (std.ascii.eqlIgnoreCase(d, "rtl")) return "rtl";
            if (std.ascii.eqlIgnoreCase(d, "ltr")) return "ltr";
        }
        cur = parentElementOf(tree, cid);
    }
    return "ltr";
}
