// Message ring buffer and severity levels (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";

/// Severity of a progress log message.
pub enum MessageLevel {
    Info,
    Failure,
    Success,

    pub fn label(): []const u8 {
        if (_ == MessageLevel.Info) return "INFO";
        if (_ == MessageLevel.Failure) return "FAIL";
        return "DONE";
    }

    pub fn shortTag(): []const u8 {
        if (_ == MessageLevel.Info) return "i";
        if (_ == MessageLevel.Failure) return "!";
        return "+";
    }

    pub fn priority(): u8 {
        if (_ == MessageLevel.Info) return 0;
        if (_ == MessageLevel.Failure) return 1;
        return 2;
    }
}

/// A message stored alongside a progress tree (named `LogMessage` to avoid collision with runtime `Message`).
pub struct LogMessage {
    pub time_ms: i64,
    pub level: MessageLevel,
    pub origin: []const u8,
    pub text: []const u8,

    pub static fn create(time_ms: i64, level: MessageLevel, origin: []const u8, text: []const u8): LogMessage {
        return LogMessage{
            time_ms: time_ms,
            level: level,
            origin: origin,
            text: text,
        };
    }

    pub static fn now(level: MessageLevel, origin: []const u8, text: []const u8): LogMessage {
        return LogMessage{
            time_ms: 0,
            level: level,
            origin: origin,
            text: text,
        };
    }

    pub fn cloneOwned(allocator: std.mem.Allocator): !LogMessage {
        const orig_copy = try unsafe { allocator.dupe(u8, _.origin) };
        errdefer { unsafe { allocator.free(orig_copy); } }
        const text_copy = try unsafe { allocator.dupe(u8, _.text) };
        return LogMessage{
            time_ms: _.time_ms,
            level: _.level,
            origin: orig_copy,
            text: text_copy,
        };
    }

    pub fn freeOwned(*_, allocator: std.mem.Allocator) {
        if (_.origin.len > 0) unsafe { allocator.free(_.origin); }
        if (_.text.len > 0) unsafe { allocator.free(_.text); }
        _.origin = "";
        _.text = "";
    }

    pub fn eql(other: LogMessage): bool {
        return _.time_ms == other.time_ms &&
            _.level == other.level &&
            std.mem.eql(u8, _.origin, other.origin) &&
            std.mem.eql(u8, _.text, other.text);
    }
}

/// Tracks cursor state between incremental `copyNew` calls on a `MessageRingBuffer`.
pub struct MessageCopyState {
    pub cursor: usize,
    pub buf_len: usize,
    pub total: usize,

    pub static fn zero(): MessageCopyState {
        return MessageCopyState{ cursor: 0, buf_len: 0, total: 0 };
    }

    pub fn eql(other: MessageCopyState): bool {
        return _.cursor == other.cursor && _.buf_len == other.buf_len && _.total == other.total;
    }
}

/// Fixed-capacity ring buffer for `LogMessage` items.
pub struct MessageRingBuffer {
    pub allocator: std.mem.Allocator,
    pub buf: List<LogMessage>,
    pub max_capacity: usize,
    pub cursor: usize,
    pub total: usize,

    pub static fn withCapacity(allocator: std.mem.Allocator, cap_val: usize): MessageRingBuffer {
        const cap = if (cap_val == 0) 1 else cap_val;
        return MessageRingBuffer{
            allocator: allocator,
            buf: List<LogMessage>.new(),
            max_capacity: cap,
            cursor: 0,
            total: 0,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.buf.len) {
            _.buf.ptr[i].freeOwned(_.allocator);
        }
        _.buf.deinit();
    }

    pub fn len(): usize {
        return _.buf.len;
    }

    pub fn capacity(): usize {
        return _.max_capacity;
    }

    pub fn isEmpty(): bool {
        return _.buf.len == 0;
    }

    pub fn totalReceived(): usize {
        return _.total;
    }

    fn hasCapacity(): bool {
        return _.buf.len < _.max_capacity;
    }

