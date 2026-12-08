// packages/chumsky/src/debug.cp — Grammar EBNF rendering and runtime trace debugger (chumsky::debug)
// Faithful port of chumsky@0.14.2 src/debug.rs.

const std = @import("std");
import { SimpleSpan } from "./span.cp";

/// Kind of grammar node represented in a `DebugInfo` tree.
pub enum DebugNodeKind {
    Token,
    OneOf,
    NoneOf,
    Any,
    End,
    Empty,
    Seq,
    Choice,
    Repeat,
    Optional,
    Negated,
    Lookahead,
    Labelled,
    Recursive,
    Pratt,
    Regex,
    Custom,
}

/// Structured grammar description node used to render human-readable EBNF specifications.
/// Mirrors `chumsky::debug::DebugInfo`.
pub struct DebugNode {
    kind: DebugNodeKind = .Custom,
    label: string = "",
    min_rep: usize = 0,
    max_rep: usize? = null,
    children: std.ArrayListUnmanaged(DebugNode) = .empty,

    static fn token(text: string): DebugNode {
        return DebugNode{ kind: .Token, label: text };
    }

    static fn labelNode(name: string): DebugNode {
        return DebugNode{ kind: .Labelled, label: name };
    }

    static fn endNode(): DebugNode {
        return DebugNode{ kind: .End, label: "EOF" };
    }

    static fn emptyNode(): DebugNode {
        return DebugNode{ kind: .Empty, label: "eps" };
    }

    static fn anyNode(): DebugNode {
        return DebugNode{ kind: .Any, label: "ANY" };
    }

    static fn custom(name: string): DebugNode {
        return DebugNode{ kind: .Custom, label: name };
    }

    static fn regexNode(pat: string): DebugNode {
        return DebugNode{ kind: .Regex, label: pat };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.children.items.len) : (i += 1) {
            _.children.items[i].deinit(alloc);
        }
        _.children.deinit(alloc);
    }

    fn addChild(*_, alloc: std.mem.Allocator, child: DebugNode)! {
        try _.children.append(alloc, child);
    }

    /// Render this grammar node as an EBNF string.
    fn toEbnf(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeEbnf(alloc, *out, 0);
        return out.toOwnedSlice(alloc);
    }

    fn writeEbnf(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize)! {
        if (depth > 32) {
            try out.appendSlice(alloc, "...");
            return;
        }
        switch (_.kind) {
            .Token => try out.print(alloc, "\"{s}\"", .{_.label}),
            .OneOf => try out.print(alloc, "[{s}]", .{_.label}),
            .NoneOf => try out.print(alloc, "[^{s}]", .{_.label}),
            .Any => try out.appendSlice(alloc, "ANY"),
            .End => try out.appendSlice(alloc, "EOF"),
            .Empty => try out.appendSlice(alloc, "()"),
            .Regex => try out.print(alloc, "/{s}/", .{_.label}),
            .Custom => try out.print(alloc, "<{s}>", .{_.label}),
            .Recursive => try out.print(alloc, "@rec({s})", .{_.label}),
            .Labelled => {
                if (_.children.items.len == 0) {
                    try out.appendSlice(alloc, _.label);
                } else {
                    try out.print(alloc, "{s} = ", .{_.label});
                    try _.children.items[0].writeEbnf(alloc, out, depth + 1);
                }
            },
            .Seq => {
                try out.append(alloc, '(');
                let i: usize = 0;
                while (i < _.children.items.len) : (i += 1) {
                    if (i > 0) try out.appendSlice(alloc, " ");
                    try _.children.items[i].writeEbnf(alloc, out, depth + 1);
                }
                try out.append(alloc, ')');
            },
            .Choice => {
                try out.append(alloc, '(');
                let i: usize = 0;
                while (i < _.children.items.len) : (i += 1) {
                    if (i > 0) try out.appendSlice(alloc, " | ");
                    try _.children.items[i].writeEbnf(alloc, out, depth + 1);
                }
                try out.append(alloc, ')');
            },
            .Repeat => {
                if (_.children.items.len > 0) {
                    try _.children.items[0].writeEbnf(alloc, out, depth + 1);
                }
                if (_.min_rep == 0 && _.max_rep == null) {
                    try out.append(alloc, '*');
                } else if (_.min_rep == 1 && _.max_rep == null) {
                    try out.append(alloc, '+');
                } else if (mx := _.max_rep) {
                    try out.print(alloc, "{{{d},{d}}}", .{ _.min_rep, mx });
                } else {
                    try out.print(alloc, "{{{d},}}", .{_.min_rep});
                }
            },
            .Optional => {
                if (_.children.items.len > 0) {
                    try _.children.items[0].writeEbnf(alloc, out, depth + 1);
                }
                try out.append(alloc, '?');
            },
            .Negated => {
                try out.append(alloc, '!');
                if (_.children.items.len > 0) {
                    try _.children.items[0].writeEbnf(alloc, out, depth + 1);
                }
            },
            .Lookahead => {
                try out.append(alloc, '&');
                if (_.children.items.len > 0) {
                    try _.children.items[0].writeEbnf(alloc, out, depth + 1);
                }
            },
            .Pratt => try out.print(alloc, "pratt({s})", .{_.label}),
        }
    }
}

