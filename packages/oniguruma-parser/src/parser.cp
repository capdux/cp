import {
    Token, TokenType, TokenCharacterSetKind, TokenDirectiveKind, TokenGroupOpenKind,
    TokenQuantifierKind, TokenNamedCalloutKind, FlagProperties, TokenizeOptions, tokenize,
} from "./tokenizer.cp";
const std = @import("std");

pub enum NodeType {
    regex, alternative, character, character_set, character_class, character_class_range,
    assertion, lookaround_assertion, capturing_group, group, quantifier, backreference,
    subroutine, directive, absence_function, named_callout,
}
pub enum CharacterClassKind { union_kind, intersection_kind }

pub struct AstNode {
    kind: NodeType, raw: []const u8 = "", value: u32 = 0, min_cp: u32 = 0, max_cp: u32 = 0,
    negate: bool = false, atomic: bool = false, lookbehind: bool = false, name: []const u8 = "",
    capture_number: u32 = 0, min: u32 = 0, max: u32 = 0, has_max: bool = false,
    quantifier_kind: TokenQuantifierKind = .greedy, charset_kind: TokenCharacterSetKind = .dot,
    directive_kind: TokenDirectiveKind = .keep, callout_kind: TokenNamedCalloutKind = .custom,
    cc_kind: CharacterClassKind = .union_kind, enable_flags: []const u8 = "", disable_flags: []const u8 = "",
    flags: FlagProperties = FlagProperties{}, body: []AstNode = &.{},
}

pub fn hasOnlyChild(node: AstNode, expected: NodeType): bool {
    return node.body.len == 1 && node.body[0].kind == expected;
}
pub fn isAlternativeContainer(node: AstNode): bool {
    return node.kind == .regex || node.kind == .capturing_group || node.kind == .group || node.kind == .lookaround_assertion || node.kind == .absence_function;
}
pub fn isQuantifiable(node: AstNode): bool {
    return node.kind == .character || node.kind == .character_set || node.kind == .character_class || node.kind == .capturing_group || node.kind == .group || node.kind == .backreference || node.kind == .subroutine || node.kind == .absence_function || node.kind == .quantifier;
}

class ParserState {
    alloc: std.mem.Allocator;
    tokens: []const Token;
    pos: usize = 0;
    capture_count: u32 = 0;

    fn peek(): Token? {
        if (_.pos >= _.tokens.len) return null;
        return _.tokens[_.pos];
    }
    fn next(*_): Token? {
        if (_.pos >= _.tokens.len) return null;
        const tok = _.tokens[_.pos];
        _.pos += 1;
        return tok;
    }

    fn parseAlternatives(*_): ![]AstNode {
        let alts: std.ArrayList(AstNode) = .empty;
        while (true) {
            try alts.append(_.alloc, try _.parseAlternative());
            if (tok := _.peek()) {
                if (tok.kind == .alternator) { * = _.next(); continue; }
            }
            break;
        }
        return alts.toOwnedSlice(_.alloc);
    }

    fn parseAlternative(*_): !AstNode {
        let elems: std.ArrayList(AstNode) = .empty;
        while (tok := _.peek()) {
            if (tok.kind == .alternator || tok.kind == .group_close) break;
            if (tok.kind == .quantifier) {
                * = _.next();
                if (elems.items.len > 0 && isQuantifiable(elems.items[elems.items.len - 1])) {
                    const target = elems.items[elems.items.len - 1];
                    let qbody = try unsafe { _.alloc.alloc(AstNode, 1) };
                    qbody[0] = target;
                    elems.items[elems.items.len - 1] = AstNode{
                        kind: .quantifier, raw: tok.raw, min: tok.min, max: tok.max,
                        has_max: tok.has_max, quantifier_kind: tok.quantifier_kind, body: qbody,
                    };
                }
                continue;
            }
            try elems.append(_.alloc, try _.parseElement());
        }
        return AstNode{ kind: .alternative, body: try elems.toOwnedSlice(_.alloc) };
    }

