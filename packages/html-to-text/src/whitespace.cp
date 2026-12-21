// WhitespaceProcessor: HTML whitespace collapsing, preserveNewlines, and literal text insertion
const std = @import("std");
import { Options, HtmlToTextError } from "./options.cp";
import { InlineTextBuilder } from "./inline_builder.cp";
import { asciiUpper } from "./helpers.cp";

pub enum WordTransform {
    none,
    uppercase,
}

pub struct WhitespaceProcessor {
    pub whitespace_chars: []const u8,
    pub preserve_newlines: bool,
    pub treat_zwsp_as_ws: bool,

    pub static fn init(options: *const Options): WhitespaceProcessor {
        const has_zwsp = std.mem.indexOf(u8, options.whitespace_characters, "\xe2\x80\x8b") != null;
        return WhitespaceProcessor {
            whitespace_chars: options.whitespace_characters,
            preserve_newlines: options.preserve_newlines,
            treat_zwsp_as_ws: has_zwsp,
        };
    }

    fn isWsByte(b: u8): bool {
        if (_.preserve_newlines && b == '\n') return false;
        for (c of _.whitespace_chars) {
            if (c < 0x80 && c == b) return true;
        }
        return false;
    }

    fn wsLenAt(text: []const u8, pos: usize): usize {
        if (pos >= text.len) return 0;
        if (_.treat_zwsp_as_ws && pos + 3 <= text.len &&
            text[pos] == 0xe2 && text[pos + 1] == 0x80 && text[pos + 2] == 0x8b) {
            return 3;
        }
        if (_.isWsByte(text[pos])) return 1;
        return 0;
    }

    pub fn testLeadingWhitespace(text: []const u8): bool {
        return _.wsLenAt(text, 0) > 0;
    }

    pub fn testTrailingWhitespace(text: []const u8): bool {
        if (text.len == 0) return false;
        if (_.isWsByte(text[text.len - 1])) return true;
        if (_.treat_zwsp_as_ws && text.len >= 3 &&
            text[text.len - 3] == 0xe2 && text[text.len - 2] == 0x80 && text[text.len - 1] == 0x8b) {
            return true;
        }
        return false;
    }

    pub fn testContainsWords(text: []const u8): bool {
        let i: usize = 0;
        while (i < text.len) {
            const wlen = _.wsLenAt(text, i);
            if (wlen > 0) {
                i += wlen;
            } else {
                return true;
            }
        }
        return false;
    }

    pub fn countNewlinesNoWords(text: []const u8): usize {
        let counter: usize = 0;
        let i: usize = 0;
        while (i < text.len) {
            if (text[i] == '\n') {
                counter += 1;
                i += 1;
            } else {
                const wlen = _.wsLenAt(text, i);
                if (wlen > 0) {
                    i += wlen;
                } else {
                    return 0;
                }
            }
        }
        return counter;
    }

    fn applyWordTransform(
        alloc: std.mem.Allocator,
        word: []const u8,
        transform: WordTransform,
    ): ([]u8) ! HtmlToTextError {
        if (transform == WordTransform.uppercase) {
            return asciiUpper(alloc, word);
        }
        return unsafe { alloc.dupe(u8, word) };
    }

    /// Shrink whitespaces, wrap words, and push them into `builder`.
    pub fn shrinkWrapAdd(
        alloc: std.mem.Allocator,
        text: []const u8,
        builder: *InlineTextBuilder,
        transform: WordTransform,
        no_wrap: bool,
    ): void ! HtmlToTextError {
        if (text.len == 0) return;
        const prev_stashed = builder.stashed_space;
        let any_match = false;
        let first_token = true;
        let i: usize = 0;

        while (i < text.len) {
            if (_.preserve_newlines && text[i] == '\n') {
                any_match = true;
                first_token = false;
                try builder.startNewLine(1);
                i += 1;
                continue;
            }
            const wlen = _.wsLenAt(text, i);
            if (wlen > 0) {
                i += wlen;
                continue;
            }
            const start = i;
            while (i < text.len) {
                if (_.preserve_newlines && text[i] == '\n') break;
                if (_.wsLenAt(text, i) > 0) break;
                i += 1;
            }
            const raw_word = text[start..i];
            const word = try _.applyWordTransform(alloc, raw_word, transform);
            defer { unsafe { alloc.free(word); } }
            any_match = true;
            if (first_token) {
                first_token = false;
                if (prev_stashed || _.testLeadingWhitespace(text)) {
                    try builder.pushWord(word, no_wrap);
                } else {
                    try builder.concatWord(word, no_wrap);
                }
            } else {
                try builder.pushWord(word, no_wrap);
            }
        }
        builder.stashed_space = (prev_stashed && !any_match) || _.testTrailingWhitespace(text);
    }

    /// Add text literally (preserving spaces, splitting only on `\n`).
    pub fn addLiteral(
        text: []const u8,
        builder: *InlineTextBuilder,
        no_wrap: bool,
    ): void ! HtmlToTextError {
        if (text.len == 0) return;
        const prev_stashed = builder.stashed_space;
        let any_match = false;
        let first_token = true;
        let i: usize = 0;

        while (i < text.len) {
            if (text[i] == '\n') {
                any_match = true;
                first_token = false;
                try builder.startNewLine(1);
                i += 1;
                continue;
            }
            const start = i;
            while (i < text.len && text[i] != '\n') i += 1;
            const seg = text[start..i];
            any_match = true;
            if (first_token) {
                first_token = false;
                if (prev_stashed) {
                    try builder.pushWord(seg, no_wrap);
                } else {
                    try builder.concatWord(seg, no_wrap);
                }
            } else {
                try builder.pushWord(seg, no_wrap);
            }
        }
        builder.stashed_space = prev_stashed && !any_match;
    }
}
