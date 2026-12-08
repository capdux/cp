// html-minifier-terser/src/tokenchain.cp — Frequency-based TokenChain & Sorter for sortAttributes / sortClassName
const std = @import("std");
import { strEq } from "cap:ascii";

pub struct TokenFreq {
    pub token: []u8,
    pub count: usize,
}

pub struct TokenSorter {
    pub ordered_tokens: std.ArrayList([]u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (t of _.ordered_tokens.items) allocator.free(t);
        _.ordered_tokens.deinit(allocator);
    }

    pub fn rankOf(token: []const u8): usize {
        let i: usize = 0;
        while (i < _.ordered_tokens.items.len) {
            if (strEq(_.ordered_tokens.items[i], token)) return i;
            i += 1;
        }
        return _.ordered_tokens.items.len;
    }

    // Sorts a mutable slice of token strings in-place by descending global frequency (tie-break lexicographically).
    pub fn sortTokens(tokens: [][]const u8) {
        let i: usize = 1;
        while (i < tokens.len) {
            const key = tokens[i];
            const key_rank = _.rankOf(key);
            let j: usize = i;
            while (j > 0) {
                const prev = tokens[j - 1];
                const prev_rank = _.rankOf(prev);
                const should_swap = if (prev_rank != key_rank) (prev_rank > key_rank) else (std.mem.order(u8, prev, key) == .gt);
                if (!should_swap) break;
                tokens[j] = prev;
                j -= 1;
            }
            tokens[j] = key;
            i += 1;
        }
    }

    // Sorts whitespace-separated class tokens and returns a newly allocated space-joined string.
    pub fn sortClassList(allocator: std.mem.Allocator, class_value: []const u8): ![]u8 {
        let tokens: std.ArrayList([]const u8) = .empty;
        defer tokens.deinit(allocator);

        let pos: usize = 0;
        while (pos < class_value.len) {
            while (pos < class_value.len && std.ascii.isWhitespace(class_value[pos])) pos += 1;
            const start = pos;
            while (pos < class_value.len && !std.ascii.isWhitespace(class_value[pos])) pos += 1;
            if (pos > start) try tokens.append(allocator, class_value[start..pos]);
        }

        if (tokens.items.len > 1) {
            _.sortTokens(tokens.items);
        }

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let idx: usize = 0;
        while (idx < tokens.items.len) {
            if (idx > 0) try out.append(allocator, ' ');
            try out.appendSlice(allocator, tokens.items[idx]);
            idx += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

fn compareFreqDesc(_: void, a: TokenFreq, b: TokenFreq): bool {
    if (a.count != b.count) return a.count > b.count;
    return std.mem.order(u8, a.token, b.token) == .lt;
}

pub struct TokenChain {
    pub counts: std.ArrayList(TokenFreq) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (entry of _.counts.items) allocator.free(entry.token);
        _.counts.deinit(allocator);
    }

    pub fn addOne(*_, allocator: std.mem.Allocator, token: []const u8): !void {
        if (token.len == 0) return;
        for (*entry of _.counts.items) {
            if (strEq(entry.token, token)) {
                entry.count += 1;
                return;
            }
        }
        try _.counts.append(allocator, TokenFreq{
            token: try allocator.dupe(u8, token),
            count: 1,
        });
    }

    pub fn add(*_, allocator: std.mem.Allocator, tokens: []const []const u8): !void {
        for (t of tokens) try _.addOne(allocator, t);
    }

    pub fn addClassString(*_, allocator: std.mem.Allocator, class_value: []const u8): !void {
        let pos: usize = 0;
        while (pos < class_value.len) {
            while (pos < class_value.len && std.ascii.isWhitespace(class_value[pos])) pos += 1;
            const start = pos;
            while (pos < class_value.len && !std.ascii.isWhitespace(class_value[pos])) pos += 1;
            if (pos > start) try _.addOne(allocator, class_value[start..pos]);
        }
    }

    pub fn createSorter(allocator: std.mem.Allocator): !TokenSorter {
        let copy: std.ArrayList(TokenFreq) = .empty;
        defer copy.deinit(allocator);
        try copy.appendSlice(allocator, _.counts.items);
        std.mem.sort(TokenFreq, copy.items, {}, compareFreqDesc);

        let sorter = TokenSorter{};
        errdefer sorter.deinit(allocator);
        for (entry of copy.items) {
            try sorter.ordered_tokens.append(allocator, try allocator.dupe(u8, entry.token));
        }
        return sorter;
    }
}
