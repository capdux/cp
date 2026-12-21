import {
    AstNode,
    NodeType,
    CharacterClassKind,
    FlagProperties,
    TokenCharacterSetKind,
    TokenDirectiveKind,
    TokenQuantifierKind,
    TokenNamedCalloutKind,
} from "../../oniguruma-parser/src/index.cp";
import {
    ResolvedOptions,
    EsFlagsState,
    InlineFlagState,
    applyInlineFlagMods,
    areInlineFlagsEqual,
    sanitizeJsGroupName,
} from "./options.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct CaptureInfo {
    orig_index: u32,
    es_index: u32,
    orig_name: []const u8,
    js_name: []const u8,
    hidden: bool,
    is_duplicate: bool,
}

pub struct CaptureTransferEntry {
    from_index: u32,
    to_index: u32,
}

pub struct TransformStrategy {
    has_leading_g: bool = false,
    has_unanchored_g: bool = false,
    has_keep_directive: bool = false,
    has_atomic_emulation: bool = false,
    has_duplicate_names: bool = false,
    has_subroutines: bool = false,
    has_absence_functions: bool = false,
    needs_subclass: bool = false,
}

pub enum EsNodeKind {
    regex,
    alternative,
    character,
    raw_pattern,
    character_class,
    character_class_range,
    assertion,
    lookaround,
    capturing_group,
    non_capturing_group,
    quantifier,
    backreference,
}

pub struct EsNode {
    kind: EsNodeKind,
    raw: []const u8 = "",
    value: u32 = 0,
    min_cp: u32 = 0,
    max_cp: u32 = 0,
    negate: bool = false,
    lookbehind: bool = false,
    intersection: bool = false,
    name: []const u8 = "",
    capture_number: u32 = 0,
    min: u32 = 0,
    max: u32 = 0,
    has_max: bool = false,
    lazy: bool = false,
    enable_i: bool = false,
    disable_i: bool = false,
    enable_s: bool = false,
    disable_s: bool = false,
    body: []EsNode = &.{},
}

pub struct TransformResult {
    root: EsNode,
    es_flags: EsFlagsState,
    captures: []CaptureInfo,
    hidden_captures: []u32,
    transfers: []CaptureTransferEntry,
    strategy: TransformStrategy,
}

fn findNamedCaptureNode(node: AstNode, target_name: []const u8): AstNode? {
    if (node.kind == .capturing_group && node.name.len > 0 && std.mem.eql(u8, node.name, target_name)) {
        return node;
    }
    for (child of node.body) {
        if (found := findNamedCaptureNode(child, target_name)) return found;
    }
    return null;
}

fn findNumberedCaptureNode(node: AstNode, target_num: u32): AstNode? {
    if (node.kind == .capturing_group && node.capture_number == target_num) {
        return node;
    }
    for (child of node.body) {
        if (found := findNumberedCaptureNode(child, target_num)) return found;
    }
    return null;
}

fn parseDecimalU32(s: []const u8): u32? {
    if (s.len == 0) return null;
    let v: u32 = 0;
    for (ch of s) {
        if (ch < '0' || ch > '9') return null;
        v = v *| 10 +| u32(ch - '0');
    }
    return v;
}

fn isAlwaysZeroLength(kind: NodeType): bool {
    return kind == .assertion || kind == .lookaround_assertion || kind == .directive;
}

fn isLeadingGAssertion(node: AstNode): bool {
    return node.kind == .assertion && std.mem.eql(u8, node.name, "\\G");
}

fn hasOnlyLeadingG(alts: []const AstNode): bool {
    if (alts.len == 0) return false;
    for (alt of alts) {
        if (alt.kind != .alternative || alt.body.len == 0) return false;
        if (!isLeadingGAssertion(alt.body[0])) return false;
    }
    return true;
}

class Transformer {
    alloc: std.mem.Allocator;
    opts: ResolvedOptions;
    root_ast: AstNode;
    orig_flags: FlagProperties;
    es_flags: EsFlagsState = EsFlagsState{};
    captures: std.ArrayList(CaptureInfo) = .empty;
    hidden_captures: std.ArrayList(u32) = .empty;
    transfers: std.ArrayList(CaptureTransferEntry) = .empty;
    strategy: TransformStrategy = TransformStrategy{};
    next_es_capture: u32 = 0;
    subroutine_depth: u32 = 0;