/// Kind of trace event recorded during debug parsing.
pub enum TraceEventKind {
    Enter,
    ExitOk,
    ExitErr,
    MemoHit,
    Recover,
}

/// Single runtime trace event emitted by the parser engine when tracing is enabled.
pub struct TraceEvent {
    kind: TraceEventKind,
    parser_id: usize,
    name: string,
    depth: usize,
    offset: usize,
    span: SimpleSpan,

    static fn enter(parser_id: usize, name: string, depth: usize, offset: usize): TraceEvent {
        return TraceEvent{
            kind: .Enter,
            parser_id: parser_id,
            name: name,
            depth: depth,
            offset: offset,
            span: SimpleSpan.splat(offset),
        };
    }

    static fn exitOk(parser_id: usize, name: string, depth: usize, span: SimpleSpan): TraceEvent {
        return TraceEvent{
            kind: .ExitOk,
            parser_id: parser_id,
            name: name,
            depth: depth,
            offset: span.end,
            span: span,
        };
    }

    static fn exitErr(parser_id: usize, name: string, depth: usize, offset: usize): TraceEvent {
        return TraceEvent{
            kind: .ExitErr,
            parser_id: parser_id,
            name: name,
            depth: depth,
            offset: offset,
            span: SimpleSpan.splat(offset),
        };
    }

    static fn memoHit(parser_id: usize, name: string, depth: usize, offset: usize): TraceEvent {
        return TraceEvent{
            kind: .MemoHit,
            parser_id: parser_id,
            name: name,
            depth: depth,
            offset: offset,
            span: SimpleSpan.splat(offset),
        };
    }

    static fn recover(parser_id: usize, name: string, depth: usize, span: SimpleSpan): TraceEvent {
        return TraceEvent{
            kind: .Recover,
            parser_id: parser_id,
            name: name,
            depth: depth,
            offset: span.end,
            span: span,
        };
    }
}

/// Trace log capturing parser enter/exit/memo/recovery events for debugging grammars.
pub struct DebugTrace {
    events: std.ArrayListUnmanaged(TraceEvent) = .empty,
    enabled: bool = false,
    max_events: usize = 4096,

    static fn init(enabled: bool): DebugTrace {
        return DebugTrace{
            events: .empty,
            enabled: enabled,
            max_events: 4096,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.events.deinit(alloc);
    }

    fn record(*_, alloc: std.mem.Allocator, ev: TraceEvent)! {
        if (!_.enabled) return;
        if (_.events.items.len >= _.max_events) return;
        try _.events.append(alloc, ev);
    }

    fn len(): usize {
        return _.events.items.len;
    }

    fn clear(*_) {
        _.events.clearRetainingCapacity();
    }

    /// Format the recorded trace as an indented call tree.
    fn format(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.events.items.len) : (i += 1) {
            const ev = _.events.items[i];
            let d: usize = 0;
            while (d < ev.depth) : (d += 1) {
                try out.appendSlice(alloc, "  ");
            }
            const tag_str: string = switch (ev.kind) {
                .Enter => "->",
                .ExitOk => "OK",
                .ExitErr => "ERR",
                .MemoHit => "MEMO",
                .Recover => "RECOVER",
            };
            try out.print(alloc, "{s} [{d}] {s} @{d}\n", .{ tag_str, ev.parser_id, ev.name, ev.offset });
        }
        return out.toOwnedSlice(alloc);
    }
}
