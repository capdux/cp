// packages/chumsky/src/stream.cp — Streaming & token-stream input adapters (chumsky::stream)
// Faithful port of chumsky@0.14.2 src/stream.rs: Stream, IterStream, BoxedStream, TokenStream.

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { SpannedToken, Input } from "./input.cp";

/// Generic token kind tag for lexed token streams.
pub enum TokenKind {
    Ident,
    Int,
    Float,
    Str,
    Char,
    Punct,
    Keyword,
    Whitespace,
    Newline,
    Comment,
    Custom,
    Eof,
}

/// Rich token carrying kind, lexeme slice, span, and optional numeric tag.
pub struct Token {
    kind: TokenKind = .Custom,
    tag: u32 = 0,
    lexeme: string = "",
    span: SimpleSpan = SimpleSpan{},

    static fn init(kind: TokenKind, lexeme: string, span: SimpleSpan): Token {
        return Token{
            kind: kind,
            tag: 0,
            lexeme: lexeme,
            span: span,
        };
    }

    static fn withTag(kind: TokenKind, tag: u32, lexeme: string, span: SimpleSpan): Token {
        return Token{
            kind: kind,
            tag: tag,
            lexeme: lexeme,
            span: span,
        };
    }

    fn toSpannedToken(): SpannedToken {
        return SpannedToken.init(_.tag, _.lexeme, _.span);
    }

    fn eq(other: Token): bool {
        return _.kind == other.kind && _.tag == other.tag && _.span.eq(other.span) && std.mem.eql(u8, _.lexeme, other.lexeme);
    }
}

/// Buffered, growable token stream mirroring `chumsky::stream::Stream<I>`.
/// Collects tokens on demand or from a slice and exposes them as a `chumsky::Input`.
pub struct Stream {
    tokens: std.ArrayListUnmanaged(SpannedToken) = .empty,
    eoi_span: SimpleSpan = SimpleSpan{},
    position: usize = 0,

    static fn init(): Stream {
        return Stream{
            tokens: .empty,
            eoi_span: SimpleSpan{},
            position: 0,
        };
    }

    static fn fromSlice(alloc: std.mem.Allocator, items: []const SpannedToken, eoi: SimpleSpan): Stream! {
        let s = Stream{
            tokens: .empty,
            eoi_span: eoi,
            position: 0,
        };
        try s.tokens.appendSlice(alloc, items);
        return s;
    }

    static fn fromRichTokens(alloc: std.mem.Allocator, items: []const Token, eoi: SimpleSpan): Stream! {
        let s = Stream{
            tokens: .empty,
            eoi_span: eoi,
            position: 0,
        };
        errdefer s.tokens.deinit(alloc);
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            try s.tokens.append(alloc, items[i].toSpannedToken());
        }
        return s;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.tokens.deinit(alloc);
    }

    fn push(*_, alloc: std.mem.Allocator, tok: SpannedToken)! {
        try _.tokens.append(alloc, tok);
        if (tok.span.end > _.eoi_span.end) {
            _.eoi_span = SimpleSpan.splatWithContext(tok.span.context, tok.span.end);
        }
    }

    fn len(): usize {
        return _.tokens.items.len;
    }

    fn isEmpty(): bool {
        return _.tokens.items.len == 0;
    }

    fn peek(): SpannedToken? {
        if (_.position >= _.tokens.items.len) return null;
        return _.tokens.items[_.position];
    }

    fn next(*_): SpannedToken? {
        if (_.position >= _.tokens.items.len) return null;
        const t = _.tokens.items[_.position];
        _.position += 1;
        return t;
    }

    fn reset(*_) {
        _.position = 0;
    }

    fn remaining(): usize {
        if (_.position >= _.tokens.items.len) return 0;
        return _.tokens.items.len - _.position;
    }

    /// Convert this stream into a `chumsky::Input` suitable for parsing.
    fn asInput(): Input {
        return Input.fromTokens(_.tokens.items, _.eoi_span);
    }

    /// Map spans of all tokens in this stream by adding `delta` bytes and setting `ctx_id`.
    fn remapSpans(*_, delta: usize, ctx_id: usize) {
        let i: usize = 0;
        while (i < _.tokens.items.len) : (i += 1) {
            _.tokens.items[i].span = _.tokens.items[i].span.shift(delta).withContext(ctx_id);
        }
        _.eoi_span = _.eoi_span.shift(delta).withContext(ctx_id);
    }
}