    /// Push a message into the ring buffer, overwriting the oldest entry when full.
    pub fn pushOverwrite(*_, time_ms: i64, level: MessageLevel, origin: []const u8, text: []const u8): !void {
        const orig_copy = try unsafe { _.allocator.dupe(u8, origin) };
        errdefer { unsafe { _.allocator.free(orig_copy); } }
        const text_copy = try unsafe { _.allocator.dupe(u8, text) };
        const msg = LogMessage{
            time_ms: time_ms,
            level: level,
            origin: orig_copy,
            text: text_copy,
        };
        if (_.hasCapacity()) {
            _.buf.push(msg);
        } else {
            _.buf.ptr[_.cursor].freeOwned(_.allocator);
            _.buf.ptr[_.cursor] = msg;
            _.cursor = (_.cursor + 1) % _.buf.len;
        }
        _.total +%= 1;
    }

    /// Clear all stored messages and reset cursor/total.
    pub fn clear(*_) {
        for (i of 0.._.buf.len) {
            _.buf.ptr[i].freeOwned(_.allocator);
        }
        _.buf.clear();
        _.cursor = 0;
        _.total = 0;
    }

    /// Copy all messages in chronological order into `out` (borrowing slices from the ring buffer).
    pub fn copyAll(out: *List<LogMessage>) {
        out.clear();
        if (_.buf.len == 0) return;
        const start = _.cursor % _.buf.len;
        let i: usize = start;
        while (i < _.buf.len) {
            out.push(_.buf.ptr[i]);
            i += 1;
        }
        if (start != 0) {
            let j: usize = 0;
            while (j < start) {
                out.push(_.buf.ptr[j]);
                j += 1;
            }
        }
    }

    /// Copy only messages added since `previous` into `out`, returning the updated copy state.
    pub fn copyNew(out: *List<LogMessage>, previous: MessageCopyState?): MessageCopyState {
        out.clear();
        if (prev := previous) {
            const delta: usize = if (_.total >= prev.total) _.total - prev.total else _.max_capacity;
            if (delta >= _.max_capacity) {
                _.copyAll(out);
            } else if (_.buf.len > 0) {
                const new_below_cap: usize = if (_.buf.len >= prev.buf_len) _.buf.len - prev.buf_len else 0;
                const cur_i: isize = @intCast(_.cursor);
                const prev_i: isize = @intCast(prev.cursor);
                const ofs: isize = cur_i - prev_i;
                if (ofs == 0) {
                    const start = _.buf.len - new_below_cap;
                    let i: usize = start;
                    while (i < _.buf.len) {
                        out.push(_.buf.ptr[i]);
                        i += 1;
                    }
                } else if (ofs > 0) {
                    const start = prev.cursor % _.buf.len;
                    let i: usize = start;
                    while (i < _.cursor) {
                        out.push(_.buf.ptr[i]);
                        i += 1;
                    }
                } else {
                    const start = prev.cursor % _.buf.len;
                    let i: usize = start;
                    while (i < _.buf.len) {
                        out.push(_.buf.ptr[i]);
                        i += 1;
                    }
                    let j: usize = 0;
                    while (j < _.cursor) {
                        out.push(_.buf.ptr[j]);
                        j += 1;
                    }
                }
            }
        } else {
            _.copyAll(out);
        }
        return MessageCopyState{
            cursor: _.cursor,
            buf_len: _.buf.len,
            total: _.total,
        };
    }

    /// Return the most recently pushed message, if any.
    pub fn latest(): LogMessage? {
        if (_.buf.len == 0) return null;
        if (_.buf.len < _.max_capacity && _.cursor == 0) {
            return _.buf.ptr[_.buf.len - 1];
        }
        const idx = if (_.cursor == 0) _.buf.len - 1 else _.cursor - 1;
        return _.buf.ptr[idx];
    }

    /// Count how many stored messages match `level`.
    pub fn countByLevel(level: MessageLevel): usize {
        let count: usize = 0;
        for (i of 0.._.buf.len) {
            if (_.buf.ptr[i].level == level) count += 1;
        }
        return count;
    }
}