    fn allocateHiddenCapture(*_): !u32 {
        _.next_es_capture += 1;
        const idx = _.next_es_capture;
        try _.hidden_captures.append(_.alloc, idx);
        try _.captures.append(_.alloc, CaptureInfo{
            orig_index: 0,
            es_index: idx,
            orig_name: "",
            js_name: "",
            hidden: true,
            is_duplicate: false,
        });
        return idx;
    }

    fn registerUserCapture(*_, orig_index: u32, orig_name: []const u8): !CaptureInfo {
        _.next_es_capture += 1;
        const es_idx = _.next_es_capture;
        let is_dup = false;
        if (orig_name.len > 0) {
            for (existing of _.captures.items) {
                if (!existing.hidden && existing.orig_name.len > 0 && std.mem.eql(u8, existing.orig_name, orig_name)) {
                    is_dup = true;
                    _.strategy.has_duplicate_names = true;
                    break;
                }
            }
        }
        let js_name: []const u8 = "";
        if (orig_name.len > 0) {
            if (is_dup) {
                let buf = OwnedBytes.init(_.alloc);
                try buf.appendSlice(try sanitizeJsGroupName(_.alloc, orig_name, es_idx));
                let nbuf: [16]u8 = undefined;
                const ns = std.fmt.bufPrint(&nbuf, "_d{d}", .{es_idx}) catch "";
                try buf.appendSlice(ns);
                js_name = try buf.toOwnedSlice();
            } else {
                js_name = try sanitizeJsGroupName(_.alloc, orig_name, es_idx);
            }
        }
        const info = CaptureInfo{
            orig_index: orig_index,
            es_index: es_idx,
            orig_name: orig_name,
            js_name: js_name,
            hidden: false,
            is_duplicate: is_dup,
        };
        try _.captures.append(_.alloc, info);
        return info;
    }

    fn lookupCaptureByOrigIndex(orig_idx: u32): u32? {
        for (c of _.captures.items) {
            if (!c.hidden && c.orig_index == orig_idx) return c.es_index;
        }
        return null;
    }

    fn lookupCaptureByOrigName(orig_name: []const u8): ([]const u8)? {
        for (c of _.captures.items) {
            if (!c.hidden && c.orig_name.len > 0 && std.mem.eql(u8, c.orig_name, orig_name)) {
                return c.js_name;
            }
        }
        return null;
    }

    fn transformRoot(*_): !EsNode {
        _.es_flags.ignore_case = _.orig_flags.ignore_case;
        _.es_flags.dot_all = _.orig_flags.dot_all;
        _.es_flags.global = _.opts.global;
        _.es_flags.has_indices = _.opts.has_indices;
        if (_.opts.use_flag_v) {
            _.es_flags.unicode_sets = true;
        } else {
            _.es_flags.unicode = true;
        }

        const leading_g = hasOnlyLeadingG(_.root_ast.body);
        if (leading_g) {
            _.strategy.has_leading_g = true;
            _.es_flags.sticky = true;
        }

        const base_inline = InlineFlagState{
            ignore_case: _.orig_flags.ignore_case,
            dot_all: _.orig_flags.dot_all,
            extended: _.orig_flags.extended,
        };

        let out_alts: std.ArrayList(EsNode) = .empty;
        for (alt of _.root_ast.body) {
            const tr_alt = try _.transformAlternative(alt, base_inline, leading_g);
            try out_alts.append(_.alloc, tr_alt);
        }

        if (_.hidden_captures.items.len > 0 || _.strategy.has_duplicate_names || _.strategy.has_keep_directive || _.strategy.has_unanchored_g) {
            _.strategy.needs_subclass = !_.opts.avoid_subclass;
        }

        return EsNode{
            kind: .regex,
            body: try out_alts.toOwnedSlice(_.alloc),
        };
    }

