// Core Token and TokenStream for js-beautify
const std = @import("std");

pub enum TokenType {
    // Base tokens
    Start,
    Raw,
    Eof,

    // JavaScript tokens
    StartExpr,
    EndExpr,
    StartBlock,
    EndBlock,
    Word,
    Reserved,
    Semicolon,
    String,
    Equals,
    Operator,
    Comma,
    BlockComment,
    Comment,
    Dot,
    Unknown,

    // HTML tokens
    TagOpen,
    TagClose,
    ControlFlowOpen,
    ControlFlowClose,
    Attribute,
    Value,
    Text,
    Content,
}

pub struct DirectivePair {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct DirectivesInfo {
    pub has_directives: bool = false,
    pub ignore: []const u8 = "",
    pub preserve: []const u8 = "",
    pub extra_count: usize = 0,
    pub extra: [8]DirectivePair = undefined,

    pub fn get(key: []const u8): ([]const u8)? {
        if (!_.has_directives) {
            return null;
        }
        if (std.mem.eql(u8, key, "ignore") and _.ignore.len > 0) {
            return _.ignore;
        }
        if (std.mem.eql(u8, key, "preserve") and _.preserve.len > 0) {
            return _.preserve;
        }
        let i: usize = 0;
        while (i < _.extra_count) : (i += 1) {
            if (std.mem.eql(u8, _.extra[i].key, key)) {
                return _.extra[i].value;
            }
        }
        return null;
    }

    pub fn set(*_, key: []const u8, val: []const u8) {
        _.has_directives = true;
        if (std.mem.eql(u8, key, "ignore")) {
            _.ignore = val;
        } else if (std.mem.eql(u8, key, "preserve")) {
            _.preserve = val;
        }
        let i: usize = 0;
        while (i < _.extra_count) : (i += 1) {
            if (std.mem.eql(u8, _.extra[i].key, key)) {
                _.extra[i].value = val;
                return;
            }
        }
        if (_.extra_count < 8) {
            _.extra[_.extra_count] = DirectivePair{ key: key, value: val };
            _.extra_count += 1;
        }
    }
}

pub const NO_TOKEN: i32 = -1;

pub struct Token {
    pub token_type: TokenType,
    pub text: []const u8,
    pub newlines: usize = 0,
    pub whitespace_before: []const u8 = "",
    pub parent_idx: i32 = NO_TOKEN,
    pub next_idx: i32 = NO_TOKEN,
    pub prev_idx: i32 = NO_TOKEN,
    pub opened_idx: i32 = NO_TOKEN,
    pub closed_idx: i32 = NO_TOKEN,
    pub comments_start: usize = 0,
    pub comments_len: usize = 0,
    pub directives: DirectivesInfo = DirectivesInfo{},

    pub static fn init(token_type: TokenType, text: []const u8, newlines: usize, whitespace_before: []const u8): Token {
        return Token{
            token_type: token_type,
            text: text,
            newlines: newlines,
            whitespace_before: whitespace_before,
        };
    }

    pub fn hasComments(): bool {
        return _.comments_len > 0;
    }
}

pub struct TokenStream {
    pub tokens: std.ArrayList(Token) = .empty,
    pub comments_pool: std.ArrayList(Token) = .empty,
    pub owned_strings: std.ArrayList([]u8) = .empty,
    pub position: usize = 0,

    pub static fn init(): TokenStream {
        return TokenStream{
            tokens: .empty,
            comments_pool: .empty,
            owned_strings: .empty,
            position: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (s of _.owned_strings.items) {
            unsafe { allocator.free(s); }
        }
        _.owned_strings.deinit(allocator);
        _.comments_pool.deinit(allocator);
        _.tokens.deinit(allocator);
    }

    pub fn ownString(*_, allocator: std.mem.Allocator, buf: []u8): ([]const u8)! {
        try _.owned_strings.append(allocator, buf);
        return buf;
    }

    pub fn dupeString(*_, allocator: std.mem.Allocator, s: []const u8): ([]const u8)! {
        const copy = try unsafe { allocator.dupe(u8, s) };
        errdefer { unsafe { allocator.free(copy); } }
        try _.owned_strings.append(allocator, copy);
        return copy;
    }

    pub fn restart(*_) {
        _.position = 0;
    }

    pub fn isEmpty(): bool {
        return _.tokens.items.len == 0;
    }

    pub fn len(): usize {
        return _.tokens.items.len;
    }

    pub fn hasNext(): bool {
        return _.position < _.tokens.items.len;
    }

    pub fn nextIndex(*_): i32 {
        if (_.position < _.tokens.items.len) {
            const idx: i32 = @intCast(_.position);
            _.position += 1;
            return idx;
        }
        return NO_TOKEN;
    }

    pub fn peekIndex(offset: isize): i32 {
        const target: isize = @as(isize, @intCast(_.position)) + offset;
        if (target < 0) {
            return NO_TOKEN;
        }
        const idx: usize = @intCast(target);
        if (idx < _.tokens.items.len) {
            return @intCast(idx);
        }
        return NO_TOKEN;
    }

    pub fn get(idx: i32): Token? {
        if (idx < 0) {
            return null;
        }
        const u: usize = @intCast(idx);
        if (u < _.tokens.items.len) {
            return _.tokens.items[u];
        }
        return null;
    }

    pub fn getPtr(*_, idx: i32): (*Token)? {
        if (idx < 0) {
            return null;
        }
        const u: usize = @intCast(idx);
        if (u < _.tokens.items.len) {
            return &_.tokens.items[u];
        }
        return null;
    }

    pub fn add(*_, allocator: std.mem.Allocator, token: Token): i32! {
        const idx: i32 = @intCast(_.tokens.items.len);
        try _.tokens.append(allocator, token);
        return idx;
    }

    pub fn addComment(*_, allocator: std.mem.Allocator, token: Token): usize! {
        const idx = _.comments_pool.items.len;
        try _.comments_pool.append(allocator, token);
        return idx;
    }

    pub fn commentsSlice(start: usize, count: usize): []const Token {
        if (count == 0 or start + count > _.comments_pool.items.len) {
            return _.comments_pool.items[0..0];
        }
        return _.comments_pool.items[start .. start + count];
    }
}
