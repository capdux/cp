// serde_tokenstream::serde_tokenstream — TokenDe deserializer for Rust proc-macro TokenStreams
const std = @import("std");
import { ErrorKind, InternalErrorState, SerdeTokenStreamError, Span } from "./error.cp";
import { Delimiter, Group, Ident, Literal, LiteralKind, Punct, TokenStream, TokenTree, tokenize } from "./token.cp";
import { OrderedMap, Value, decodeCharLiteral, decodeFloatLiteral, decodeIntLiteral, decodeStringLiteral } from "./value.cp";

/// Options controlling `TokenDe` deserialization behavior.
pub struct DeserializeOptions {
    pub allow_duplicate_keys: bool = false,
    pub allow_bare_flags: bool = true,
    pub require_exhausted: bool = true,
    pub default_span: Span = .{ .start = 0, .end = 0, .line = 1, .column = 1 },

    pub static fn defaults(): DeserializeOptions {
        return .{};
    }

    pub static fn spanned(sp: Span): DeserializeOptions {
        return .{ .default_span = sp };
    }
}

/// Cursor-based serde deserializer over a `TokenStream` (`serde_tokenstream::TokenDe`).
pub struct TokenDe {
    pub trees: []const TokenTree,
    pub pos: usize = 0,
    pub opts: DeserializeOptions,
    pub errors: InternalErrorState,

    pub static fn init(stream: *const TokenStream, opts: DeserializeOptions): TokenDe {
        return .{
            .trees = stream.trees.items,
            .pos = 0,
            .opts = opts,
            .errors = InternalErrorState.empty(),
        };
    }

    pub fn isAtEnd(): bool {
        return _.pos >= _.trees.len;
    }

    pub fn remaining(): usize {
        return if (_.pos <= _.trees.len) _.trees.len - _.pos else 0;
    }

    pub fn peek(): TokenTree? {
        if (_.pos >= _.trees.len) return null;
        return _.trees[_.pos];
    }

    pub fn peekAt(offset: usize): TokenTree? {
        if (_.pos + offset >= _.trees.len) return null;
        return _.trees[_.pos + offset];
    }

    pub fn next(*_): TokenTree? {
        if (_.pos >= _.trees.len) return null;
        const t = _.trees[_.pos];
        _.pos += 1;
        return t;
    }

    pub fn currentSpan(): Span {
        if (tt := _.peek()) return tt.span();
        return _.opts.default_span;
    }

    fn isPunct(tt: TokenTree, ch: u8): bool {
        return switch (tt) {
            .punct => |p| p.ch == ch,
            else => false,
        };
    }

    fn eatPunct(*_, ch: u8): bool {
        if (tt := _.peek()) {
            if (_.isPunct(tt, ch)) {
                _.pos += 1;
                return true;
            }
        }
        return false;
    }

    /// Parse a top-level attribute map (`a = 1, b = "hi", flag, nested { x = 2 }, list = [1, 2]`).
    pub fn deserializeMap(*_, allocator: std.mem.Allocator): !OrderedMap {
        let map = if (_.opts.allow_duplicate_keys) OrderedMap.initAllowDuplicates() else OrderedMap.init();
        errdefer map.deinit(allocator);

        while (!_.isAtEnd()) {
            const key_tt = _.next() orelse break;
            let key_name: []u8 = undefined;
            switch (key_tt) {
                .ident => |id| {
                    key_name = try unsafe { allocator.dupe(u8, id.name) };
                },
                .literal => |lit| {
                    if (lit.kind == .Str or lit.kind == .RawStr) {
                        key_name = try decodeStringLiteral(allocator, lit);
                    } else {
                        try _.errors.record(allocator, .Syntax, lit.span, "expected identifier or string key");
                        return SerdeTokenStreamError.ExpectedIdent;
                    }
                },
                else => {
                    try _.errors.record(allocator, .Syntax, key_tt.span(), "expected identifier key in map");
                    return SerdeTokenStreamError.ExpectedIdent;
                },
            }
            defer { unsafe { allocator.free(key_name); } }

            let val: Value = undefined;
            if (_.eatPunct('=')) {
                val = try _.deserializeValue(allocator);
            } else if (next_tt := _.peek()) {
                switch (next_tt) {
                    .group => |g| {
                        _.pos += 1;
                        val = try _.deserializeGroupValue(allocator, g);
                    },
                    .punct => |p| {
                        if (p.ch == ',' and _.opts.allow_bare_flags) {
                            val = .{ .bool_val = true };
                        } else {
                            try _.errors.record(allocator, .Syntax, p.span, "expected '=', group, or ',' after key");
                            return SerdeTokenStreamError.ExpectedEquals;
                        }
                    },
                    else => {
                        try _.errors.record(allocator, .Syntax, next_tt.span(), "expected '=' or group after key");
                        return SerdeTokenStreamError.ExpectedEquals;
                    },
                }
            } else if (_.opts.allow_bare_flags) {
                val = .{ .bool_val = true };
            } else {
                try _.errors.record(allocator, .Syntax, _.currentSpan(), "expected '=' after key");
                return SerdeTokenStreamError.ExpectedEquals;
            }
            errdefer val.deinit(allocator);

            map.insert(allocator, key_name, val) catch |e| {
                if (e == SerdeTokenStreamError.DuplicateKey) {
                    try _.errors.record(allocator, .DuplicateKey, key_tt.span(), "duplicate key in tokenstream map");
                }
                return e;
            };

            if (!_.isAtEnd()) {
                if (!_.eatPunct(',')) {
                    try _.errors.record(allocator, .Syntax, _.currentSpan(), "expected ',' between map entries");
                    return SerdeTokenStreamError.ExpectedComma;
                }
            }
        }

        return map;
    }