    fn transformAlternative(*_, alt: AstNode, cur_flags: InlineFlagState, strip_leading_g: bool): !EsNode {
        let out: std.ArrayList(EsNode) = .empty;
        let active_flags = cur_flags;
        let idx: usize = 0;

        if (strip_leading_g && alt.body.len > 0 && isLeadingGAssertion(alt.body[0])) {
            idx = 1;
        }

        while (idx < alt.body.len) : (idx += 1) {
            const elem = alt.body[idx];
            if (elem.kind == .directive) {
                if (elem.directive_kind == .keep) {
                    _.strategy.has_keep_directive = true;
                    continue;
                }
                if (elem.directive_kind == .flags) {
                    const next_flags = applyInlineFlagMods(active_flags, elem.enable_flags, elem.disable_flags);
                    if (!areInlineFlagsEqual(active_flags, next_flags) && _.opts.use_flag_mods) {
                        // Wrap remaining elements in a scoped flag modifier group
                        let rest_nodes: std.ArrayList(EsNode) = .empty;
                        let j = idx + 1;
                        while (j < alt.body.len) : (j += 1) {
                            try rest_nodes.append(_.alloc, try _.transformElement(alt.body[j], next_flags));
                        }
                        let inner_alt = try unsafe { _.alloc.alloc(EsNode, 1) };
                        inner_alt[0] = EsNode{ kind: .alternative, body: try rest_nodes.toOwnedSlice(_.alloc) };
                        try out.append(_.alloc, EsNode{
                            kind: .non_capturing_group,
                            enable_i: next_flags.ignore_case && !active_flags.ignore_case,
                            disable_i: !next_flags.ignore_case && active_flags.ignore_case,
                            enable_s: next_flags.dot_all && !active_flags.dot_all,
                            disable_s: !next_flags.dot_all && active_flags.dot_all,
                            body: inner_alt,
                        });
                        break;
                    }
                    active_flags = next_flags;
                    continue;
                }
            }
            const tr_elem = try _.transformElement(elem, active_flags);
            try out.append(_.alloc, tr_elem);
        }

        return EsNode{
            kind: .alternative,
            body: try out.toOwnedSlice(_.alloc),
        };
    }

    fn wrapAtomic(*_, inner_alts: []EsNode): !EsNode {
        _.strategy.has_atomic_emulation = true;
        const hidden_idx = try _.allocateHiddenCapture();
        let cap_node = EsNode{
            kind: .capturing_group,
            capture_number: hidden_idx,
            body: inner_alts,
        };
        let cap_alt_elems = try unsafe { _.alloc.alloc(EsNode, 1) };
        cap_alt_elems[0] = cap_node;
        let la_alts = try unsafe { _.alloc.alloc(EsNode, 1) };
        la_alts[0] = EsNode{ kind: .alternative, body: cap_alt_elems };

        let seq = try unsafe { _.alloc.alloc(EsNode, 2) };
        seq[0] = EsNode{ kind: .lookaround, lookbehind: false, negate: false, body: la_alts };
        seq[1] = EsNode{ kind: .backreference, value: hidden_idx };

        let outer_alt = try unsafe { _.alloc.alloc(EsNode, 1) };
        outer_alt[0] = EsNode{ kind: .alternative, body: seq };
        return EsNode{ kind: .non_capturing_group, body: outer_alt };
    }

