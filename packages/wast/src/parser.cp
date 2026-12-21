// Recursive-descent S-expression parser framework (`ParseBuffer`, `Cursor`, `Parser`).
// Ported from crates.io/wast@264.0.0 src/parser.rs.

import { Span, WastError, ErrorKind } from "./error.cp";
import {
    Token,
    TokenKind,
    Id,
    Index,
    NameAnnotation,
    Float32,
    Float64,
    MemArg,
    Ordering,
    parseWatU64,
    parseWatI64,
    parseWatU32,
    parseWatI32,
    parseWatI8,
    parseWatI16,
    parseWatF32,
    parseWatF64,
    unescapeWatString,
    isValidUtf8,
} from "./token.cp";
import { Lexer } from "./lexer.cp";
import { AnnotationRegistry, ANN_NAME } from "./annotation.cp";

const std = @import("std");

/// Maximum S-expression nesting depth allowed before returning `error.TooDeep`.
pub const DEFAULT_MAX_DEPTH: usize = 1000;

/// Owned token buffer produced by lexing a WAT/WAST source string.
pub struct ParseBuffer {
    pub alloc: std.mem.Allocator,
    pub input: []const u8,
    pub tokens: std.ArrayListUnmanaged(Token),
    pub annotations: AnnotationRegistry,
    pub last_error: WastError?,
    pub owned_strings: std.ArrayListUnmanaged([]u8),

    /// Lexes `input` into a `ParseBuffer` ready for parsing.
    pub static fn init(alloc: std.mem.Allocator, input: []const u8): ParseBuffer! {
        let lex = Lexer.init(input);
        const tokens = lex.tokenizeNonTrivia(alloc) catch |e| {
            return e;
        };
        let anns = AnnotationRegistry.init();
        errdefer anns.deinit(alloc);
        try anns.registerStandard(alloc);
        return ParseBuffer {
            alloc: alloc,
            input: input,
            tokens: tokens,
            annotations: anns,
            last_error: null,
            owned_strings: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.tokens.deinit(_.alloc);
        _.annotations.deinit(_.alloc);
        for (s of _.owned_strings.items) {
            unsafe { _.alloc.free(s); }
        }
        _.owned_strings.deinit(_.alloc);
        if (_.last_error != null) {
            _.last_error.?.deinit(_.alloc);
            _.last_error = null;
        }
    }

    pub fn trackString(*_, s: []u8): []const u8! {
        try _.owned_strings.append(_.alloc, s);
        return s;
    }

    pub fn tokenCount(): usize {
        return _.tokens.items.len;
    }

    pub fn tokenAt(idx: usize): Token {
        return _.tokens.items[idx];
    }

    pub fn tokenSrc(idx: usize): []const u8 {
        return _.tokens.items[idx].src(_.input);
    }

    /// Creates a top-level `Parser` covering the entire token buffer.
    pub fn parser(*_): Parser {
        return Parser.init(_, 0, _.tokens.items.len, 0);
    }
}

/// Immutable lookahead cursor into a `ParseBuffer`.
pub struct Cursor {
    pub buf: *const ParseBuffer,
    pub pos: usize,
    pub end: usize,

    pub static fn init(buf: *const ParseBuffer, pos: usize, end: usize): Cursor {
        return Cursor { buf: buf, pos: pos, end: end };
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.end;
    }

    pub fn curSpan(): Span {
        if (_.pos < _.end) {
            return _.buf.tokens.items[_.pos].span();
        }
        return Span.fromOffset(_.buf.input.len);
    }

    pub fn peek(): Token? {
        if (_.pos >= _.end) return null;
        return _.buf.tokens.items[_.pos];
    }

    pub fn peekAt(offset: usize): Token? {
        if (_.pos + offset >= _.end) return null;
        return _.buf.tokens.items[_.pos + offset];
    }

    pub fn advance(n: usize): Cursor {
        const next_pos = if (_.pos + n <= _.end) _.pos + n else _.end;
        return Cursor { buf: _.buf, pos: next_pos, end: _.end };
    }

    pub fn keyword(): ([]const u8)? {
        if (tok := _.peek()) {
            if (tok.kind == TokenKind.Keyword) {
                return tok.src(_.buf.input);
            }
        }
        return null;
    }

