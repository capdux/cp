import { TokenizeOptions, TokenizeRules, TokenQuantifierKind } from "./tokenizer.cp";
import { AstNode, NodeType, parse } from "./parser.cp";
import { OnigurumaRegex, generate } from "./generator.cp";
import { shortenUnicodeProperty } from "./unicode.cp";
const std = @import("std");

pub struct OptimizationStates {
    alternation_to_class: bool = true,
    expose_anchors: bool = true,
    merge_ranges: bool = true,
    optionalize: bool = true,
    remove_empty_groups: bool = true,
    remove_useless_flags: bool = true,
    unnest_useless_classes: bool = true,
    unwrap_useless_classes: bool = true,
    unwrap_useless_groups: bool = true,
    use_shorthands: bool = true,
    use_unicode_aliases: bool = true,
}

pub struct OptimizeOptions {
    flags: []const u8 = "",
    rules: TokenizeRules = TokenizeRules{},
    states: OptimizationStates = OptimizationStates{},
}

pub fn getOptionalOptimizations(disable: bool): OptimizationStates {
    if (disable) {
        return OptimizationStates{
            alternation_to_class: false,
            expose_anchors: false,
            merge_ranges: false,
            optionalize: false,
            remove_empty_groups: false,
            remove_useless_flags: false,
            unnest_useless_classes: false,
            unwrap_useless_classes: false,
            unwrap_useless_groups: false,
            use_shorthands: false,
            use_unicode_aliases: false,
        };
    }
    return OptimizationStates{};
}

/// Counts total AST nodes via depth-first traversal.
pub fn countAstNodes(node: AstNode): usize {
    let total: usize = 1;
    for (child of node.body) {
        total += countAstNodes(child);
    }
    return total;
}

fn isSingleCharAlternative(alt: AstNode): bool {
    return alt.kind == .alternative && alt.body.len == 1 && alt.body[0].kind == .character;
}

fn isEmptyAlternative(alt: AstNode): bool {
    return alt.kind == .alternative && alt.body.len == 0;
}