    fn transformElement(*_, node: AstNode, cur_flags: InlineFlagState): !EsNode {
        if (node.kind == .character) {
            return EsNode{ kind: .character, raw: node.raw, value: node.value };
        }
        if (node.kind == .assertion) {
            return _.transformAssertion(node);
        }
        if (node.kind == .character_set) {
            return _.transformCharacterSet(node, cur_flags);
        }
        if (node.kind == .character_class) {
            return _.transformCharacterClass(node, cur_flags);
        }
        if (node.kind == .capturing_group) {
            const info = try _.registerUserCapture(node.capture_number, node.name);
            let alts: std.ArrayList(EsNode) = .empty;
            for (a of node.body) {
                try alts.append(_.alloc, try _.transformAlternative(a, cur_flags, false));
            }
            return EsNode{
                kind: .capturing_group,
                name: info.js_name,
                capture_number: info.es_index,
                body: try alts.toOwnedSlice(_.alloc),
            };
        }
        if (node.kind == .group) {
            const next_flags = applyInlineFlagMods(cur_flags, node.enable_flags, node.disable_flags);
            let alts: std.ArrayList(EsNode) = .empty;
            for (a of node.body) {
                try alts.append(_.alloc, try _.transformAlternative(a, next_flags, false));
            }
            const alts_slice = try alts.toOwnedSlice(_.alloc);
            if (node.atomic) {
                return _.wrapAtomic(alts_slice);
            }
            const use_mods = _.opts.use_flag_mods && !areInlineFlagsEqual(cur_flags, next_flags);
            return EsNode{
                kind: .non_capturing_group,
                enable_i: use_mods && next_flags.ignore_case && !cur_flags.ignore_case,
                disable_i: use_mods && !next_flags.ignore_case && cur_flags.ignore_case,
                enable_s: use_mods && next_flags.dot_all && !cur_flags.dot_all,
                disable_s: use_mods && !next_flags.dot_all && cur_flags.dot_all,
                body: alts_slice,
            };
        }
        if (node.kind == .lookaround_assertion) {
            let alts: std.ArrayList(EsNode) = .empty;
            for (a of node.body) {
                try alts.append(_.alloc, try _.transformAlternative(a, cur_flags, false));
            }
            return EsNode{
                kind: .lookaround,
                negate: node.negate,
                lookbehind: node.lookbehind,
                body: try alts.toOwnedSlice(_.alloc),
            };
        }
        if (node.kind == .quantifier) {
            if (node.body.len == 0) {
                return EsNode{ kind: .raw_pattern, raw: "" };
            }
            const inner = try _.transformElement(node.body[0], cur_flags);
            let qbody = try unsafe { _.alloc.alloc(EsNode, 1) };
            qbody[0] = inner;
            const qnode = EsNode{
                kind: .quantifier,
                min: node.min,
                max: node.max,
                has_max: node.has_max,
                lazy: node.quantifier_kind == .lazy,
                body: qbody,
            };
            if (node.quantifier_kind == .possessive) {
                let p_elems = try unsafe { _.alloc.alloc(EsNode, 1) };
                p_elems[0] = qnode;
                let p_alts = try unsafe { _.alloc.alloc(EsNode, 1) };
                p_alts[0] = EsNode{ kind: .alternative, body: p_elems };
                return _.wrapAtomic(p_alts);
            }
            return qnode;
        }
        if (node.kind == .backreference) {
            if (node.value > 0) {
                const es_num = _.lookupCaptureByOrigIndex(node.value) ?? node.value;
                return EsNode{ kind: .backreference, value: es_num };
            }
            if (node.name.len > 0) {
                if (parsed_num := parseDecimalU32(node.name)) {
                    const es_num = _.lookupCaptureByOrigIndex(parsed_num) ?? parsed_num;
                    return EsNode{ kind: .backreference, value: es_num };
                }
                const js_name = _.lookupCaptureByOrigName(node.name) ?? node.name;
                return EsNode{ kind: .backreference, name: js_name };
            }
            return EsNode{ kind: .raw_pattern, raw: node.raw };
        }
        if (node.kind == .subroutine) {
            _.strategy.has_subroutines = true;
            if (_.subroutine_depth >= _.opts.rules.recursion_limit) {
                return EsNode{ kind: .raw_pattern, raw: "(?!)" };
            }
            _.subroutine_depth += 1;
            defer _.subroutine_depth -= 1;
            let target_opt: AstNode? = null;
            if (parsed_num := parseDecimalU32(node.name)) {
                if (parsed_num == 0) {
                    target_opt = _.root_ast;
                } else {
                    target_opt = findNumberedCaptureNode(_.root_ast, parsed_num);
                }
            } else {
                target_opt = findNamedCaptureNode(_.root_ast, node.name);
            }
            if (target := target_opt) {
                let alts: std.ArrayList(EsNode) = .empty;
                for (a of target.body) {
                    try alts.append(_.alloc, try _.transformAlternative(a, cur_flags, false));
                }
                return EsNode{ kind: .non_capturing_group, body: try alts.toOwnedSlice(_.alloc) };
            }
            return EsNode{ kind: .raw_pattern, raw: "(?!)" };
        }
        if (node.kind == .absence_function) {
            _.strategy.has_absence_functions = true;
            let neg_alts: std.ArrayList(EsNode) = .empty;
            for (a of node.body) {
                try neg_alts.append(_.alloc, try _.transformAlternative(a, cur_flags, false));
            }
            let seq = try unsafe { _.alloc.alloc(EsNode, 2) };
            seq[0] = EsNode{ kind: .lookaround, negate: true, lookbehind: false, body: try neg_alts.toOwnedSlice(_.alloc) };
            seq[1] = EsNode{ kind: .raw_pattern, raw: "[\\s\\S]" };
            let grp_alts = try unsafe { _.alloc.alloc(EsNode, 1) };
            grp_alts[0] = EsNode{ kind: .alternative, body: seq };
            let grp = try unsafe { _.alloc.alloc(EsNode, 1) };
            grp[0] = EsNode{ kind: .non_capturing_group, body: grp_alts };
            return EsNode{ kind: .quantifier, min: 0, has_max: false, body: grp };
        }
        if (node.kind == .named_callout) {
            if (node.callout_kind == .fail || node.callout_kind == .mismatch) {
                return EsNode{ kind: .raw_pattern, raw: "(?!)" };
            }
            return EsNode{ kind: .raw_pattern, raw: "" };
        }
        return EsNode{ kind: .raw_pattern, raw: node.raw };
    }