    pub fn id(): ([]const u8)? {
        if (tok := _.peek()) {
            if (tok.kind == TokenKind.Id) {
                const raw = tok.src(_.buf.input);
                if (raw.len > 1) return raw[1..];
            }
        }
        return null;
    }

    pub fn isLParen(): bool {
        if (tok := _.peek()) {
            return tok.kind == TokenKind.LParen;
        }
        return false;
    }

    pub fn isRParen(): bool {
        if (tok := _.peek()) {
            return tok.kind == TokenKind.RParen;
        }
        return false;
    }
}

/// Recursive-descent WAT/WAST parser with bounded S-expression sub-scopes and lookahead.
pub struct Parser {
    pub buf: *ParseBuffer,
    pub pos: usize,
    pub end: usize,
    pub depth: usize,
    pub max_depth: usize,

    pub static fn init(buf: *ParseBuffer, start: usize, end: usize, depth: usize): Parser {
        return Parser {
            buf: buf,
            pos: start,
            end: end,
            depth: depth,
            max_depth: DEFAULT_MAX_DEPTH,
        };
    }

    pub fn alloc(): std.mem.Allocator {
        return _.buf.alloc;
    }

    /// Skips any unregistered `(@unknown ...)` annotation S-expressions at the current position.
    pub fn skipUnregisteredAnnotations(*_): void! {
        while (_.pos + 1 < _.end) {
            const t0 = _.buf.tokens.items[_.pos];
            const t1 = _.buf.tokens.items[_.pos + 1];
            if (t0.kind == TokenKind.LParen && t1.kind == TokenKind.Annotation) {
                const raw_ann = t1.src(_.buf.input);
                const ann_name = if (raw_ann.len > 1) raw_ann[1..] else "";
                if (!_.buf.annotations.isRegistered(ann_name)) {
                    try _.skipBalanced();
                    continue;
                }
            }
            break;
        }
    }

    pub fn isEmpty(*_): bool {
        _.skipUnregisteredAnnotations() catch {};
        return _.pos >= _.end;
    }

    pub fn curSpan(): Span {
        if (_.pos < _.end) {
            return _.buf.tokens.items[_.pos].span();
        }
        if (_.end > 0 && _.end <= _.buf.tokens.items.len) {
            return _.buf.tokens.items[_.end - 1].span();
        }
        return Span.fromOffset(_.buf.input.len);
    }

    pub fn prevSpan(): Span {
        if (_.pos > 0 && _.pos - 1 < _.buf.tokens.items.len) {
            return _.buf.tokens.items[_.pos - 1].span();
        }
        return Span.zero();
    }

    pub fn cursor(): Cursor {
        return Cursor.init(_.buf, _.pos, _.end);
    }

    pub fn fail(*_, msg: []const u8) {
        _.buf.last_error = WastError.parse(_.curSpan(), _.buf.input, msg);
    }

    pub fn failAt(*_, span: Span, msg: []const u8) {
        _.buf.last_error = WastError.parse(span, _.buf.input, msg);
    }

    // -------------------------------------------------------------------------
    // Lookahead predicates
    // -------------------------------------------------------------------------

    pub fn peekToken(*_): Token? {
        _.skipUnregisteredAnnotations() catch {};
        if (_.pos >= _.end) return null;
        return _.buf.tokens.items[_.pos];
    }

    pub fn peekTokenAt(*_, offset: usize): Token? {
        _.skipUnregisteredAnnotations() catch {};
        if (_.pos + offset >= _.end) return null;
        return _.buf.tokens.items[_.pos + offset];
    }

    pub fn peekLParen(*_): bool {
        if (t := _.peekToken()) return t.kind == TokenKind.LParen;
        return false;
    }

    pub fn peekRParen(*_): bool {
        if (t := _.peekToken()) return t.kind == TokenKind.RParen;
        return false;
    }

    pub fn peekId(*_): bool {
        if (t := _.peekToken()) return t.kind == TokenKind.Id;
        return false;
    }

    pub fn peekString(*_): bool {
        if (t := _.peekToken()) return t.kind == TokenKind.String;
        return false;
    }

    pub fn peekInteger(*_): bool {
        if (t := _.peekToken()) return t.kind == TokenKind.Integer;
        return false;
    }

    pub fn peekFloat(*_): bool {
        if (t := _.peekToken()) return t.kind == TokenKind.Float || t.kind == TokenKind.Integer;
        return false;
    }