    /// Deserialize a delimited `Group` into a `Value` (Brace -> Map, Bracket -> Seq, Paren -> Seq or Map).
    pub fn deserializeGroupValue(*_, allocator: std.mem.Allocator, group: Group): !Value {
        let sub_de = TokenDe.init(&group.stream, _.opts);
        defer sub_de.deinit(allocator);

        switch (group.delimiter) {
            .Brace => {
                const m = try sub_de.deserializeMap(allocator);
                return .{ .map = m };
            },
            .Bracket => {
                const seq = try sub_de.deserializeSeq(allocator);
                return .{ .seq = seq };
            },
            .Parenthesis => {
                if (sub_de.looksLikeMap()) {
                    const m = try sub_de.deserializeMap(allocator);
                    return .{ .map = m };
                }
                const seq = try sub_de.deserializeSeq(allocator);
                return .{ .seq = seq };
            },
            .None => {
                if (sub_de.isAtEnd()) return .unit;
                return try sub_de.deserializeValue(allocator);
            },
        }
    }

    /// Heuristic matching `serde_tokenstream`: inspect if a parenthesized group starts with `ident =` or `ident { ... }`.
    pub fn looksLikeMap(): bool {
        if (_.remaining() < 2) return false;
        const first = _.trees[_.pos];
        const second = _.trees[_.pos + 1];
        const first_is_ident = switch (first) {
            .ident => true,
            else => false,
        };
        if (!first_is_ident) return false;
        return switch (second) {
            .punct => |p| p.ch == '=',
            .group => |g| g.delimiter == .Brace or g.delimiter == .Parenthesis,
            else => false,
        };
    }

