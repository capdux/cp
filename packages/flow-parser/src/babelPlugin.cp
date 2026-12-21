// flow-parser/src/babelPlugin.cp — Babel Syntax Plugin & Comment Attachment (port of babel-plugin.js)
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    AstNode,
    Comment,
    FlowOption,
    ParseResult,
    ParserOptions,
    normalizeParserOptions,
} from "./types.cp";
import { CustomVisitorKeys, getVisitorKeys } from "./visitorKeys.cp";
import { parseSource } from "./parser.cp";

pub enum CommentPlacement {
    leading,
    trailing,
    inner,

    pub fn name(): []const u8 {
        return switch (_) {
            .leading => "leading",
            .trailing => "trailing",
            .inner => "inner",
        };
    }
}

pub struct AttachedComment {
    pub node: *AstNode,
    pub placement: CommentPlacement,
    pub comment: Comment,
}

pub struct LocatedNode {
    pub node: *AstNode,
    pub start: u32,
    pub end: u32,
}

pub fn locatedNode(maybeNode: (*AstNode)?): LocatedNode? {
    const node = maybeNode orelse return null;
    if (node.range.start >= node.range.end) return null;
    return LocatedNode{
        node: node,
        start: node.range.start,
        end: node.range.end,
    };
}

fn isHorizontalWhitespaceOnly(s: []const u8): bool {
    for (c of s) {
        if (c != ' ' && c != '\t' && c != 0x0b && c != 0x0c) return false;
    }
    return true;
}

fn isWhitespaceOrOpenParen(s: []const u8): bool {
    for (c of s) {
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r' && c != '(') return false;
    }
    return true;
}

fn isTrailingGap(s: []const u8): bool {
    let seenComma = false;
    for (c of s) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        if (c == ')' && !seenComma) continue;
        if (c == ',' && !seenComma) {
            seenComma = true;
            continue;
        }
        return false;
    }
    return true;
}

fn isWhitespaceOnly(s: []const u8): bool {
    for (c of s) {
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') return false;
    }
    return true;
}

fn sliceSafe(code: []const u8, start: u32, end: u32): []const u8 {
    if (start >= end || start >= code.len) return "";
    const clampedEnd: usize = @min(@as(usize, end), code.len);
    return code[start..clampedEnd];
}

struct AttachState {
    alloc: std.mem.Allocator,
    comments: []const Comment,
    code: []const u8,
    visitorKeys: CustomVisitorKeys?,
    index: usize = 0,
    leading: std.ArrayListUnmanaged(AttachedComment) = std.ArrayListUnmanaged(AttachedComment).empty,
    attached: std.ArrayListUnmanaged(AttachedComment) = std.ArrayListUnmanaged(AttachedComment).empty,

    fn visit(*_, locNode: LocatedNode, end: u32): anyerror!void {
        let children = ManagedVec<LocatedNode>.init(_.alloc);
        const keys = getVisitorKeys(locNode.node, _.visitorKeys);
        for (key of keys.items) {
            if (locNode.node.isListSlot(key)) {
                for (child of locNode.node.getChildList(key)) {
                    if (ln := locatedNode(child)) {
                        try children.push(ln);
                    }
                }
            } else {
                if (ln := locatedNode(locNode.node.getChild(key))) {
                    try children.push(ln);
                }
            }
        }

        // Insertion sort children by (start asc, end desc)
        let a: usize = 1;
        while (a < children.items.len) {
            const cur = children.items[a];
            let b: usize = a;
            while (b > 0) {
                const prev = children.items[b - 1];
                const swap = (cur.start < prev.start) || (cur.start == prev.start && cur.end > prev.end);
                if (!swap) break;
                children.items[b] = prev;
                b -= 1;
            }
            children.items[b] = cur;
            a += 1;
        }

        let i: usize = 0;
        let previous: LocatedNode? = null;
        while (_.index < _.comments.len && _.comments[_.index].range.end <= end) {
            const comment = _.comments[_.index];
            while (i < children.items.len && children.items[i].end <= comment.range.start) {
                const child = children.items[i];
                i += 1;
                if (previous == null || child.end > previous.?.end) {
                    previous = child;
                }
            }
            const nextChild: LocatedNode? = if (i < children.items.len) children.items[i] else null;
            if (nc := nextChild) {
                if (nc.start <= comment.range.start && comment.range.end <= nc.end) {
                    const subEnd = @min(end, nc.end);
                    try _.visit(nc, subEnd);
                    continue;
                }
            }

            const limit: u32 = if (nc := nextChild) nc.start else end;
            let groupEnd: usize = _.index + 1;
            while (groupEnd < _.comments.len && _.comments[groupEnd].range.end <= limit) {
                const gap = sliceSafe(_.code, _.comments[groupEnd - 1].range.end, _.comments[groupEnd].range.start);
                if (!isWhitespaceOnly(gap)) break;
                groupEnd += 1;
            }

            let afterPrevious: ([]const u8)? = null;
            if (prev := previous) {
                const prevCommentEnd: u32 = if (_.index > 0) _.comments[_.index - 1].range.end else 0;
                const gapStart = @max(prev.end, prevCommentEnd);
                afterPrevious = sliceSafe(_.code, gapStart, comment.range.start);
            }

            let beforeNext = false;
            if (nc := nextChild) {
                const lastEnd = _.comments[groupEnd - 1].range.end;
                if (nc.start >= lastEnd) {
                    const gap = sliceSafe(_.code, lastEnd, nc.start);
                    beforeNext = isWhitespaceOrOpenParen(gap);
                }
            }

            while (_.index < groupEnd) {
                const current = _.comments[_.index];
                _.index += 1;
                if (previous != null && afterPrevious != null &&
                    isHorizontalWhitespaceOnly(afterPrevious.?) &&
                    current.loc.start.line == comment.loc.start.line)
                {
                    try _.attached.append(_.alloc, AttachedComment{
                        node: previous.?.node,
                        placement: .trailing,
                        comment: current,
                    });
                } else if (nextChild != null && beforeNext) {
                    try _.leading.append(_.alloc, AttachedComment{
                        node: nextChild.?.node,
                        placement: .leading,
                        comment: current,
                    });
                } else if (previous != null && afterPrevious != null && isTrailingGap(afterPrevious.?)) {
                    try _.attached.append(_.alloc, AttachedComment{
                        node: previous.?.node,
                        placement: .trailing,
                        comment: current,
                    });
                } else {
                    try _.attached.append(_.alloc, AttachedComment{
                        node: locNode.node,
                        placement: .inner,
                        comment: current,
                    });
                }
            }
        }
    }
}