fn optimizeNode(alloc: std.mem.Allocator, node: AstNode, opts: OptimizationStates): !AstNode {
    let cur_body: []AstNode = node.body;
    let cur_name: []const u8 = node.name;

    // Recurse into children first
    if (cur_body.len > 0) {
        let new_children: std.ArrayList(AstNode) = .empty;
        for (child of cur_body) {
            const opt_child = try optimizeNode(alloc, child, opts);
            // removeEmptyGroups inside alternatives
            if (node.kind == .alternative && opts.remove_empty_groups && opt_child.kind == .group && !opt_child.atomic && opt_child.enable_flags.len == 0 && opt_child.disable_flags.len == 0) {
                if (opt_child.body.len == 1 && isEmptyAlternative(opt_child.body[0])) {
                    continue;
                }
            }
            // unwrapUselessGroups inside alternatives
            if (node.kind == .alternative && opts.unwrap_useless_groups && opt_child.kind == .group && !opt_child.atomic && opt_child.enable_flags.len == 0 && opt_child.disable_flags.len == 0 && opt_child.body.len == 1) {
                for (grand of opt_child.body[0].body) {
                    try new_children.append(alloc, grand);
                }
                continue;
            }
            try new_children.append(alloc, opt_child);
        }
        cur_body = try new_children.toOwnedSlice(alloc);
    }

    // useUnicodeAliases: shorten \p{Uppercase_Letter} -> \p{lu}
    if (opts.use_unicode_aliases && node.kind == .character_set && node.charset_kind == .property) {
        cur_name = try shortenUnicodeProperty(alloc, cur_name);
    }

    // character_class optimizations
    if (node.kind == .character_class && node.cc_kind == .union_kind) {
        // useShorthands: [0-9] -> \d, [^0-9] -> \D
        if (opts.use_shorthands && cur_body.len == 1 && cur_body[0].kind == .character_class_range) {
            const rng = cur_body[0];
            if (rng.min_cp == '0' && rng.max_cp == '9') {
                return AstNode{
                    kind: .character_set,
                    charset_kind: .digit,
                    negate: node.negate,
                };
            }
        }
        // unwrapUselessClasses: [a] -> a
        if (opts.unwrap_useless_classes && !node.negate && cur_body.len == 1 && cur_body[0].kind == .character) {
            return cur_body[0];
        }
        // mergeRanges: merge adjacent/overlapping character ranges
        if (opts.merge_ranges && cur_body.len >= 2) {
            let merged: std.ArrayList(AstNode) = .empty;
            for (elem of cur_body) {
                if (merged.items.len > 0 && elem.kind == .character_class_range) {
                    const prev = merged.items[merged.items.len - 1];
                    if (prev.kind == .character_class_range && elem.min_cp <= prev.max_cp + 1 && elem.max_cp >= prev.min_cp) {
                        merged.items[merged.items.len - 1].min_cp = if (elem.min_cp < prev.min_cp) elem.min_cp else prev.min_cp;
                        merged.items[merged.items.len - 1].max_cp = if (elem.max_cp > prev.max_cp) elem.max_cp else prev.max_cp;
                        continue;
                    }
                }
                try merged.append(alloc, elem);
            }
            cur_body = try merged.toOwnedSlice(alloc);
        }
    }

    // unwrap useless non-capturing group around single atom inside quantifier: (?:\d)+ -> \d+
    if (opts.unwrap_useless_groups && node.kind == .quantifier && cur_body.len == 1 && cur_body[0].kind == .group && !cur_body[0].atomic && cur_body[0].enable_flags.len == 0 && cur_body[0].disable_flags.len == 0 && cur_body[0].body.len == 1 && cur_body[0].body[0].body.len == 1) {
        const inner = cur_body[0].body[0].body[0];
        if (inner.kind == .character || inner.kind == .character_set || inner.kind == .character_class) {
            cur_body[0] = inner;
        }
    }

    // group optimizations: alternationToClass & optionalize
    if (node.kind == .group && !node.atomic && node.enable_flags.len == 0 && node.disable_flags.len == 0) {
        // (?:a|) -> a?
        if (opts.optionalize && cur_body.len == 2 && isEmptyAlternative(cur_body[1]) && cur_body[0].body.len == 1) {
            let qbody = try unsafe { alloc.alloc(AstNode, 1) };
            qbody[0] = cur_body[0].body[0];
            return AstNode{
                kind: .quantifier,
                min: 0,
                max: 1,
                has_max: true,
                quantifier_kind: .greedy,
                body: qbody,
            };
        }
        // (?:a|b|c) -> [abc]
        if (opts.alternation_to_class && cur_body.len >= 2) {
            let all_single_char = true;
            for (alt of cur_body) {
                if (!isSingleCharAlternative(alt)) {
                    all_single_char = false;
                    break;
                }
            }
            if (all_single_char) {
                let chars: std.ArrayList(AstNode) = .empty;
                for (alt of cur_body) {
                    try chars.append(alloc, alt.body[0]);
                }
                return AstNode{
                    kind: .character_class,
                    negate: false,
                    body: try chars.toOwnedSlice(alloc),
                };
            }
        }
    }

    return AstNode{
        kind: node.kind, raw: node.raw, value: node.value, min_cp: node.min_cp, max_cp: node.max_cp,
        negate: node.negate, atomic: node.atomic, lookbehind: node.lookbehind, name: cur_name,
        capture_number: node.capture_number, min: node.min, max: node.max, has_max: node.has_max,
        quantifier_kind: node.quantifier_kind, charset_kind: node.charset_kind,
        directive_kind: node.directive_kind, callout_kind: node.callout_kind, cc_kind: node.cc_kind,
        enable_flags: node.enable_flags, disable_flags: node.disable_flags, flags: node.flags, body: cur_body,
    };
}

pub fn optimizeAst(alloc: std.mem.Allocator, ast: AstNode, states: OptimizationStates): !AstNode {
    return optimizeNode(alloc, ast, states);
}

pub fn optimize(alloc: std.mem.Allocator, pattern: []const u8, options: OptimizeOptions): !OnigurumaRegex {
    const ast = try parse(alloc, pattern, TokenizeOptions{
        flags: options.flags,
        rules: options.rules,
    });
    const opt_ast = try optimizeAst(alloc, ast, options.states);
    return generate(alloc, opt_ast);
}