    fn parseElement(*_): !AstNode {
        const tok = _.next() ?? return AstNode{ kind: .character, value: 0 };
        if (tok.kind == .character) return AstNode{ kind: .character, raw: tok.raw, value: tok.value };
        if (tok.kind == .character_set) return AstNode{ kind: .character_set, raw: tok.raw, charset_kind: tok.charset_kind, name: tok.name, negate: tok.negate };
        if (tok.kind == .assertion) return AstNode{ kind: .assertion, raw: tok.raw, name: tok.name };
        if (tok.kind == .backreference) return AstNode{ kind: .backreference, raw: tok.raw, name: tok.name, value: tok.value };
        if (tok.kind == .subroutine) return AstNode{ kind: .subroutine, raw: tok.raw, name: tok.name };
        if (tok.kind == .directive) return AstNode{ kind: .directive, raw: tok.raw, directive_kind: tok.directive_kind, enable_flags: tok.enable_flags, disable_flags: tok.disable_flags };
        if (tok.kind == .named_callout) return AstNode{ kind: .named_callout, raw: tok.raw, name: tok.name, callout_kind: tok.callout_kind };
        if (tok.kind == .character_class_open) return _.parseCharacterClass(tok);
        if (tok.kind == .group_open) return _.parseGroup(tok);
        return AstNode{ kind: .character, raw: tok.raw, value: tok.value };
    }

    fn parseCharacterClass(*_, open_tok: Token): !AstNode {
        let elems: std.ArrayList(AstNode) = .empty;
        let cc_kind: CharacterClassKind = .union_kind;
        while (tok := _.peek()) {
            if (tok.kind == .character_class_close) { * = _.next(); break; }
            if (tok.kind == .character_class_intersector) { * = _.next(); cc_kind = .intersection_kind; continue; }
            if (tok.kind == .character_class_open) {
                const nested_open = _.next().?;
                try elems.append(_.alloc, try _.parseCharacterClass(nested_open));
                continue;
            }
            if (tok.kind == .character_class_hyphen) {
                * = _.next();
                if (elems.items.len > 0 && elems.items[elems.items.len - 1].kind == .character) {
                    if (next_tok := _.peek()) {
                        if (next_tok.kind == .character) {
                            * = _.next();
                            const prev = elems.items[elems.items.len - 1];
                            elems.items[elems.items.len - 1] = AstNode{ kind: .character_class_range, min_cp: prev.value, max_cp: next_tok.value };
                            continue;
                        }
                    }
                }
                try elems.append(_.alloc, AstNode{ kind: .character, raw: tok.raw, value: '-' });
                continue;
            }
            if (tok.kind == .character_set) {
                * = _.next();
                try elems.append(_.alloc, AstNode{ kind: .character_set, raw: tok.raw, charset_kind: tok.charset_kind, name: tok.name, negate: tok.negate });
                continue;
            }
            * = _.next();
            try elems.append(_.alloc, AstNode{ kind: .character, raw: tok.raw, value: tok.value });
        }
        return AstNode{ kind: .character_class, raw: open_tok.raw, negate: open_tok.negate, cc_kind: cc_kind, body: try elems.toOwnedSlice(_.alloc) };
    }

    fn parseGroup(*_, open_tok: Token): !AstNode {
        let cap_num: u32 = 0;
        if (open_tok.group_kind == .capturing) { _.capture_count += 1; cap_num = _.capture_count; }
        const alts = try _.parseAlternatives();
        if (close_tok := _.peek()) {
            if (close_tok.kind == .group_close) * = _.next();
        }
        if (open_tok.group_kind == .capturing) return AstNode{ kind: .capturing_group, raw: open_tok.raw, name: open_tok.name, capture_number: cap_num, body: alts };
        if (open_tok.group_kind == .lookahead || open_tok.group_kind == .lookbehind) return AstNode{ kind: .lookaround_assertion, raw: open_tok.raw, negate: open_tok.negate, lookbehind: open_tok.group_kind == .lookbehind, body: alts };
        if (open_tok.group_kind == .absence_repeater) return AstNode{ kind: .absence_function, raw: open_tok.raw, body: alts };
        return AstNode{ kind: .group, raw: open_tok.raw, atomic: open_tok.group_kind == .atomic, enable_flags: open_tok.enable_flags, disable_flags: open_tok.disable_flags, body: alts };
    }
}

pub fn parse(alloc: std.mem.Allocator, pattern: []const u8, options: TokenizeOptions): !AstNode {
    const tok_res = try tokenize(alloc, pattern, options);
    let st = ParserState{ alloc: alloc, tokens: tok_res.tokens };
    const alts = try st.parseAlternatives();
    return AstNode{ kind: .regex, flags: tok_res.flags, capture_number: st.capture_count, body: alts };
}

pub fn toOnigurumaAst(alloc: std.mem.Allocator, pattern: []const u8, options: TokenizeOptions): !AstNode {
    return parse(alloc, pattern, options);
}