/// Callback-driven lazy iterator stream (mirrors `chumsky::stream::IterStream` / `BoxedStream`).
pub struct IterStream {
    ctx: *!?,
    next_fn: fn (*!?) SpannedToken?,
    buffer: std.ArrayListUnmanaged(SpannedToken) = .empty,
    exhausted: bool = false,
    eoi_span: SimpleSpan = SimpleSpan{},

    static fn init(ctx: *!?, next_fn: fn (*!?) SpannedToken?, eoi_span: SimpleSpan): IterStream {
        return IterStream{
            ctx: ctx,
            next_fn: next_fn,
            buffer: .empty,
            exhausted: false,
            eoi_span: eoi_span,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.buffer.deinit(alloc);
    }

    /// Pull up to `limit` additional tokens into the internal buffer.
    fn pull(*_, alloc: std.mem.Allocator, limit: usize): usize! {
        let pulled: usize = 0;
        while (!_.exhausted && pulled < limit) {
            if (tok := _.next_fn(_.ctx)) {
                try _.buffer.append(alloc, tok);
                if (tok.span.end > _.eoi_span.end) {
                    _.eoi_span = SimpleSpan.splatWithContext(tok.span.context, tok.span.end);
                }
                pulled += 1;
            } else {
                _.exhausted = true;
            }
        }
        return pulled;
    }

    /// Drain all remaining tokens from the producer into the buffer.
    fn drainAll(*_, alloc: std.mem.Allocator): usize! {
        let total: usize = 0;
        while (!_.exhausted) {
            if (tok := _.next_fn(_.ctx)) {
                try _.buffer.append(alloc, tok);
                if (tok.span.end > _.eoi_span.end) {
                    _.eoi_span = SimpleSpan.splatWithContext(tok.span.context, tok.span.end);
                }
                total += 1;
            } else {
                _.exhausted = true;
            }
        }
        return total;
    }

    fn bufferedLen(): usize {
        return _.buffer.items.len;
    }

    fn isExhausted(): bool {
        return _.exhausted;
    }

    fn asInput(): Input {
        return Input.fromTokens(_.buffer.items, _.eoi_span);
    }
}

/// Chunked byte stream for incremental feeding from network/file chunks.
pub struct ChunkedStream {
    chunks: std.ArrayListUnmanaged([]const u8) = .empty,
    flat: std.ArrayListUnmanaged(u8) = .empty,
    dirty: bool = false,
    context_id: usize = 0,

    static fn init(): ChunkedStream {
        return ChunkedStream{};
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.chunks.deinit(alloc);
        _.flat.deinit(alloc);
    }

    fn pushChunk(*_, alloc: std.mem.Allocator, chunk: []const u8)! {
        try _.chunks.append(alloc, chunk);
        _.dirty = true;
    }

    fn chunkCount(): usize {
        return _.chunks.items.len;
    }

    fn totalBytes(): usize {
        let sum: usize = 0;
        let i: usize = 0;
        while (i < _.chunks.items.len) : (i += 1) {
            sum += _.chunks.items[i].len;
        }
        return sum;
    }

    /// Materialize all chunks into a contiguous buffer and return a `chumsky::Input`.
    fn materialize(*_, alloc: std.mem.Allocator): Input! {
        if (_.dirty) {
            _.flat.clearRetainingCapacity();
            let i: usize = 0;
            while (i < _.chunks.items.len) : (i += 1) {
                try _.flat.appendSlice(alloc, _.chunks.items[i]);
            }
            _.dirty = false;
        }
        return Input.fromStrWithContext(_.flat.items, _.context_id);
    }
}
