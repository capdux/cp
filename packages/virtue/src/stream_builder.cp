// virtue/src/stream_builder.cp — Fluent TokenStream builder for derive code generation.
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/generate/stream_builder.rs`).

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult, appendStr, appendUsize, appendI64 } from "./error.cp";
import {
    Delimiter,
    Spacing,
    Span,
    TokenArena,
    TokenStream,
    parseTokenStream,
} from "./token.cp";

pub struct StreamBuilder {
    stream: TokenStream = TokenStream.new();

    pub static fn new(): StreamBuilder {
        return StreamBuilder{ stream: TokenStream.new() };
    }

    pub static fn withTokens(ids: []const usize): StreamBuilder {
        return StreamBuilder{ stream: TokenStream.fromSlice(ids) };
    }

    pub fn isEmpty(): bool {
        return _.stream.isEmpty();
    }

    pub fn len(): usize {
        return _.stream.len();
    }

    pub fn asTokens(): []const usize {
        return _.stream.asSlice();
    }

    pub fn toString(arena: TokenArena): CpVec<u8> {
        return _.stream.toString(arena);
    }

    pub fn push(*_, token_id: usize) {
        _.stream.push(token_id);
    }

    pub fn append(*_, other: StreamBuilder) {
        _.stream.extend(other.asTokens());
    }

    pub fn extend(*_, ids: []const usize) {
        _.stream.extend(ids);
    }

    pub fn ident(*_, arena: *TokenArena, name: []const u8) {
        _.stream.push(arena.addIdent(name, Span.callSite()));
    }

    pub fn identStr(*_, arena: *TokenArena, name: []const u8) {
        _.ident(arena, name);
    }

    pub fn punct(*_, arena: *TokenArena, ch: u8) {
        _.stream.push(arena.addPunct(ch, Spacing.Alone, Span.callSite()));
    }

    pub fn punctJoint(*_, arena: *TokenArena, ch: u8) {
        _.stream.push(arena.addPunct(ch, Spacing.Joint, Span.callSite()));
    }

    pub fn puncts(*_, arena: *TokenArena, chars: []const u8) {
        let i: usize = 0;
        while (i < chars.len) {
            const sp = if (i + 1 < chars.len) Spacing.Joint else Spacing.Alone;
            _.stream.push(arena.addPunct(chars[i], sp, Span.callSite()));
            i += 1;
        }
    }

    pub fn group(*_, arena: *TokenArena, delim: Delimiter, inner: StreamBuilder) {
        const gid = arena.addGroup(delim, inner.asTokens(), Span.callSite());
        _.stream.push(gid);
    }

    pub fn parenGroup(*_, arena: *TokenArena, inner: StreamBuilder) {
        _.group(arena, Delimiter.Parenthesis, inner);
    }

    pub fn braceGroup(*_, arena: *TokenArena, inner: StreamBuilder) {
        _.group(arena, Delimiter.Brace, inner);
    }

    pub fn bracketGroup(*_, arena: *TokenArena, inner: StreamBuilder) {
        _.group(arena, Delimiter.Bracket, inner);
    }

    pub fn litStr(*_, arena: *TokenArena, s: []const u8) {
        let buf = CpVec<u8>.withCapacity(s.len + 2);
        buf.push('"');
        let i: usize = 0;
        while (i < s.len) {
            const c = s[i];
            if (c == '"' || c == '\\') {
                buf.push('\\');
            }
            buf.push(c);
            i += 1;
        }
        buf.push('"');
        _.stream.push(arena.addLiteral(buf.asSlice(), Span.callSite()));
    }

    pub fn litUsize(*_, arena: *TokenArena, val: usize) {
        let buf = CpVec<u8>.new();
        appendUsize(*buf, val);
        _.stream.push(arena.addLiteral(buf.asSlice(), Span.callSite()));
    }

    pub fn litI64(*_, arena: *TokenArena, val: i64) {
        let buf = CpVec<u8>.new();
        appendI64(*buf, val);
        _.stream.push(arena.addLiteral(buf.asSlice(), Span.callSite()));
    }

    pub fn litBool(*_, arena: *TokenArena, val: bool) {
        if (val) {
            _.ident(arena, "true");
        } else {
            _.ident(arena, "false");
        }
    }

    pub fn lifetimeStr(*_, arena: *TokenArena, name: []const u8) {
        _.punctJoint(arena, '\'');
        _.ident(arena, name);
    }

    pub fn pushParsed(*_, arena: *TokenArena, src: []const u8): VirtueResult<bool> {
        const res = parseTokenStream(arena, src);
        if (!res.ok) {
            return VirtueResult<bool>.fail(VirtueError.pushParse(res.err.message));
        }
        _.stream.extend(res.value.asSlice());
        return VirtueResult<bool>.success(true);
    }
}
