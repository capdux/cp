// Hierarchical parser trace debugger (TreeDebugger).
// Mirrors crates.io/pear src/debug.rs.

const std = @import("std");
import { ParserInfo } from "./error.cp";

pub enum TraceStatus {
    Running,
    Ok,
    Err,
}

/// A single node in the parser execution trace tree.
pub struct TraceNode {
    pub parserName: string;
    pub raw: bool;
    pub startOffset: usize;
    pub endOffset: usize;
    pub depth: usize;
    pub status: TraceStatus;
    pub parentIdx: usize?;
}

/// Records hierarchical enter/exit events during parser execution for debugging.
pub struct TreeDebugger {
    allocator: std.mem.Allocator;
    pub nodes: std.ArrayListUnmanaged(TraceNode);
    activeStack: std.ArrayListUnmanaged(usize);
    pub enabled: bool;

    pub static fn init(allocator: std.mem.Allocator): TreeDebugger {
        return TreeDebugger{
            .allocator = allocator,
            .nodes = std.ArrayListUnmanaged(TraceNode).empty,
            .activeStack = std.ArrayListUnmanaged(usize).empty,
            .enabled = true,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.activeStack.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.activeStack.clearRetainingCapacity();
    }

    pub fn onEntry(*_, info: ParserInfo, offset: usize) {
        if (!_.enabled) {
            return;
        }
        const depth = _.activeStack.items.len;
        const parentIdx: usize? = if (depth > 0) _.activeStack.items[depth - 1] else null;
        const idx = _.nodes.items.len;
        _.nodes.append(_.allocator, TraceNode{
            .parserName = info.name,
            .raw = info.raw,
            .startOffset = offset,
            .endOffset = offset,
            .depth = depth,
            .status = .Running,
            .parentIdx = parentIdx,
        }) catch return;
        _.activeStack.append(_.allocator, idx) catch return;
    }

    pub fn onExit(*_, ok: bool, offset: usize) {
        if (!_.enabled) {
            return;
        }
        if (_.activeStack.items.len == 0) {
            return;
        }
        const idx = _.activeStack.pop().?;
        if (idx < _.nodes.items.len) {
            _.nodes.items[idx].endOffset = offset;
            _.nodes.items[idx].status = if (ok) .Ok else .Err;
        }
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn currentDepth(): usize {
        return _.activeStack.items.len;
    }

    /// Formats the recorded parse tree into a human-readable indented string.
    pub fn formatTreeAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let tmp: [256]u8 = undefined;
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            const node = _.nodes.items[i];
            let d: usize = 0;
            while (d < node.depth) : (d += 1) {
                try out.appendSlice(allocator, "  ");
            }
            const tag = switch (node.status) {
                .Running => "...",
                .Ok => "OK",
                .Err => "ERR",
            };
            const line = std.fmt.bufPrint(&tmp, "[{s}] {s} ({d}..{d})\n", .{ tag, node.parserName, node.startOffset, node.endOffset }) catch "node\n";
            try out.appendSlice(allocator, line);
        }
        return out.toOwnedSlice(allocator);
    }
}
