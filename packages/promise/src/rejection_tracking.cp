import { bytesEq } from "cap:bin";
import { PromiseValue } from "./value.cp";
const std = @import("std");

pub const RejectionHookFn = *const fn (ctx: ?*anyopaque, display_id: usize, reason: PromiseValue) void;

pub struct RejectionTrackingOptions {
    pub all_rejections: bool = true,
    pub default_delay_ms: u64 = 2000,
    pub whitelist_delay_ms: u64 = 100,
    pub on_unhandled: RejectionHookFn? = null,
    pub on_handled: RejectionHookFn? = null,
    pub ctx: (*anyopaque)? = null,
}

pub struct TrackedRejection {
    pub rejection_id: usize,
    pub display_id: usize? = null,
    pub reason: PromiseValue,
    pub deadline_ms: u64,
    pub logged: bool = false,
    pub active: bool = true,
}

pub fn isWhitelistReason(reason: PromiseValue): bool {
    if (msg := reason.asStr()) {
        if (std.mem.indexOf(u8, msg, "TypeError") != null) return true;
        if (std.mem.indexOf(u8, msg, "ReferenceError") != null) return true;
        if (std.mem.indexOf(u8, msg, "RangeError") != null) return true;
    }
    return false;
}

pub struct RejectionTracker {
    allocator: std.mem.Allocator,
    pub enabled: bool = false,
    pub options: RejectionTrackingOptions = RejectionTrackingOptions{},
    next_id: usize = 0,
    next_display_id: usize = 0,
    pub unhandled_logged: usize = 0,
    pub late_handled: usize = 0,
    entries: std.ArrayListUnmanaged(TrackedRejection),

    pub static fn init(allocator: std.mem.Allocator): RejectionTracker {
        return RejectionTracker{ .allocator = allocator, .entries = .empty };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn enable(*_, opts: RejectionTrackingOptions) {
        _.disable();
        _.enabled = true;
        _.options = opts;
    }

    pub fn disable(*_) {
        _.enabled = false;
        _.entries.clearRetainingCapacity();
        _.next_id = 0;
        _.next_display_id = 0;
    }

    pub fn onReject(*_, reason: PromiseValue, now_ms: u64): !usize? {
        if (!_.enabled) return null;
        const id = _.next_id;
        _.next_id += 1;
        const delay = if (isWhitelistReason(reason)) _.options.whitelist_delay_ms else _.options.default_delay_ms;
        try _.entries.append(_.allocator, TrackedRejection{
            .rejection_id = id,
            .reason = reason,
            .deadline_ms = now_ms + delay,
        });
        return id;
    }

    pub fn onHandle(*_, rejection_id: usize) {
        if (!_.enabled) return;
        for (*e in _.entries.items) {
            if (e.active and e.rejection_id == rejection_id) {
                if (e.logged) {
                    _.late_handled += 1;
                    if (cb := _.options.on_handled) {
                        cb(_.options.ctx, e.display_id ?? 0, e.reason);
                    }
                }
                e.active = false;
                return;
            }
        }
    }

    pub fn tick(*_, now_ms: u64): usize {
        if (!_.enabled) return 0;
        let fired: usize = 0;
        for (*e in _.entries.items) {
            if (e.active and !e.logged and now_ms >= e.deadline_ms) {
                if (_.options.all_rejections or isWhitelistReason(e.reason)) {
                    const disp = _.next_display_id;
                    _.next_display_id += 1;
                    e.display_id = disp;
                    e.logged = true;
                    _.unhandled_logged += 1;
                    fired += 1;
                    if (cb := _.options.on_unhandled) {
                        cb(_.options.ctx, disp, e.reason);
                    }
                }
            }
        }
        return fired;
    }

    pub fn activeCount(): usize {
        let count: usize = 0;
        for (e in _.entries.items) {
            if (e.active) count += 1;
        }
        return count;
    }
}