    pub fn peekIndex(*_): bool {
        if (t := _.peekToken()) {
            return t.kind == TokenKind.Id || t.kind == TokenKind.Integer;
        }
        return false;
    }

    pub fn peekAnyKeyword(*_): ([]const u8)? {
        if (t := _.peekToken()) {
            if (t.kind == TokenKind.Keyword) return t.src(_.buf.input);
        }
        return null;
    }

    pub fn peekKeyword(*_, kw: []const u8): bool {
        if (s := _.peekAnyKeyword()) {
            return std.mem.eql(u8, s, kw);
        }
        return false;
    }

    pub fn peek2AnyKeyword(*_): ([]const u8)? {
        if (t := _.peekTokenAt(1)) {
            if (t.kind == TokenKind.Keyword) return t.src(_.buf.input);
        }
        return null;
    }

    pub fn peek2Keyword(*_, kw: []const u8): bool {
        if (!_.peekLParen()) return false;
        if (s := _.peek2AnyKeyword()) {
            return std.mem.eql(u8, s, kw);
        }
        return false;
    }

    pub fn peek2Annotation(*_, name: []const u8): bool {
        if (!_.peekLParen()) return false;
        if (t := _.peekTokenAt(1)) {
            if (t.kind == TokenKind.Annotation) {
                const raw = t.src(_.buf.input);
                if (raw.len > 1 && std.mem.eql(u8, raw[1..], name)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn peek2AnyAnnotation(*_): ([]const u8)? {
        if (!_.peekLParen()) return null;
        if (t := _.peekTokenAt(1)) {
            if (t.kind == TokenKind.Annotation) {
                const raw = t.src(_.buf.input);
                if (raw.len > 1) return raw[1..];
            }
        }
        return null;
    }

    pub fn peek3Keyword(*_, kw: []const u8): bool {
        if (t := _.peekTokenAt(2)) {
            if (t.kind == TokenKind.Keyword) {
                return std.mem.eql(u8, t.src(_.buf.input), kw);
            }
        }
        return false;
    }

    pub fn peekAnnotation(*_, name: []const u8): bool {
        if (t := _.peekToken()) {
            if (t.kind == TokenKind.Annotation) {
                const raw = t.src(_.buf.input);
                return raw.len > 1 && std.mem.eql(u8, raw[1..], name);
            }
        }
        return false;
    }

    // -------------------------------------------------------------------------
    // Token consumption
    // -------------------------------------------------------------------------

    pub fn parseAnyKeyword(*_): []const u8! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) {
            _.fail("unexpected end of input, expected keyword");
            return error.UnexpectedEof;
        }
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Keyword) {
            _.fail("expected keyword");
            return error.UnexpectedToken;
        }
        _.pos += 1;
        return t.src(_.buf.input);
    }

    pub fn parseKeyword(*_, kw: []const u8): Span! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) {
            _.fail("unexpected end of input, expected keyword");
            return error.UnexpectedEof;
        }
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Keyword || !std.mem.eql(u8, t.src(_.buf.input), kw)) {
            _.fail("unexpected token, expected specific keyword");
            return error.UnexpectedToken;
        }
        _.pos += 1;
        return t.span();
    }

    pub fn tryParseKeyword(*_, kw: []const u8): bool {
        if (_.peekKeyword(kw)) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    pub fn parseAnnotation(*_): []const u8! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) {
            _.fail("unexpected end of input, expected annotation");
            return error.UnexpectedEof;
        }
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Annotation) {
            _.fail("expected annotation");
            return error.UnexpectedToken;
        }
        _.pos += 1;
        const raw = t.src(_.buf.input);
        return if (raw.len > 1) raw[1..] else "";
    }

    pub fn parseId(*_): Id! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) {
            _.fail("unexpected end of input, expected identifier");
            return error.UnexpectedEof;
        }
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Id) {
            _.fail("expected identifier starting with '$'");
            return error.UnexpectedToken;
        }
        _.pos += 1;
        const raw = t.src(_.buf.input);
        if (raw.len >= 2 && raw[1] == '"') {
            const unesc = try unescapeWatString(_.buf.alloc, raw[1..]);
            const tracked = try _.buf.trackString(unesc);
            return Id.init(tracked, t.span());
        }
        return Id.init(raw[1..], t.span());
    }

    pub fn tryParseId(*_): Id?! {
        if (!_.peekId()) return null;
        return try _.parseId();
    }

    pub fn parseIndex(*_): Index! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) {
            _.fail("unexpected end of input, expected index");
            return error.UnexpectedEof;
        }
        const t = _.buf.tokens.items[_.pos];
        if (t.kind == TokenKind.Id) {
            const id = try _.parseId();
            return Index.fromId(id);
        }
        if (t.kind == TokenKind.Integer) {
            const val = parseWatU32(t.src(_.buf.input)) catch |e| {
                _.fail("invalid u32 index");
                return e;
            };
            _.pos += 1;
            return Index.fromNum(val, t.span());
        }
        _.fail("expected numeric index or $id");
        return error.UnexpectedToken;
    }

    pub fn tryParseIndex(*_): Index?! {
        if (!_.peekIndex()) return null;
        return try _.parseIndex();
    }

    /// Parses a WAT string literal, returning raw unescaped bytes (tracked by ParseBuffer).
    pub fn parseStringBytes(*_): []const u8! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) {
            _.fail("unexpected end of input, expected string");
            return error.UnexpectedEof;
        }
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.String) {
            _.fail("expected string literal");
            return error.UnexpectedToken;
        }
        _.pos += 1;
        const raw = t.src(_.buf.input);
        const unesc = try unescapeWatString(_.buf.alloc, raw);
        return try _.buf.trackString(unesc);
    }

    /// Parses a WAT string literal and validates that it is valid UTF-8.
    pub fn parseString(*_): []const u8! {
        const bytes = try _.parseStringBytes();
        if (!isValidUtf8(bytes)) {
            _.fail("string literal is not valid UTF-8");
            return error.InvalidUtf8;
        }
        return bytes;
    }

    pub fn parseU32(*_): u32! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) return error.UnexpectedEof;
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Integer) {
            _.fail("expected u32 integer");
            return error.UnexpectedToken;
        }
        const val = parseWatU32(t.src(_.buf.input)) catch |e| {
            _.fail("invalid u32 integer");
            return e;
        };
        _.pos += 1;
        return val;
    }

    pub fn parseI32(*_): i32! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) return error.UnexpectedEof;
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Integer) {
            _.fail("expected i32 integer");
            return error.UnexpectedToken;
        }
        const val = parseWatI32(t.src(_.buf.input), true) catch |e| {
            _.fail("invalid i32 integer");
            return e;
        };
        _.pos += 1;
        return val;
    }

    pub fn parseU64(*_): u64! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) return error.UnexpectedEof;
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Integer) {
            _.fail("expected u64 integer");
            return error.UnexpectedToken;
        }
        const val = parseWatU64(t.src(_.buf.input)) catch |e| {
            _.fail("invalid u64 integer");
            return e;
        };
        _.pos += 1;
        return val;
    }

    pub fn parseI64(*_): i64! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) return error.UnexpectedEof;
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Integer) {
            _.fail("expected i64 integer");
            return error.UnexpectedToken;
        }
        const val = parseWatI64(t.src(_.buf.input), true) catch |e| {
            _.fail("invalid i64 integer");
            return e;
        };
        _.pos += 1;
        return val;
    }

    pub fn parseU8(*_): u8! {
        const v = try _.parseU32();
        if (v > 255) return error.Overflow;
        return @as(u8, @intCast(v));
    }

    pub fn parseI8(*_): u8! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) return error.UnexpectedEof;
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Integer) return error.UnexpectedToken;
        const val = try parseWatI8(t.src(_.buf.input));
        _.pos += 1;
        return val;
    }

    pub fn parseI16(*_): u16! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) return error.UnexpectedEof;
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Integer) return error.UnexpectedToken;
        const val = try parseWatI16(t.src(_.buf.input));
        _.pos += 1;
        return val;
    }

    pub fn parseF32(*_): Float32! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) return error.UnexpectedEof;
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Float && t.kind != TokenKind.Integer) {
            _.fail("expected f32 literal");
            return error.UnexpectedToken;
        }
        const val = parseWatF32(t.src(_.buf.input)) catch |e| {
            _.fail("invalid f32 literal");
            return e;
        };
        _.pos += 1;
        return val;
    }

    pub fn parseF64(*_): Float64! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) return error.UnexpectedEof;
        const t = _.buf.tokens.items[_.pos];
        if (t.kind != TokenKind.Float && t.kind != TokenKind.Integer) {
            _.fail("expected f64 literal");
            return error.UnexpectedToken;
        }
        const val = parseWatF64(t.src(_.buf.input)) catch |e| {
            _.fail("invalid f64 literal");
            return e;
        };
        _.pos += 1;
        return val;
    }

    /// Consumes a parenthesized S-expression `(...)` and returns a sub-parser scoped strictly to its interior.
    /// Advances `_.pos` past the matching `)`.
    pub fn enterParens(*_): Parser! {
        try _.skipUnregisteredAnnotations();
        if (_.pos >= _.end) {
            _.fail("unexpected end of input, expected '('");
            return error.UnexpectedEof;
        }
        if (_.depth >= _.max_depth) {
            _.fail("maximum S-expression nesting depth exceeded");
            return error.TooDeep;
        }
        if (_.buf.tokens.items[_.pos].kind != TokenKind.LParen) {
            _.fail("expected '('");
            return error.UnexpectedToken;
        }
        const inner_start = _.pos + 1;
        let scan: usize = inner_start;
        let nesting: usize = 1;
        while (scan < _.end && nesting > 0) {
            const k = _.buf.tokens.items[scan].kind;
            if (k == TokenKind.LParen) {
                nesting += 1;
            } else if (k == TokenKind.RParen) {
                nesting -= 1;
                if (nesting == 0) break;
            }
            scan += 1;
        }
        if (nesting != 0) {
            _.fail("unclosed '('");
            return error.UnexpectedEof;
        }
        const inner_end = scan;
        _.pos = scan + 1; // advance past matching `)`
        return Parser.init(_.buf, inner_start, inner_end, _.depth + 1);
    }

    /// Verifies that a sub-parser has consumed all tokens within its parenthesized scope.
    pub fn expectEmpty(*_): void! {
        try _.skipUnregisteredAnnotations();
        if (_.pos < _.end) {
            _.fail("extra tokens remaining in parenthesized expression");
            return error.UnexpectedToken;
        }
    }

    /// Parses an optional `(@name "...")` annotation.
    pub fn tryParseNameAnnotation(*_): NameAnnotation?! {
        if (!_.peek2Annotation(ANN_NAME)) return null;
        let sub = try _.enterParens();
        const span = sub.curSpan();
        * = try sub.parseAnnotation();
        const name = try sub.parseString();
        try sub.expectEmpty();
        return NameAnnotation.init(name, span);
    }

    /// Parses a memory access argument (`[memory_index] [offset=N] [align=N]`).
    pub fn parseMemArg(*_, natural_align: u64): MemArg! {
        let arg = MemArg.default(natural_align, _.curSpan());
        // Optional explicit memory index before offset=/align=
        if (_.peekIndex()) {
            arg.memory = try _.parseIndex();
            arg.has_explicit_memory = true;
        }
        if (kw := _.peekAnyKeyword()) {
            if (std.mem.startsWith(u8, kw, "offset=")) {
                const val = try parseWatU64(kw[7..]);
                arg.offset = val;
                _.pos += 1;
            }
        }
        if (kw := _.peekAnyKeyword()) {
            if (std.mem.startsWith(u8, kw, "align=")) {
                const val = try parseWatU64(kw[6..]);
                if (val == 0 || (val & (val - 1)) != 0) {
                    _.fail("alignment must be a power of two");
                    return error.InvalidNumber;
                }
                arg.align_val = val;
                _.pos += 1;
            }
        }
        return arg;
    }

    /// Parses an optional atomic memory ordering (`seqcst` or `acqrel`).
    pub fn parseOrdering(*_): Ordering {
        if (_.tryParseKeyword("seqcst")) return Ordering.SeqCst;
        if (_.tryParseKeyword("acqrel")) return Ordering.AcqRel;
        return Ordering.SeqCst;
    }

    /// Skips a single token or an entire balanced `(...)` S-expression.
    pub fn skipBalanced(*_): void! {
        if (_.pos >= _.end) return;
        if (_.buf.tokens.items[_.pos].kind == TokenKind.LParen) {
            let sub = try _.enterParens();
            * = sub;
        } else {
            _.pos += 1;
        }
    }
}
