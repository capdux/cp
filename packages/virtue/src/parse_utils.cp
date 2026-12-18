// virtue/src/parse_utils.cp — Token parsing helpers and tagged attribute parser.
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/parse/utils.rs`, `src/utils.rs`).

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult, strEq } from "./error.cp";
import {
    Delimiter,
    TokenKind,
    TokenTree,
    TokenArena,
    TokenCursor,
} from "./token.cp";

pub fn assumeGroup(arena: TokenArena, tok_opt: usize?): usize? {
    if (id := tok_opt) {
        if (arena.getToken(id).isGroup()) {
            return id;
        }
    }
    return null;
}

pub fn assumeIdent(arena: TokenArena, tok_opt: usize?): usize? {
    if (id := tok_opt) {
        if (arena.getToken(id).isIdent()) {
            return id;
        }
    }
    return null;
}

pub fn assumePunct(arena: TokenArena, tok_opt: usize?, ch: u8): usize? {
    if (id := tok_opt) {
        if (arena.getToken(id).isPunctChar(ch)) {
            return id;
        }
    }
    return null;
}

pub fn identEq(arena: TokenArena, ident_id: usize, text: []const u8): bool {
    const tok = arena.getToken(ident_id);
    if (!tok.isIdent()) {
        return false;
    }
    return strEq(arena.tokenText(ident_id), text);
}

pub fn consumeIdent(arena: TokenArena, cursor: *TokenCursor): usize? {
    if (id := cursor.peek()) {
        if (arena.getToken(id).isIdent()) {
            * = cursor.next();
            return id;
        }
    }
    return null;
}

pub fn consumeIdentIf(arena: TokenArena, cursor: *TokenCursor, expected: []const u8): usize? {
    if (id := cursor.peek()) {
        if (identEq(arena, id, expected)) {
            * = cursor.next();
            return id;
        }
    }
    return null;
}

pub fn consumePunctIf(arena: TokenArena, cursor: *TokenCursor, ch: u8): usize? {
    if (id := cursor.peek()) {
        if (arena.getToken(id).isPunctChar(ch)) {
            * = cursor.next();
            return id;
        }
    }
    return null;
}

pub fn checkIfArrow(arena: TokenArena, tokens: []const usize, punct_ch: u8): bool {
    if (punct_ch != '>') {
        return false;
    }
    if (tokens.len == 0) {
        return false;
    }
    const last = arena.getToken(tokens[tokens.len - 1]);
    return last.isPunctChar('-');
}

pub type TokenIdList = CpVec<usize>;

pub fn readTokensUntilPunct(
    arena: TokenArena,
    cursor: *TokenCursor,
    stop_chars: []const u8,
): VirtueResult<TokenIdList> {
    let result = CpVec<usize>.new();
    let angle_depth: usize = 0;

    while (true) {
        const peek_opt = cursor.peek();
        if (tok_id := peek_opt) {
            const tok = arena.getToken(tok_id);
            if (angle_depth == 0 && tok.isDelim(Delimiter.Brace) && containsByte(stop_chars, '{')) {
                return VirtueResult<TokenIdList>.success(result);
            }
            if (tok.isPunct()) {
                const ch = tok.punct_char;
                if (angle_depth == 0 && containsByte(stop_chars, ch)) {
                    return VirtueResult<TokenIdList>.success(result);
                }
                if (ch == '<') {
                    angle_depth += 1;
                } else if (ch == '>' && !checkIfArrow(arena, result.asSlice(), ch)) {
                    if (angle_depth > 0) {
                        angle_depth -= 1;
                    } else if (containsByte(stop_chars, ch)) {
                        return VirtueResult<TokenIdList>.success(result);
                    }
                }
            }
            * = cursor.next();
            result.push(tok_id);
        } else {
            return VirtueResult<TokenIdList>.success(result);
        }
    }
    return VirtueResult<TokenIdList>.success(result);
}

fn containsByte(haystack: []const u8, needle: u8): bool {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// ParsedAttribute & parseTaggedAttribute (from src/utils.rs)
// ============================================================================

pub enum ParsedAttributeKind {
    Tag,
    Property,
    TaggedProperty,
}

pub struct ParsedAttribute {
    kind: ParsedAttributeKind = ParsedAttributeKind.Tag;
    tag_id: usize = 0;
    key_id: usize = 0;
    val_id: usize = 0;

    pub static fn makeTag(tag_id: usize): ParsedAttribute {
        return ParsedAttribute{
            kind: ParsedAttributeKind.Tag,
            tag_id: tag_id,
        };
    }

    pub static fn makeProperty(key_id: usize, val_id: usize): ParsedAttribute {
        return ParsedAttribute{
            kind: ParsedAttributeKind.Property,
            key_id: key_id,
            val_id: val_id,
        };
    }

    pub fn isTag(): bool {
        return _.kind == ParsedAttributeKind.Tag;
    }

    pub fn isProperty(): bool {
        return _.kind == ParsedAttributeKind.Property;
    }
}

pub type ParsedAttrList = CpVec<ParsedAttribute>;

pub fn parseTaggedAttribute(
    arena: TokenArena,
    group_id: usize,
    prefix: []const u8,
): VirtueResult<ParsedAttrList> {
    let out = CpVec<ParsedAttribute>.new();
    const g = arena.getToken(group_id);
    if (!g.isGroup()) {
        return VirtueResult<ParsedAttrList>.fail(VirtueError.expectedGroup("group", "non-group"));
    }
    let cursor = TokenCursor.new(arena.groupChildren(group_id));
    const head_opt = cursor.next();
    if (head_id := head_opt) {
        if (!identEq(arena, head_id, prefix)) {
            return VirtueResult<ParsedAttrList>.success(out);
        }
    } else {
        return VirtueResult<ParsedAttrList>.success(out);
    }

    const args_opt = cursor.next();
    if (args_id := args_opt) {
        const args_tok = arena.getToken(args_id);
        if (!args_tok.isDelim(Delimiter.Parenthesis)) {
            return VirtueResult<ParsedAttrList>.fail(VirtueError.expectedGroup("(...)", "other"));
        }
        let inner = TokenCursor.new(arena.groupChildren(args_id));
        while (!inner.isEof()) {
            const key_opt = consumeIdent(arena, *inner);
            if (key_id := key_opt) {
                if (consumePunctIf(arena, *inner, '=') != null) {
                    const val_opt = inner.next();
                    if (val_id := val_opt) {
                        out.push(ParsedAttribute.makeProperty(key_id, val_id));
                    } else {
                        return VirtueResult<ParsedAttrList>.fail(VirtueError.unexpectedEof("attribute value"));
                    }
                } else {
                    out.push(ParsedAttribute.makeTag(key_id));
                }
                * = consumePunctIf(arena, *inner, ',');
            } else {
                return VirtueResult<ParsedAttrList>.fail(VirtueError.expectedIdent("attribute item"));
            }
        }
    }
    return VirtueResult<ParsedAttrList>.success(out);
}