pub fn attachComments(
    alloc: std.mem.Allocator,
    program: *AstNode,
    comments: []const Comment,
    code: []const u8,
    visitorKeys: CustomVisitorKeys?,
): ![]AttachedComment {
    let state = AttachState{
        alloc: alloc,
        comments: comments,
        code: code,
        visitorKeys: visitorKeys,
    };
    if (progLoc := locatedNode(program)) {
        try state.visit(progLoc, @intCast(code.len));
    }
    // Babel prepends newly added leading comments in reverse order
    let idx: usize = state.leading.items.len;
    while (idx > 0) {
        idx -= 1;
        try state.attached.append(alloc, state.leading.items[idx]);
    }
    return state.attached.items;
}

pub enum ParseLangTypes {
    all,
    flow,
}

pub struct BabelPluginOptions {
    pub parseLangTypes: ParseLangTypes = .all,
    pub attachComment: bool = true,
}

pub struct BabelOverrideResult {
    pub parseResult: ParseResult,
    pub attachedComments: []AttachedComment = &.{},
}

pub struct BabelPluginSyntaxFlowParser {
    pub name: []const u8 = "syntax-flow-parser",
    pub pluginOptions: BabelPluginOptions = BabelPluginOptions{},
    pub curParserOpts: ParserOptions = ParserOptions{},
    pub curFilename: ([]const u8)? = null,

    pub static fn init(options: BabelPluginOptions): BabelPluginSyntaxFlowParser {
        return BabelPluginSyntaxFlowParser{
            pluginOptions: options,
        };
    }

    pub fn manipulateOptions(*_, parserOpts: ParserOptions, filename: ([]const u8)?) {
        _.curParserOpts = parserOpts;
        _.curFilename = filename;
    }

    pub fn pre(*_) {
        _.curParserOpts = ParserOptions{};
    }

    pub fn shouldHandle(code: []const u8): bool {
        if (fname := _.curFilename) {
            if (std.mem.endsWith(u8, fname, ".ts") || std.mem.endsWith(u8, fname, ".tsx")) {
                return false;
            }
        }
        if (_.pluginOptions.parseLangTypes == .flow) {
            if (std.mem.indexOf(u8, code, "@flow") == null) {
                return false;
            }
        }
        return true;
    }

    pub fn parserOverride(*_, alloc: std.mem.Allocator, code: []const u8): !BabelOverrideResult? {
        if (!_.shouldHandle(code)) return null;
        let opts = _.curParserOpts;
        if (_.pluginOptions.parseLangTypes == .all) {
            opts.flow = .all;
        }
        opts.babel = true;
        if (opts.sourceFilename == null) {
            opts.sourceFilename = _.curFilename;
        }
        const normalized = normalizeParserOptions(opts);
        let parsed = try parseSource(alloc, code, normalized);
        let emptyAttached = std.ArrayListUnmanaged(AttachedComment).empty;
        let attached: []AttachedComment = emptyAttached.items;
        if (_.pluginOptions.attachComment && parsed.comments.len > 0) {
            attached = try attachComments(parsed.allocator(), parsed.program, parsed.comments, code, null);
        }
        return BabelOverrideResult{
            parseResult: parsed,
            attachedComments: attached,
        };
    }
}
