import { strEq } from "cap:ascii";
import { TokenName, Token, PathPartKind, PathPart, PathStack, DEFAULT_MAX_DEPTH } from "./tokens.cp";
const std = @import("std");

pub struct PathMatcher {
    pub pattern_segments: []const []const u8,
    pub separator: u8 = '.',

    pub static fn compile(alloc: std.mem.Allocator, pattern: []const u8, separator: u8): !PathMatcher {
        let segs: std.ArrayList([]const u8) = .empty;
        if (pattern.len > 0) {
            let it = std.mem.splitScalar(u8, pattern, separator);
            while (seg := it.next()) {
                try segs.append(alloc, seg);
            }
        }
        return PathMatcher{
            .pattern_segments = try segs.toOwnedSlice(alloc),
            .separator = separator,
        };
    }

    fn matchRecursive(p_idx: usize, s_idx: usize, stack: []const PathPart): bool {
        if (p_idx == _.pattern_segments.len and s_idx == stack.len) return true;
        if (p_idx == _.pattern_segments.len) return false;
        const pat = _.pattern_segments[p_idx];
        if (strEq(pat, "**")) {
            if (_.matchRecursive(p_idx + 1, s_idx, stack)) return true;
            if (s_idx < stack.len) return _.matchRecursive(p_idx, s_idx + 1, stack);
            return false;
        }
        if (s_idx >= stack.len) return false;
        if (strEq(pat, "*")) {
            return _.matchRecursive(p_idx + 1, s_idx + 1, stack);
        }
        const cur = stack[s_idx];
        if (cur.kind == PathPartKind.key_part) {
            if (!strEq(pat, cur.key)) return false;
            return _.matchRecursive(p_idx + 1, s_idx + 1, stack);
        }
        const parsed = std.fmt.parseInt(usize, pat, 10) catch return false;
        if (parsed != cur.index) return false;
        return _.matchRecursive(p_idx + 1, s_idx + 1, stack);
    }

    pub fn matches(stack: []const PathPart): bool {
        return _.matchRecursive(0, 0, stack);
    }
}

pub enum FilterMode {
    pick,
    filter,
    ignore,
    replace,
}

pub struct FilterOptions {
    pub mode: FilterMode = FilterMode.pick,
    pub once: bool = false,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
    pub replacement: []const Token = &.{},
    pub allow_empty_replacement: bool = false,
}

enum CtxKind {
    object,
    array,
}

struct CtxFrame {
    kind: CtxKind,
    next_index: usize = 0,
    has_key: bool = false,
    emitted_open: bool = false,
}

pub struct TokenFilter {
    pub matcher: PathMatcher,
    pub options: FilterOptions,
    pub path: PathStack,
    pub frames: std.ArrayList(CtxFrame),
    pub pending_key_tokens: std.ArrayList(Token),
    pub active_match_depth: usize? = null,
    pub skip_depth: usize? = null,
    pub matched_count: usize = 0,
    pub stopped: bool = false,

