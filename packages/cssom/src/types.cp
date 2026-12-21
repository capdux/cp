// CSSOM core types, rule constants, MediaList, MatcherList, CSSValue & CSSValueExpression
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace, strEq, isAlpha, isDigit } from "cap:ascii";

pub const CssomError = error {
    UnmatchedDoubleQuote,
    UnmatchedSingleQuote,
    MissingCommentEnd,
    UnexpectedCloseBrace,
    UnfinishedExpression,
    UnfinishedExpressionComment,
    MissingImportParen,
    MissingImportQuote,
    IndexSizeError,
    OutOfMemory,
};

pub const UNKNOWN_RULE: u16 = 0;
pub const STYLE_RULE: u16 = 1;
pub const CHARSET_RULE: u16 = 2;
pub const IMPORT_RULE: u16 = 3;
pub const MEDIA_RULE: u16 = 4;
pub const FONT_FACE_RULE: u16 = 5;
pub const PAGE_RULE: u16 = 6;
pub const KEYFRAMES_RULE: u16 = 7;
pub const KEYFRAME_RULE: u16 = 8;
pub const MARGIN_RULE: u16 = 9;
pub const NAMESPACE_RULE: u16 = 10;
pub const COUNTER_STYLE_RULE: u16 = 11;
pub const SUPPORTS_RULE: u16 = 12;
pub const DOCUMENT_RULE: u16 = 13;
pub const FONT_FEATURE_VALUES_RULE: u16 = 14;
pub const VIEWPORT_RULE: u16 = 15;
pub const REGION_STYLE_RULE: u16 = 16;
pub const HOST_RULE: u16 = 1001;

pub fn trimCss(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isCssSpace(s[start])) start += 1;
    let end: usize = s.len;
    while (end > start && isCssSpace(s[end - 1])) end -= 1;
    return s[start..end];
}

pub fn isCssSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == 0x0C;
}

/// W3C CSSOM MediaList interface
pub struct MediaList {
    pub alloc: std.mem.Allocator,
    pub items: std.ArrayList([]u8),

    pub static fn init(alloc: std.mem.Allocator): MediaList {
        return MediaList { alloc: alloc, items: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.items.items.len) unsafe { _.alloc.free(_.items.items[i]); }
        _.items.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn item(idx: usize): ([]const u8)? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    pub fn mediaText(alloc: std.mem.Allocator): []u8! {
        let buf = OwnedBytes.init(alloc);
        for (i of 0.._.items.items.len) {
            if (i > 0) try buf.appendSlice(", ");
            try buf.appendSlice(_.items.items[i]);
        }
        return buf.toOwnedSlice();
    }

    pub fn setMediaText(*_, value: []const u8): void! {
        for (i of 0.._.items.items.len) unsafe { _.alloc.free(_.items.items[i]); }
        _.items.clearRetainingCapacity();
        if (trimCss(value).len == 0) return;
        let it = std.mem.splitScalar(u8, value, ',');
        while (part := it.next()) {
            try _.items.append(_.alloc, try unsafe { _.alloc.dupe(u8, trimCss(part)) });
        }
    }

    pub fn appendMedium(*_, medium: []const u8): void! {
        for (i of 0.._.items.items.len) {
            if (strEq(_.items.items[i], medium)) return;
        }
        try _.items.append(_.alloc, try unsafe { _.alloc.dupe(u8, medium) });
    }

    pub fn deleteMedium(*_, medium: []const u8) {
        for (i of 0.._.items.items.len) {
            if (strEq(_.items.items[i], medium)) {
                const removed = _.items.orderedRemove(i);
                unsafe { _.alloc.free(removed); }
                return;
            }
        }
    }

    pub fn clone(alloc: std.mem.Allocator): MediaList! {
        let out = MediaList.init(alloc);
        errdefer out.deinit();
        for (i of 0.._.items.items.len) {
            try out.items.append(alloc, try unsafe { alloc.dupe(u8, _.items.items[i]) });
        }
        return out;
    }
}

/// CSSOM MatcherList interface for @-moz-document
pub struct MatcherList {
    pub alloc: std.mem.Allocator,
    pub items: std.ArrayList([]u8),

    pub static fn init(alloc: std.mem.Allocator): MatcherList {
        return MatcherList { alloc: alloc, items: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.items.items.len) unsafe { _.alloc.free(_.items.items[i]); }
        _.items.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn item(idx: usize): ([]const u8)? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    pub fn matcherText(alloc: std.mem.Allocator): []u8! {
        let buf = OwnedBytes.init(alloc);
        for (i of 0.._.items.items.len) {
            if (i > 0) try buf.appendSlice(", ");
            try buf.appendSlice(_.items.items[i]);
        }
        return buf.toOwnedSlice();
    }

    pub fn setMatcherText(*_, value: []const u8): void! {
        for (i of 0.._.items.items.len) unsafe { _.alloc.free(_.items.items[i]); }
        _.items.clearRetainingCapacity();
        if (trimCss(value).len == 0) return;
        let it = std.mem.splitScalar(u8, value, ',');
        while (part := it.next()) {
            try _.items.append(_.alloc, try unsafe { _.alloc.dupe(u8, trimCss(part)) });
        }
    }

    pub fn appendMatcher(*_, matcher: []const u8): void! {
        for (i of 0.._.items.items.len) {
            if (strEq(_.items.items[i], matcher)) return;
        }
        try _.items.append(_.alloc, try unsafe { _.alloc.dupe(u8, matcher) });
    }

    pub fn deleteMatcher(*_, matcher: []const u8) {
        for (i of 0.._.items.items.len) {
            if (strEq(_.items.items[i], matcher)) {
                const removed = _.items.orderedRemove(i);
                unsafe { _.alloc.free(removed); }
                return;
            }
        }
    }

    pub fn clone(alloc: std.mem.Allocator): MatcherList! {
        let out = MatcherList.init(alloc);
        errdefer out.deinit();
        for (i of 0.._.items.items.len) {
            try out.items.append(alloc, try unsafe { alloc.dupe(u8, _.items.items[i]) });
        }
        return out;
    }
}

/// W3C CSSValue base representation
pub struct CSSValue {
    pub css_text: []const u8 = "",
    pub css_value_type: u16 = 0,
}

pub struct ExpressionParseResult {
    pub idx: usize = 0,
    pub expression: []u8,
}

struct SubScanResult {
    idx: usize,
    text: []const u8,
    has_error: bool = false,
}

/// IE CSS expression(...) value parser
pub struct CSSValueExpression {
    pub token: []const u8,
    pub start_idx: usize,

