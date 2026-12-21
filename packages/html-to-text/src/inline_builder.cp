// InlineTextBuilder: word wrapping, line budget tracking, and long-word splitting
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Options, HtmlToTextError, maxLineLengthFromOptions } from "./options.cp";

pub struct WordLine {
    pub words: std.ArrayListUnmanaged([]u8) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (w of _.words.items) unsafe { alloc.free(w); }
        _.words.deinit(alloc);
    }
}

pub struct InlineTextBuilder {
    alloc: std.mem.Allocator,
    pub lines: std.ArrayListUnmanaged(WordLine) = .empty,
    pub next_line_words: std.ArrayListUnmanaged([]u8) = .empty,
    pub max_line_length: usize,
    pub next_line_available_chars: isize,
    pub wrap_characters: []const u8,
    pub force_wrap_on_limit: bool,
    pub stashed_space: bool = false,
    pub word_break_opportunity: bool = false,

    pub static fn init(alloc: std.mem.Allocator, options: *const Options, max_len_override: usize?): InlineTextBuilder {
        const max_len = max_len_override orelse maxLineLengthFromOptions(options);
        return InlineTextBuilder {
            alloc: alloc,
            max_line_length: max_len,
            next_line_available_chars: @as(isize, @intCast(max_len)),
            wrap_characters: options.long_word_split.wrap_characters,
            force_wrap_on_limit: options.long_word_split.force_wrap_on_limit,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.lines.items.len) {
            _.lines.items[i].deinit(_.alloc);
        }
        _.lines.deinit(_.alloc);
        for (w of _.next_line_words.items) unsafe { _.alloc.free(w); }
        _.next_line_words.deinit(_.alloc);
    }

    /// Add a new word to the current line, wrapping or splitting if it exceeds max_line_length.
    pub fn pushWord(*_, word: []const u8, no_wrap: bool): void ! HtmlToTextError {
        if (_.next_line_available_chars <= 0 && !no_wrap) {
            try _.startNewLine(1);
        }
        const is_line_start = _.next_line_words.items.len == 0;
        const cost: isize = @as(isize, @intCast(word.len)) + (if (is_line_start) @as(isize, 0) else @as(isize, 1));
        if (cost <= _.next_line_available_chars || no_wrap) {
            const owned = try unsafe { _.alloc.dupe(u8, word) };
            try _.next_line_words.append(_.alloc, owned);
            _.next_line_available_chars -= cost;
        } else {
            let parts = try _.splitLongWord(word);
            defer {
                for (p of parts.items) unsafe { _.alloc.free(p); }
                parts.deinit(_.alloc);
            }
            if (!is_line_start) {
                try _.startNewLine(1);
            }
            for (idx of 0..parts.items.len) {
                if (idx > 0) {
                    try _.startNewLine(1);
                }
                const owned = try unsafe { _.alloc.dupe(u8, parts.items[idx]) };
                try _.next_line_words.append(_.alloc, owned);
                _.next_line_available_chars -= @as(isize, @intCast(owned.len));
            }
        }
    }

    /// Pop the last word from the current line and restore its character budget.
    pub fn popWord(*_): ([]u8)? {
        if (_.next_line_words.items.len == 0) return null;
        const last = _.next_line_words.pop().?;
        const is_line_start = _.next_line_words.items.len == 0;
        const cost: isize = @as(isize, @intCast(last.len)) + (if (is_line_start) @as(isize, 0) else @as(isize, 1));
        _.next_line_available_chars += cost;
        return last;
    }

