// virtue/src/parse_visibility.cp — Visibility and Attribute parsing.
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/parse/visibility.rs`, `src/parse/attributes.rs`).

import { Vec } from "cap:collections";
import { VirtueError, VirtueResult, strEq } from "./error.cp";
import {
    Delimiter,
    TokenArena,
    TokenCursor,
} from "./token.cp";
import {
    identEq,
    consumeIdentIf,
    consumePunctIf,
    parseTaggedAttribute,
    ParsedAttribute,
    ParsedAttrList,
} from "./parse_utils.cp";

pub enum VisibilityKind {
    Default,
    Pub,
    PubCrate,
    PubSuper,
    PubSelf,
    PubIn,
}

pub struct Visibility {
    kind: VisibilityKind = VisibilityKind.Default;
    pub_token_id: usize? = null;
    scope_group_id: usize? = null;

    pub static fn defaultVis(): Visibility {
        return Visibility{ kind: VisibilityKind.Default };
    }

    pub static fn pubVis(tok_id: usize): Visibility {
        return Visibility{ kind: VisibilityKind.Pub, pub_token_id: tok_id };
    }

    pub fn isPublic(): bool {
        return _.kind != VisibilityKind.Default;
    }

    pub fn isDefault(): bool {
        return _.kind == VisibilityKind.Default;
    }

    pub fn isPub(): bool {
        return _.kind == VisibilityKind.Pub;
    }

    pub fn isPubCrate(): bool {
        return _.kind == VisibilityKind.PubCrate;
    }

    pub static fn tryTake(arena: TokenArena, cursor: *TokenCursor): VirtueResult<Visibility> {
        const pub_opt = consumeIdentIf(arena, cursor, "pub");
        if (pub_id := pub_opt) {
            if (next_id := cursor.peek()) {
                const tok = arena.getToken(next_id);
                if (tok.isDelim(Delimiter.Parenthesis)) {
                    * = cursor.next();
                    const kids = arena.groupChildren(next_id);
                    if (kids.len == 1) {
                        if (identEq(arena, kids[0], "crate")) {
                            return VirtueResult<Visibility>.success(Visibility{
                                kind: VisibilityKind.PubCrate,
                                pub_token_id: pub_id,
                                scope_group_id: next_id,
                            });
                        }
                        if (identEq(arena, kids[0], "super")) {
                            return VirtueResult<Visibility>.success(Visibility{
                                kind: VisibilityKind.PubSuper,
                                pub_token_id: pub_id,
                                scope_group_id: next_id,
                            });
                        }
                        if (identEq(arena, kids[0], "self")) {
                            return VirtueResult<Visibility>.success(Visibility{
                                kind: VisibilityKind.PubSelf,
                                pub_token_id: pub_id,
                                scope_group_id: next_id,
                            });
                        }
                    }
                    return VirtueResult<Visibility>.success(Visibility{
                        kind: VisibilityKind.PubIn,
                        pub_token_id: pub_id,
                        scope_group_id: next_id,
                    });
                }
            }
            return VirtueResult<Visibility>.success(Visibility.pubVis(pub_id));
        }
        return VirtueResult<Visibility>.success(Visibility.defaultVis());
    }
}

pub enum AttributeLocation {
    Container,
    Variant,
    Field,
}

pub struct Attribute {
    hash_id: usize = 0;
    group_id: usize = 0;
    is_inner: bool = false;

    pub fn name(arena: TokenArena): []const u8 {
        const kids = arena.groupChildren(_.group_id);
        if (kids.len == 0) {
            return "";
        }
        return arena.tokenText(kids[0]);
    }

    pub fn parseTagged(arena: TokenArena, prefix: []const u8): VirtueResult<ParsedAttrList> {
        return parseTaggedAttribute(arena, _.group_id, prefix);
    }

    pub static fn tryTake(arena: TokenArena, cursor: *TokenCursor): VirtueResult<AttributeList> {
        let attrs = Vec<Attribute>.new();
        while (true) {
            const hash_opt = consumePunctIf(arena, cursor, '#');
            if (hash_id := hash_opt) {
                let inner = false;
                if (consumePunctIf(arena, cursor, '!') != null) {
                    inner = true;
                }
                const grp_opt = cursor.next();
                if (grp_id := grp_opt) {
                    const tok = arena.getToken(grp_id);
                    if (!tok.isDelim(Delimiter.Bracket)) {
                        return VirtueResult<AttributeList>.fail(VirtueError.expectedGroup("[...]", "other"));
                    }
                    attrs.push(Attribute{
                        hash_id: hash_id,
                        group_id: grp_id,
                        is_inner: inner,
                    });
                } else {
                    return VirtueResult<AttributeList>.fail(VirtueError.unexpectedEof("attribute [...]"));
                }
            } else {
                break;
            }
        }
        return VirtueResult<AttributeList>.success(attrs);
    }
}

pub type AttributeList = Vec<Attribute>;

pub fn findParsedAttributes(
    arena: TokenArena,
    attrs: []const Attribute,
    prefix: []const u8,
): VirtueResult<ParsedAttrList> {
    let all = Vec<ParsedAttribute>.new();
    let i: usize = 0;
    while (i < attrs.len) {
        const res = attrs[i].parseTagged(arena, prefix);
        if (!res.ok) {
            return res;
        }
        let j: usize = 0;
        while (j < res.value.len) {
            all.push(res.value.get(j));
            j += 1;
        }
        i += 1;
    }
    return VirtueResult<ParsedAttrList>.success(all);
}