    pub static fn init(matcher: PathMatcher, opts: FilterOptions): TokenFilter {
        return TokenFilter{
            .matcher = matcher,
            .options = opts,
            .path = PathStack.init(),
            .frames = .empty,
            .pending_key_tokens = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.path.deinit(alloc);
        _.frames.deinit(alloc);
        _.pending_key_tokens.deinit(alloc);
    }

    fn enterValuePath(*_, alloc: std.mem.Allocator): !bool {
        if (_.frames.items.len == 0) return false;
        let top = &_.frames.items[_.frames.items.len - 1];
        if (top.kind == CtxKind.array) {
            try _.path.pushIndex(alloc, top.next_index);
            top.next_index += 1;
            return true;
        }
        return top.has_key;
    }

    fn leaveValuePath(*_) {
        if (_.frames.items.len == 0) return;
        let top = &_.frames.items[_.frames.items.len - 1];
        if (top.kind == CtxKind.array) {
            * = _.path.pop();
        } else if (top.has_key) {
            * = _.path.pop();
            top.has_key = false;
        }
    }

    fn isDirectSubtreeEnd(tok: Token): bool {
        return tok.name == TokenName.endObject or tok.name == TokenName.endArray;
    }

    fn isScalarToken(tok: Token): bool {
        return switch (tok.name) {
            .stringValue, .numberValue, .nullValue, .trueValue, .falseValue => true,
            else => false,
        };
    }

    pub fn processTokens(*_, alloc: std.mem.Allocator, input: []const Token): ![]Token {
        let out: std.ArrayList(Token) = .empty;
        for (tok of input) {
            if (_.stopped) break;
            try _.feedToken(alloc, tok, &out);
        }
        return out.toOwnedSlice(alloc);
    }

    fn feedToken(*_, alloc: std.mem.Allocator, tok: Token, out: *std.ArrayList(Token)): !void {
        // Track key tokens
        if (tok.name == TokenName.startKey or tok.name == TokenName.endKey or tok.name == TokenName.keyValue) {
            if (_.skip_depth != null) return;
            if (_.active_match_depth != null) {
                if (_.options.mode == FilterMode.pick or _.options.mode == FilterMode.filter) {
                    try out.append(alloc, tok);
                }
                return;
            }
            if (tok.name == TokenName.keyValue and _.frames.items.len > 0) {
                let top = &_.frames.items[_.frames.items.len - 1];
                if (top.kind == CtxKind.object) {
                    if (top.has_key) * = _.path.pop();
                    try _.path.pushKey(alloc, tok.value);
                    top.has_key = true;
                }
            }
            if (_.options.mode == FilterMode.ignore or _.options.mode == FilterMode.replace or _.options.mode == FilterMode.filter) {
                try _.pending_key_tokens.append(alloc, tok);
            }
            return;
        }

        // Handle streaming string/number wrapper tokens when inside matched or skipped subtree
        if (tok.name == TokenName.startString or tok.name == TokenName.endString or tok.name == TokenName.stringChunk or
            tok.name == TokenName.startNumber or tok.name == TokenName.endNumber or tok.name == TokenName.numberChunk)
        {
            if (_.skip_depth != null) return;
            if (_.active_match_depth != null) {
                if (_.options.mode == FilterMode.pick or _.options.mode == FilterMode.filter) {
                    try out.append(alloc, tok);
                }
                return;
            }
            if (_.options.mode == FilterMode.ignore or _.options.mode == FilterMode.replace) {
                // Only emit if current path does not match
                if (!_.matcher.matches(_.path.parts.items)) {
                    for (kt of _.pending_key_tokens.items) try out.append(alloc, kt);
                    _.pending_key_tokens.clearRetainingCapacity();
                    try out.append(alloc, tok);
                }
            }
            return;
        }

        // Container end tokens
        if (tok.name == TokenName.endObject or tok.name == TokenName.endArray) {
            const cur_depth = _.frames.items.len;
            if (_.skip_depth != null) {
                if (_.frames.items.len > 0) * = _.frames.pop();
                if (cur_depth == _.skip_depth.?) {
                    _.skip_depth = null;
                    _.leaveValuePath();
                }
                return;
            }
            if (_.active_match_depth != null) {
                if (_.options.mode == FilterMode.pick or _.options.mode == FilterMode.filter) {
                    try out.append(alloc, tok);
                }
                if (_.frames.items.len > 0) * = _.frames.pop();
                if (cur_depth == _.active_match_depth.?) {
                    _.active_match_depth = null;
                    _.leaveValuePath();
                    if (_.options.once) _.stopped = true;
                }
                return;
            }
            _.pending_key_tokens.clearRetainingCapacity();
            if (_.frames.items.len > 0) {
                const popped = _.frames.pop().?;
                if (popped.emitted_open) try out.append(alloc, tok);
                _.leaveValuePath();
            }
            return;
        }

        // Container start or scalar value
        if (_.skip_depth != null) {
            if (tok.name == TokenName.startObject) {
                try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.object });
            } else if (tok.name == TokenName.startArray) {
                try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.array });
            }
            return;
        }

        if (_.active_match_depth != null) {
            if (_.options.mode == FilterMode.pick or _.options.mode == FilterMode.filter) {
                try out.append(alloc, tok);
            }
            if (tok.name == TokenName.startObject) {
                try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.object });
            } else if (tok.name == TokenName.startArray) {
                try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.array });
            }
            return;
        }

        * = try _.enterValuePath(alloc);
        const is_match = _.matcher.matches(_.path.parts.items);

        if (is_match) {
            _.matched_count += 1;
            switch (_.options.mode) {
                .pick => {
                    _.pending_key_tokens.clearRetainingCapacity();
                    try out.append(alloc, tok);
                    if (tok.name == TokenName.startObject) {
                        try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.object, .emitted_open = true });
                        _.active_match_depth = _.frames.items.len;
                    } else if (tok.name == TokenName.startArray) {
                        try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.array, .emitted_open = true });
                        _.active_match_depth = _.frames.items.len;
                    } else {
                        _.leaveValuePath();
                        if (_.options.once) _.stopped = true;
                    }
                },
                .filter => {
                    for (kt of _.pending_key_tokens.items) try out.append(alloc, kt);
                    _.pending_key_tokens.clearRetainingCapacity();
                    try out.append(alloc, tok);
                    if (tok.name == TokenName.startObject) {
                        try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.object, .emitted_open = true });
                        _.active_match_depth = _.frames.items.len;
                    } else if (tok.name == TokenName.startArray) {
                        try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.array, .emitted_open = true });
                        _.active_match_depth = _.frames.items.len;
                    } else {
                        _.leaveValuePath();
                        if (_.options.once) _.stopped = true;
                    }
                },
                .ignore => {
                    _.pending_key_tokens.clearRetainingCapacity();
                    if (tok.name == TokenName.startObject) {
                        try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.object });
                        _.skip_depth = _.frames.items.len;
                    } else if (tok.name == TokenName.startArray) {
                        try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.array });
                        _.skip_depth = _.frames.items.len;
                    } else {
                        _.leaveValuePath();
                    }
                },
                .replace => {
                    if (_.options.replacement.len > 0 or !_.options.allow_empty_replacement) {
                        for (kt of _.pending_key_tokens.items) try out.append(alloc, kt);
                        for (rt of _.options.replacement) try out.append(alloc, rt);
                    }
                    _.pending_key_tokens.clearRetainingCapacity();
                    if (tok.name == TokenName.startObject) {
                        try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.object });
                        _.skip_depth = _.frames.items.len;
                    } else if (tok.name == TokenName.startArray) {
                        try _.frames.append(alloc, CtxFrame{ .kind = CtxKind.array });
                        _.skip_depth = _.frames.items.len;
                    } else {
                        _.leaveValuePath();
                    }
                },
            }
            return;
        }

        // Not a match at current path
        if (tok.name == TokenName.startObject or tok.name == TokenName.startArray) {
            const emit_container = (_.options.mode == FilterMode.ignore or _.options.mode == FilterMode.replace or _.options.mode == FilterMode.filter);
            if (emit_container) {
                for (kt of _.pending_key_tokens.items) try out.append(alloc, kt);
                try out.append(alloc, tok);
            }
            _.pending_key_tokens.clearRetainingCapacity();
            const ck = if (tok.name == TokenName.startObject) CtxKind.object else CtxKind.array;
            try _.frames.append(alloc, CtxFrame{ .kind = ck, .emitted_open = emit_container });
            return;
        }

        // Scalar non-match
        if (_.options.mode == FilterMode.ignore or _.options.mode == FilterMode.replace) {
            for (kt of _.pending_key_tokens.items) try out.append(alloc, kt);
            try out.append(alloc, tok);
        }
        _.pending_key_tokens.clearRetainingCapacity();
        _.leaveValuePath();
    }
}