    /// Deserialize a comma-separated sequence of values (`[1, 2, 3]` or `(a, b)`).
    pub fn deserializeSeq(*_, allocator: std.mem.Allocator): !std.ArrayList(Value) {
        let items: std.ArrayList(Value) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < items.items.len) : (i += 1) items.items[i].deinit(allocator);
            items.deinit(allocator);
        }

        while (!_.isAtEnd()) {
            const v = try _.deserializeValue(allocator);
            try items.append(allocator, v);
            if (!_.isAtEnd()) {
                if (!_.eatPunct(',')) {
                    try _.errors.record(allocator, .Syntax, _.currentSpan(), "expected ',' between sequence items");
                    return SerdeTokenStreamError.ExpectedComma;
                }
            }
        }
        return items;
    }

    /// Deserialize a single value expression (bool, signed/unsigned int, float, char, string, bytes, ident, group).
    pub fn deserializeValue(*_, allocator: std.mem.Allocator): !Value {
        const tt = _.next() orelse {
            try _.errors.record(allocator, .Syntax, _.currentSpan(), "unexpected end of token stream");
            return SerdeTokenStreamError.UnexpectedEndOfInput;
        };

        switch (tt) {
            .punct => |p| {
                if (p.ch == '-') {
                    const num_tt = _.next() orelse return SerdeTokenStreamError.UnexpectedEndOfInput;
                    switch (num_tt) {
                        .literal => |lit| {
                            if (lit.kind == .Int) {
                                const iv = try decodeIntLiteral(allocator, lit.raw, true);
                                return .{ .int_val = iv };
                            } else if (lit.kind == .Float) {
                                const fv = try decodeFloatLiteral(allocator, lit.raw, true);
                                return .{ .float_val = fv };
                            }
                            return SerdeTokenStreamError.InvalidLiteral;
                        },
                        else => return SerdeTokenStreamError.UnexpectedToken,
                    }
                }
                return SerdeTokenStreamError.UnexpectedToken;
            },
            .literal => |lit| {
                switch (lit.kind) {
                    .Int => {
                        const iv = try decodeIntLiteral(allocator, lit.raw, false);
                        return .{ .int_val = iv };
                    },
                    .Float => {
                        const fv = try decodeFloatLiteral(allocator, lit.raw, false);
                        return .{ .float_val = fv };
                    },
                    .Str, .RawStr => {
                        const s = try decodeStringLiteral(allocator, lit);
                        return .{ .string_val = s };
                    },
                    .ByteStr => {
                        const b = try decodeStringLiteral(allocator, lit);
                        return .{ .bytes_val = b };
                    },
                    .Char, .ByteChar => {
                        const ch = try decodeCharLiteral(lit);
                        return .{ .char_val = ch };
                    },
                }
            },
            .ident => |id| {
                if (std.mem.eql(u8, id.name, "true")) return .{ .bool_val = true };
                if (std.mem.eql(u8, id.name, "false")) return .{ .bool_val = false };
                if (std.mem.eql(u8, id.name, "None") or std.mem.eql(u8, id.name, "null")) return .unit;

                // Check for path-like or enum variant syntax: `Ident(args)` or `Ident { fields }`
                if (next_tt := _.peek()) {
                    switch (next_tt) {
                        .group => |g| {
                            _.pos += 1;
                            let variant_map = OrderedMap.init();
                            errdefer variant_map.deinit(allocator);
                            const inner_val = try _.deserializeGroupValue(allocator, g);
                            try variant_map.insert(allocator, id.name, inner_val);
                            return .{ .map = variant_map };
                        },
                        else => {},
                    }
                }
                return .{ .string_val = try unsafe { allocator.dupe(u8, id.name) } };
            },
            .group => |g| {
                return try _.deserializeGroupValue(allocator, g);
            },
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.errors.deinit(allocator);
    }
}

/// Deserialize a `TokenStream` into an `OrderedMap` of attribute key-value pairs
/// (`serde_tokenstream::from_tokenstream`).
pub fn fromTokenStream(allocator: std.mem.Allocator, stream: *const TokenStream): !OrderedMap {
    let de = TokenDe.init(stream, DeserializeOptions.defaults());
    defer de.deinit(allocator);
    const map = try de.deserializeMap(allocator);
    if (!de.isAtEnd()) return SerdeTokenStreamError.TrailingTokens;
    return map;
}

/// Deserialize a `TokenStream` with an explicit fallback `Span`
/// (`serde_tokenstream::from_tokenstream_spanned`).
pub fn fromTokenStreamSpanned(allocator: std.mem.Allocator, stream: *const TokenStream, span: Span): !OrderedMap {
    let de = TokenDe.init(stream, DeserializeOptions.spanned(span));
    defer de.deinit(allocator);
    const map = try de.deserializeMap(allocator);
    if (!de.isAtEnd()) return SerdeTokenStreamError.TrailingTokens;
    return map;
}

/// Convenience helper: tokenize a raw attribute string and deserialize it into an `OrderedMap`.
pub fn fromStr(allocator: std.mem.Allocator, input: []const u8): !OrderedMap {
    let ts = try tokenize(allocator, input);
    defer ts.deinit(allocator);
    return try fromTokenStream(allocator, &ts);
}

/// Validate that all required keys exist in a deserialized `OrderedMap`, and optionally reject unknown keys.
pub fn validateSchema(map: *const OrderedMap, required: []const []const u8, allowed: []const []const u8): !void {
    for (req of required) {
        if (!map.containsKey(req)) return SerdeTokenStreamError.MissingField;
    }
    if (allowed.len > 0) {
        for (entry of map.entries.items) {
            let ok = false;
            for (a of allowed) {
                if (std.mem.eql(u8, entry.key, a)) {
                    ok = true;
                    break;
                }
            }
            if (!ok) return SerdeTokenStreamError.UnknownField;
        }
    }
}