    fn transformAssertion(*_, node: AstNode): EsNode {
        const nm = node.name;
        if (std.mem.eql(u8, nm, "\\A")) return EsNode{ kind: .assertion, raw: "^" };
        if (std.mem.eql(u8, nm, "\\z")) return EsNode{ kind: .assertion, raw: "$" };
        if (std.mem.eql(u8, nm, "\\Z")) return EsNode{ kind: .assertion, raw: "(?=\\r?\\n?$)" };
        if (std.mem.eql(u8, nm, "^")) return EsNode{ kind: .assertion, raw: "(?<=^|\\n)" };
        if (std.mem.eql(u8, nm, "$")) return EsNode{ kind: .assertion, raw: "(?=$|\\n)" };
        if (std.mem.eql(u8, nm, "\\G")) {
            _.strategy.has_unanchored_g = true;
            return EsNode{ kind: .assertion, raw: "" };
        }
        if (std.mem.eql(u8, nm, "\\b") || std.mem.eql(u8, nm, "\\B")) {
            return EsNode{ kind: .assertion, raw: nm };
        }
        if (std.mem.eql(u8, nm, "\\y")) return EsNode{ kind: .assertion, raw: "\\b" };
        if (std.mem.eql(u8, nm, "\\Y")) return EsNode{ kind: .assertion, raw: "\\B" };
        return EsNode{ kind: .assertion, raw: nm };
    }

