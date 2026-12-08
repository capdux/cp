// ProgressTracker, StringWriter, and TransferWatchdog for basic-ftp.
const std = @import("std");
import { FtpErrorKind } from "./control.cp";

pub enum ProgressType {
    Upload,
    Download,
    List,
    ListUpload,
    ListDownload,
}

pub struct ProgressInfo {
    name: []const u8 = "",
    transfer_type: ProgressType = ProgressType.Download,
    bytes: u64 = 0,
    bytes_overall: u64 = 0,
}

pub const ProgressCallback = *const fn (info: ProgressInfo, ctx: usize) void;

pub struct ProgressTracker {
    bytes_overall: u64 = 0,
    bytes_current: u64 = 0,
    current_name: []const u8 = "",
    current_type: ProgressType = ProgressType.Download,
    active: bool = false,
    callback: ProgressCallback? = null,
    callback_ctx: usize = 0,

    pub static fn init(): ProgressTracker {
        return ProgressTracker{};
    }

    pub fn reportTo(*_, cb: ProgressCallback?, ctx: usize) {
        _.callback = cb;
        _.callback_ctx = ctx;
    }

    pub fn start(*_, name: []const u8, transfer_type: ProgressType) {
        _.current_name = name;
        _.current_type = transfer_type;
        _.bytes_current = 0;
        _.active = true;
        _.emit();
    }

    pub fn update(*_, delta_bytes: u64) {
        if (!_.active) return;
        _.bytes_current += delta_bytes;
        _.bytes_overall += delta_bytes;
        _.emit();
    }

    pub fn stop(*_) {
        if (_.active) {
            _.emit();
            _.active = false;
        }
    }

    pub fn resetOverall(*_) {
        _.bytes_overall = 0;
        _.bytes_current = 0;
    }

    pub fn snapshot(): ProgressInfo {
        return ProgressInfo{
            .name = _.current_name,
            .transfer_type = _.current_type,
            .bytes = _.bytes_current,
            .bytes_overall = _.bytes_overall,
        };
    }

    fn emit() {
        if (cb := _.callback) {
            cb(_.snapshot(), _.callback_ctx);
        }
    }
}

/// Bounded in-memory string accumulator (used for directory listings and small responses).
pub struct StringWriter {
    buf: std.ArrayListUnmanaged(u8) = .empty,
    allocator: std.mem.Allocator,
    max_bytes: usize = 16 * 1024 * 1024,

    pub static fn init(allocator: std.mem.Allocator, max_bytes: usize): StringWriter {
        return StringWriter{
            .buf = .empty,
            .allocator = allocator,
            .max_bytes = max_bytes,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn write(*_, chunk: []const u8): !void {
        if (_.buf.items.len + chunk.len > _.max_bytes) {
            return FtpErrorKind.FtpListingTooLarge;
        }
        try _.buf.appendSlice(_.allocator, chunk);
    }

    pub fn text(): []const u8 {
        return _.buf.items;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }
}

/// Watchdog that monitors transfer inactivity against a configurable timeout in milliseconds.
pub struct TransferWatchdog {
    timeout_ms: u64 = 30000,
    last_activity_ms: u64 = 0,
    started: bool = false,
    timed_out: bool = false,

    pub static fn init(timeout_ms: u64): TransferWatchdog {
        return TransferWatchdog{
            .timeout_ms = timeout_ms,
            .last_activity_ms = 0,
            .started = false,
            .timed_out = false,
        };
    }

    pub fn start(*_, now_ms: u64) {
        _.last_activity_ms = now_ms;
        _.started = true;
        _.timed_out = false;
    }

    pub fn kick(*_, now_ms: u64) {
        _.last_activity_ms = now_ms;
        _.timed_out = false;
    }

    pub fn check(*_, now_ms: u64): bool {
        if (!_.started or _.timeout_ms == 0) return false;
        if (now_ms >= _.last_activity_ms and (now_ms - _.last_activity_ms) >= _.timeout_ms) {
            _.timed_out = true;
            return true;
        }
        return false;
    }

    pub fn stop(*_) {
        _.started = false;
    }

    pub fn isTimedOut(): bool {
        return _.timed_out;
    }
}