    /// Concatenate `word` onto the last word in the current line (or push if line is empty).
    pub fn concatWord(*_, word: []const u8, no_wrap: bool): void ! HtmlToTextError {
        if (_.word_break_opportunity && @as(isize, @intCast(word.len)) > _.next_line_available_chars) {
            try _.pushWord(word, no_wrap);
            _.word_break_opportunity = false;
        } else {
            if (last := _.popWord()) {
                defer { unsafe { _.alloc.free(last); } }
                const joined = try std.fmt.allocPrint(_.alloc, "{s}{s}", .{ last, word });
                defer { unsafe { _.alloc.free(joined); } }
                try _.pushWord(joined, no_wrap);
            } else {
                try _.pushWord(word, no_wrap);
            }
        }
    }

    /// Flush current line into completed `lines` and start `n` new line breaks.
    pub fn startNewLine(*_, n: usize): void ! HtmlToTextError {
        const count = if (n == 0) 1 else n;
        let line = WordLine { words: _.next_line_words };
        _.next_line_words = .empty;
        try _.lines.append(_.alloc, line);
        if (count > 1) {
            for (k of 0..(count - 1)) {
                * = k;
                try _.lines.append(_.alloc, WordLine {});
            }
        }
        _.next_line_available_chars = @as(isize, @intCast(_.max_line_length));
    }

    pub fn isEmpty(): bool {
        return _.lines.items.len == 0 && _.next_line_words.items.len == 0;
    }

    pub fn clear(*_) {
        for (i of 0.._.lines.items.len) {
            _.lines.items[i].deinit(_.alloc);
        }
        _.lines.clearRetainingCapacity();
        for (w of _.next_line_words.items) unsafe { _.alloc.free(w); }
        _.next_line_words.clearRetainingCapacity();
        _.next_line_available_chars = @as(isize, @intCast(_.max_line_length));
        _.stashed_space = false;
        _.word_break_opportunity = false;
    }

    /// Join all completed lines and the current line into a single allocated string.
    pub fn toString(alloc: std.mem.Allocator): ([]u8) ! HtmlToTextError {
        let out = OwnedBytes.init(alloc);
        for (line_idx of 0.._.lines.items.len) {
            if (line_idx > 0) try out.appendByte('\n');
            const words = _.lines.items[line_idx].words.items;
            for (w_idx of 0..words.len) {
                if (w_idx > 0) try out.appendByte(' ');
                try out.appendSlice(words[w_idx]);
            }
        }
        if (_.lines.items.len > 0) try out.appendByte('\n');
        for (w_idx of 0.._.next_line_words.items.len) {
            if (w_idx > 0) try out.appendByte(' ');
            try out.appendSlice(_.next_line_words.items[w_idx]);
        }
        return out.toOwnedSlice();
    }

    /// Split a word longer than `max_line_length` using `wrap_characters` or `force_wrap_on_limit`.
    pub fn splitLongWord(*_, input: []const u8): (std.ArrayListUnmanaged([]u8)) ! HtmlToTextError {
        let parts: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            for (p of parts.items) unsafe { _.alloc.free(p); }
            parts.deinit(_.alloc);
        }
        let word: []const u8 = input;
        let idx: usize = 0;
        while (word.len > _.max_line_length && _.max_line_length > 0) {
            const first_line = word[0.._.max_line_length];
            const remaining = word[_.max_line_length..];
            let found_split: usize? = null;
            if (idx < _.wrap_characters.len) {
                found_split = std.mem.lastIndexOfScalar(u8, first_line, _.wrap_characters[idx]);
            }
            if (sp := found_split) {
                const head = try unsafe { _.alloc.dupe(u8, first_line[0 .. sp + 1]) };
                try parts.append(_.alloc, head);
                word = word[sp + 1..];
            } else {
                idx += 1;
                if (idx < _.wrap_characters.len) {
                    continue;
                }
                if (_.force_wrap_on_limit) {
                    const head = try unsafe { _.alloc.dupe(u8, first_line) };
                    try parts.append(_.alloc, head);
                    word = remaining;
                    if (word.len > _.max_line_length) continue;
                }
                break;
            }
        }
        try parts.append(_.alloc, try unsafe { _.alloc.dupe(u8, word) });
        return parts;
    }
}