    fn transformCharacterSet(*_, node: AstNode, cur_flags: InlineFlagState): !EsNode {
        if (node.charset_kind == .dot) {
            if (cur_flags.dot_all && !_.es_flags.dot_all) {
                return EsNode{ kind: .raw_pattern, raw: "[\\s\\S]" };
            }
            if (!cur_flags.dot_all && _.es_flags.dot_all) {
                return EsNode{ kind: .raw_pattern, raw: "[^\\n]" };
            }
            return EsNode{ kind: .raw_pattern, raw: "." };
        }
        if (node.charset_kind == .digit) {
            if (_.orig_flags.digit_is_ascii || _.opts.rules.ascii_only) {
                return EsNode{ kind: .raw_pattern, raw: if (node.negate) "\\D" else "\\d" };
            }
            return EsNode{ kind: .raw_pattern, raw: if (node.negate) "\\D" else "\\d" };
        }
        if (node.charset_kind == .word) {
            return EsNode{ kind: .raw_pattern, raw: if (node.negate) "\\W" else "\\w" };
        }
        if (node.charset_kind == .space) {
            return EsNode{ kind: .raw_pattern, raw: if (node.negate) "\\S" else "\\s" };
        }
        if (node.charset_kind == .hex) {
            return EsNode{ kind: .raw_pattern, raw: if (node.negate) "[^0-9A-Fa-f]" else "[0-9A-Fa-f]" };
        }
        if (node.charset_kind == .newline) {
            return EsNode{ kind: .raw_pattern, raw: "(?:\\r\\n|[\\n\\v\\f\\r\\x85\\u2028\\u2029])" };
        }
        if (node.charset_kind == .any) {
            return EsNode{ kind: .raw_pattern, raw: "[\\s\\S]" };
        }
        if (node.charset_kind == .text_segment) {
            return EsNode{ kind: .raw_pattern, raw: "(?:\\r\\n|[^\\r\\n])" };
        }
        if (node.charset_kind == .posix) {
            const ascii = _.orig_flags.posix_is_ascii || _.opts.rules.ascii_only;
            return EsNode{
                kind: .raw_pattern,
                raw: try posixToEsStandalone(_.alloc, node.name, ascii, node.negate),
            };
        }
        if (node.charset_kind == .property) {
            const es_prop = try unicodePropertyToEs(_.alloc, node.name, node.negate);
            return EsNode{ kind: .raw_pattern, raw: es_prop };
        }
        return EsNode{ kind: .raw_pattern, raw: node.raw };
    }

    fn transformCharacterClass(*_, node: AstNode, cur_flags: InlineFlagState): !EsNode {
        let out: std.ArrayList(EsNode) = .empty;
        for (elem of node.body) {
            if (elem.kind == .character) {
                try out.append(_.alloc, EsNode{ kind: .character, raw: elem.raw, value: elem.value });
            } else if (elem.kind == .character_class_range) {
                try out.append(_.alloc, EsNode{ kind: .character_class_range, min_cp: elem.min_cp, max_cp: elem.max_cp });
            } else if (elem.kind == .character_class) {
                try out.append(_.alloc, try _.transformCharacterClass(elem, cur_flags));
            } else if (elem.kind == .character_set) {
                if (elem.charset_kind == .posix) {
                    const ascii = _.orig_flags.posix_is_ascii || _.opts.rules.ascii_only;
                    const frag = posixToEsFragment(elem.name, ascii, elem.negate);
                    try out.append(_.alloc, EsNode{ kind: .raw_pattern, raw: frag });
                } else if (elem.charset_kind == .hex) {
                    try out.append(_.alloc, EsNode{ kind: .raw_pattern, raw: if (elem.negate) "^0-9A-Fa-f" else "0-9A-Fa-f" });
                } else {
                    try out.append(_.alloc, try _.transformCharacterSet(elem, cur_flags));
                }
            }
        }
        return EsNode{
            kind: .character_class,
            negate: node.negate,
            intersection: node.cc_kind == .intersection_kind,
            body: try out.toOwnedSlice(_.alloc),
        };
    }
}

import { posixToEsFragment, unicodePropertyToEs } from "./unicode.cp";

fn posixToEsStandalone(alloc: std.mem.Allocator, name: []const u8, ascii: bool, negate: bool): ![]u8 {
    const frag = posixToEsFragment(name, ascii, negate);
    if (frag.len > 0 && (frag[0] == '[' || frag[0] == '\\')) {
        if (frag[0] == '[') return unsafe { alloc.dupe(u8, frag) };
    }
    let out = OwnedBytes.init(alloc);
    try out.appendByte('[');
    try out.appendSlice(frag);
    try out.appendByte(']');
    return out.toOwnedSlice();
}

pub fn transform(alloc: std.mem.Allocator, ast: AstNode, opts: ResolvedOptions): !TransformResult {
    let tr = Transformer{
        alloc: alloc,
        opts: opts,
        root_ast: ast,
        orig_flags: ast.flags,
    };
    const root = try tr.transformRoot();
    return TransformResult{
        root: root,
        es_flags: tr.es_flags,
        captures: try tr.captures.toOwnedSlice(alloc),
        hidden_captures: try tr.hidden_captures.toOwnedSlice(alloc),
        transfers: try tr.transfers.toOwnedSlice(alloc),
        strategy: tr.strategy,
    };
}
