// serde_tokenstream::ibidem — TokenStreamWrapper, ParseWrapper<P>, and lightweight syn-style parsers
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { SerdeTokenStreamError, Span } from "./error.cp";
import { Delimiter, Ident, TokenStream, TokenTree, tokenize } from "./token.cp";

/// Wrapper allowing arbitrary unparsed `TokenStream` values inside deserialized structs
/// (`serde_tokenstream::TokenStreamWrapper`).
pub struct TokenStreamWrapper {
    pub inner: TokenStream,

    pub static fn init(stream: TokenStream): TokenStreamWrapper {
        return .{ .inner = stream };
    }

    pub static fn fromStr(allocator: std.mem.Allocator, src: []const u8): !TokenStreamWrapper {
        return .{ .inner = try tokenize(allocator, src) };
    }

    pub fn intoInner(*_): TokenStream {
        const res = _.inner;
        _.inner = TokenStream.empty();
        return res;
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try _.inner.toString(allocator);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.inner.deinit(allocator);
    }
}

/// Parsed Rust path representation (`a::b::c`) for `ParseWrapper<syn::Path>`.
pub struct ParsedPath {
    pub leading_colon: bool,
    pub segments: std.ArrayList([]u8),
    pub span: Span,

    pub static fn parse(allocator: std.mem.Allocator, stream: *const TokenStream): !ParsedPath {
        const trees = stream.trees.items;
        if (trees.len == 0) return SerdeTokenStreamError.UnexpectedEndOfInput;

        let idx: usize = 0;
        let leading_colon = false;
        if (trees.len >= 2) {
            const p0 = switch (trees[0]) {
                .punct => |p| p.ch == ':',
                else => false,
            };
            const p1 = switch (trees[1]) {
                .punct => |p| p.ch == ':',
                else => false,
            };
            if (p0 and p1) {
                leading_colon = true;
                idx = 2;
            }
        }

        let segs = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (s of segs.items) unsafe { allocator.free(s); }
            segs.deinit();
        }

        const start_span = trees[0].span();
        while (idx < trees.len) {
            switch (trees[idx]) {
                .ident => |id| {
                    try segs.push(try unsafe { allocator.dupe(u8, id.name) });
                    idx += 1;
                },
                else => return SerdeTokenStreamError.ExpectedIdent,
            }
            if (idx < trees.len) {
                if (idx + 1 >= trees.len) return SerdeTokenStreamError.UnexpectedToken;
                const c0 = switch (trees[idx]) {
                    .punct => |p| p.ch == ':',
                    else => false,
                };
                const c1 = switch (trees[idx + 1]) {
                    .punct => |p| p.ch == ':',
                    else => false,
                };
                if (!c0 or !c1) return SerdeTokenStreamError.UnexpectedToken;
                idx += 2;
                if (idx >= trees.len) return SerdeTokenStreamError.UnexpectedEndOfInput;
            }
        }

        if (segs.items.len == 0) return SerdeTokenStreamError.ExpectedIdent;
        const end_span = trees[trees.len - 1].span();
        return .{
            .leading_colon = leading_colon,
            .segments = segs,
            .span = start_span.join(end_span),
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(allocator);
        if (_.leading_colon) try buf.appendSlice("::");
        let i: usize = 0;
        while (i < _.segments.items.len) : (i += 1) {
            if (i > 0) try buf.appendSlice("::");
            try buf.appendSlice(_.segments.items[i]);
        }
        return try buf.toOwnedSlice();
    }

    pub fn segmentCount(): usize {
        return _.segments.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (s of _.segments.items) unsafe { allocator.free(s); }
        _.segments.deinit(allocator);
    }
}

/// Generic `ParseWrapper<T>` container (`serde_tokenstream::ParseWrapper<P>`).
pub fn ParseWrapper(comptime T: type): type {
    return struct {
        const Self = @This();
        inner: T,

        pub static fn init(val: T): Self {
            return .{ .inner = val };
        }

        pub fn intoInner(): T {
            return _.inner;
        }

        pub fn get(): *const T {
            return &_.inner;
        }
    };
}

/// Parse a `ParseWrapper(ParsedPath)` directly from a `TokenStream`.
pub fn parsePathWrapper(allocator: std.mem.Allocator, stream: *const TokenStream): !ParseWrapper(ParsedPath) {
    const p = try ParsedPath.parse(allocator, stream);
    return ParseWrapper(ParsedPath).init(p);
}

/// Parse a single `Ident` from a `TokenStream` (rejects empty or multi-token streams).
pub fn parseSingleIdent(allocator: std.mem.Allocator, stream: *const TokenStream): !Ident {
    if (stream.trees.items.len != 1) return SerdeTokenStreamError.ExpectedIdent;
    return switch (stream.trees.items[0]) {
        .ident => |id| try id.clone(allocator),
        else => SerdeTokenStreamError.ExpectedIdent,
    };
}

/// Thread-local-style bridge state mirroring `ibidem.rs` (`WRAPPER_TOKENS` / `PARSE_ERROR`).
pub struct WrapperBridge {
    pub staged_tokens: TokenStream?,
    pub last_error_msg: ([]u8)?,

    pub static fn init(): WrapperBridge {
        return .{
            .staged_tokens = null,
            .last_error_msg = null,
        };
    }

    pub fn stageTokens(*_, allocator: std.mem.Allocator, ts: TokenStream) {
        if (_.staged_tokens != null) _.staged_tokens.?.deinit(allocator);
        _.staged_tokens = ts;
    }

    pub fn takeTokens(*_): TokenStream? {
        const out = _.staged_tokens;
        _.staged_tokens = null;
        return out;
    }

    pub fn setParseError(*_, allocator: std.mem.Allocator, msg: []const u8): !void {
        if (old := _.last_error_msg) unsafe { allocator.free(old); }
        _.last_error_msg = try unsafe { allocator.dupe(u8, msg) };
    }

    pub fn takeParseError(*_): ([]u8)? {
        const out = _.last_error_msg;
        _.last_error_msg = null;
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.staged_tokens != null) {
            _.staged_tokens.?.deinit(allocator);
            _.staged_tokens = null;
        }
        if (old := _.last_error_msg) {
            unsafe { allocator.free(old); }
            _.last_error_msg = null;
        }
    }
}
