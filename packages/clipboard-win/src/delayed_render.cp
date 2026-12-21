// clipboard_win::delayed_render — Delayed clipboard rendering (WM_RENDERFORMAT) & history ring buffer
const std = @import("std");
import { RawClipboard } from "./raw.cp";
import { ClipboardError, ClipboardOptions } from "./types.cp";

/// Callback invoked on demand when a delayed clipboard format is requested (`WM_RENDERFORMAT`).
pub const DelayedRenderFn = *const fn (std.mem.Allocator, *anyopaque) anyerror![]u8;

/// Single delayed-render format registration.
pub struct DelayedFormatSlot {
    pub format_id: u32,
    pub renderer: DelayedRenderFn?,
    pub user_ctx: (*anyopaque)?,
    pub rendered: bool,
    pub render_count: u32,
}

/// Manages Win32 delayed-rendering formats (`SetClipboardData(fmt, NULL)` + `WM_RENDERFORMAT` / `WM_RENDERALLFORMATS`).
pub struct DelayedRenderManager {
    pub slots: std.ArrayList(DelayedFormatSlot),

    pub static fn init(): DelayedRenderManager {
        return .{ .slots = .empty };
    }

    pub fn registerDelayed(*_, allocator: std.mem.Allocator, format_id: u32, renderer: DelayedRenderFn?, ctx: (*anyopaque)?): !void {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            if (_.slots.items[i].format_id == format_id) {
                _.slots.items[i].renderer = renderer;
                _.slots.items[i].user_ctx = ctx;
                _.slots.items[i].rendered = false;
                return;
            }
        }
        try _.slots.append(allocator, .{
            .format_id = format_id,
            .renderer = renderer,
            .user_ctx = ctx,
            .rendered = false,
            .render_count = 0,
        });
    }

    /// Materialize a single delayed format onto `clip` (handles `WM_RENDERFORMAT`).
    pub fn handleRenderFormat(*_, allocator: std.mem.Allocator, clip: *RawClipboard, format_id: u32): !bool {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            if (_.slots.items[i].format_id == format_id) {
                if (rfn := _.slots.items[i].renderer) {
                    if (ctx := _.slots.items[i].user_ctx) {
                        const data = try rfn(allocator, ctx);
                        defer { unsafe { allocator.free(data); } }
                        try clip.setBytes(allocator, format_id, data, ClipboardOptions.noClear());
                        _.slots.items[i].rendered = true;
                        _.slots.items[i].render_count += 1;
                        return true;
                    }
                }
                return false;
            }
        }
        return false;
    }

    /// Materialize all pending delayed formats onto `clip` before owner exit (handles `WM_RENDERALLFORMATS`).
    pub fn handleRenderAllFormats(*_, allocator: std.mem.Allocator, clip: *RawClipboard): !usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            if (!_.slots.items[i].rendered) {
                if (try _.handleRenderFormat(allocator, clip, _.slots.items[i].format_id)) {
                    count += 1;
                }
            }
        }
        return count;
    }

    /// Clear delayed registrations when another application claims clipboard ownership (`WM_DESTROYCLIPBOARD`).
    pub fn onDestroyClipboard(*_) {
        _.slots.clearRetainingCapacity();
    }

    pub fn pendingCount(): usize {
        let n: usize = 0;
        for (s of _.slots.items) {
            if (!s.rendered) n += 1;
        }
        return n;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.slots.deinit(allocator);
    }
}

/// Bounded clipboard text history ring buffer with consecutive-duplicate suppression.
pub struct ClipboardHistory {
    pub items: std.ArrayList([]u8),
    pub max_entries: usize,

    pub static fn init(max_entries: usize): ClipboardHistory {
        return .{
            .items = .empty,
            .max_entries = if (max_entries == 0) 1 else max_entries,
        };
    }

    pub fn record(*_, allocator: std.mem.Allocator, text: []const u8): !bool {
        if (_.items.items.len > 0) {
            const last_entry = _.items.items[_.items.items.len - 1];
            if (std.mem.eql(u8, last_entry, text)) return false;
        }
        if (_.items.items.len >= _.max_entries) {
            const evicted = _.items.orderedRemove(0);
            unsafe { allocator.free(evicted); }
        }
        try _.items.append(allocator, try unsafe { allocator.dupe(u8, text) });
        return true;
    }

    pub fn latest(): ([]const u8)? {
        if (_.items.items.len == 0) return null;
        return _.items.items[_.items.items.len - 1];
    }

    pub fn get(index: usize): ([]const u8)? {
        if (index >= _.items.items.len) return null;
        return _.items.items[index];
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (s of _.items.items) unsafe { allocator.free(s); }
        _.items.clearRetainingCapacity();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clear(allocator);
        _.items.deinit(allocator);
    }
}

/// Operation kind recorded in a `ClipboardAuditLog`.
pub const ClipboardOpKind = enum {
    Open,
    Close,
    Empty,
    Read,
    Write,
    MonitorUpdate,

    pub fn label(): []const u8 {
        return switch (_) {
            .Open => "OPEN",
            .Close => "CLOSE",
            .Empty => "EMPTY",
            .Read => "READ",
            .Write => "WRITE",
            .MonitorUpdate => "UPDATE",
        };
    }
};

/// Single audit entry capturing clipboard access diagnostics.
pub struct ClipboardAuditEntry {
    pub op: ClipboardOpKind,
    pub format_id: u32,
    pub byte_count: usize,
    pub seq_num: u32,
    pub succeeded: bool,

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "[{s}] fmt={d} bytes={d} seq={d} ok={}",
            .{ _.op.label(), _.format_id, _.byte_count, _.seq_num, _.succeeded },
        );
    }
}

/// Ring-buffered audit trail for debugging clipboard contention and format usage.
pub struct ClipboardAuditLog {
    pub entries: std.ArrayList(ClipboardAuditEntry),
    pub max_entries: usize,

    pub static fn init(max_entries: usize): ClipboardAuditLog {
        return .{
            .entries = .empty,
            .max_entries = if (max_entries == 0) 16 else max_entries,
        };
    }

    pub fn append(*_, allocator: std.mem.Allocator, entry: ClipboardAuditEntry): !void {
        if (_.entries.items.len >= _.max_entries) {
            * = _.entries.orderedRemove(0);
        }
        try _.entries.append(allocator, entry);
    }

    pub fn countByOp(op: ClipboardOpKind): usize {
        let n: usize = 0;
        for (e of _.entries.items) {
            if (e.op == op) n += 1;
        }
        return n;
    }

    pub fn failureCount(): usize {
        let n: usize = 0;
        for (e of _.entries.items) {
            if (!e.succeeded) n += 1;
        }
        return n;
    }

    pub fn totalBytesTransferred(): usize {
        let total: usize = 0;
        for (e of _.entries.items) {
            if (e.succeeded and (e.op == .Read or e.op == .Write)) {
                total += e.byte_count;
            }
        }
        return total;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn lastEntry(): ClipboardAuditEntry? {
        if (_.entries.items.len == 0) return null;
        return _.entries.items[_.entries.items.len - 1];
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }
}