    pub static fn init(token: []const u8, idx: usize): CSSValueExpression {
        return CSSValueExpression { token: token, start_idx: idx };
    }

    pub fn parse(alloc: std.mem.Allocator): ExpressionParseResult! {
        let idx = _.start_idx;
        let expr: std.ArrayList(u8) = .empty;
        errdefer expr.deinit(alloc);
        let paren_depth: usize = 0;

        while (true) {
            if (idx >= _.token.len) {
                return CssomError.UnfinishedExpression;
            }
            const ch = _.token[idx];
            if (ch == '(') {
                paren_depth += 1;
                try expr.append(alloc, ch);
            } else if (ch == ')') {
                if (paren_depth > 0) paren_depth -= 1;
                try expr.append(alloc, ch);
            } else if (ch == '/') {
                if (cinfo := CSSValueExpression.parseJSComment(_.token, idx)) {
                    if (cinfo.has_error) return CssomError.UnfinishedExpressionComment;
                    idx = cinfo.idx;
                } else if (rinfo := CSSValueExpression.parseJSRegExp(_.token, idx)) {
                    idx = rinfo.idx;
                    try expr.appendSlice(alloc, rinfo.text);
                } else {
                    try expr.append(alloc, ch);
                }
            } else if (ch == '\'' || ch == '"') {
                if (sinfo := CSSValueExpression.parseJSString(_.token, idx, ch)) {
                    idx = sinfo.idx;
                    try expr.appendSlice(alloc, sinfo.text);
                } else {
                    try expr.append(alloc, ch);
                }
            } else {
                try expr.append(alloc, ch);
            }

            if (paren_depth == 0) break;
            idx += 1;
        }

        return ExpressionParseResult {
            idx: idx,
            expression: try expr.toOwnedSlice(alloc),
        };
    }

    static fn parseJSComment(token: []const u8, idx: usize): SubScanResult? {
        if (idx + 1 >= token.len) return null;
        const next_ch = token[idx + 1];
        if (next_ch == '/') {
            if (end := std.mem.indexOfScalarPos(u8, token, idx + 2, '\n')) {
                return SubScanResult { idx: end, text: token[idx..(end + 1)] };
            }
            return SubScanResult { idx: idx, text: "", has_error: true };
        } else if (next_ch == '*') {
            if (end := std.mem.indexOfPos(u8, token, idx + 2, "*/")) {
                const close_idx = end + 1;
                return SubScanResult { idx: close_idx, text: token[idx..(close_idx + 1)] };
            }
            return SubScanResult { idx: idx, text: "", has_error: true };
        }
        return null;
    }

    static fn parseJSString(token: []const u8, idx: usize, sep: u8): SubScanResult? {
        const end_opt = CSSValueExpression.findMatchedIdx(token, idx, sep);
        if (end := end_opt) {
            return SubScanResult { idx: end, text: token[idx..(end + 1)] };
        }
        return null;
    }

    static fn parseJSRegExp(token: []const u8, idx: usize): SubScanResult? {
        let before_end = idx;
        while (before_end > 0 && isSpace(token[before_end - 1])) before_end -= 1;
        const before = token[0..before_end];
        let is_legal = before.len == 0;
        if (!is_legal) {
            const last = before[before.len - 1];
            if (std.mem.indexOfScalar(u8, "([!+-*%=>&|^~?,", last) != null) {
                is_legal = true;
            } else if (last == '/' && before_end < idx) {
                is_legal = true;
            } else {
                const kws: [6][]const u8 = ["delete", "in", "instanceof", "new", "typeof", "void"];
                for (ki of 0..kws.len) {
                    const kw = kws[ki];
                    if (before.len >= kw.len && strEq(before[(before.len - kw.len)..], kw)) {
                        is_legal = true;
                        break;
                    }
                }
            }
        }
        if (!is_legal) return null;
        return CSSValueExpression.parseJSString(token, idx, '/');
    }

    static fn findMatchedIdx(token: []const u8, idx: usize, sep: u8): usize? {
        let search_from = idx + 1;
        let found: usize? = null;
        while (search_from < token.len) {
            const pos = std.mem.indexOfScalarPos(u8, token, search_from, sep) ?? break;
            let slashes: usize = 0;
            let k = pos;
            while (k > idx + 1 && token[k - 1] == '\\') {
                slashes += 1;
                k -= 1;
            }
            if (slashes % 2 == 0) {
                found = pos;
                break;
            }
            search_from = pos + 1;
        }
        const end = found ?? return null;
        if (nl := std.mem.indexOfScalarPos(u8, token, idx + 1, '\n')) {
            if (nl < end) return null;
        }
        return end;
    }
}
