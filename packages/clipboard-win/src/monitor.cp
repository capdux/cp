// clipboard_win::monitor — Clipboard change monitor & sequence number tracker (src/monitor.rs)
const std = @import("std");
import { RawClipboard } from "./raw.cp";
import { ClipboardError } from "./types.cp";

/// Event emitted by `Monitor` when the clipboard sequence number advances.
pub struct MonitorEvent {
    pub previous_seq: u32,
    pub current_seq: u32,
    pub format_count: usize,

    pub fn delta(): u32 {
        return if (_.current_seq >= _.previous_seq) _.current_seq - _.previous_seq else 0;
    }
}

/// Clipboard change listener mirroring `clipboard_win::Monitor` (`AddClipboardFormatListener`).
pub struct Monitor {
    pub last_seq: u32,
    pub active: bool,
    pub events_seen: u64,
    pub history: std.ArrayList(MonitorEvent),

    pub static fn init(clip: *const RawClipboard): Monitor {
        return .{
            .last_seq = clip.seqNum(),
            .active = true,
            .events_seen = 0,
            .history = .empty,
        };
    }

    /// Check whether the clipboard changed since the last observation (`try_recv`).
    pub fn pollChange(*_, allocator: std.mem.Allocator, clip: *const RawClipboard): !((MonitorEvent)?) {
        if (!_.active) return ClipboardError.MonitorShutdown;
        const cur = clip.seqNum();
        if (cur == _.last_seq) return null;
        const ev = MonitorEvent{
            .previous_seq = _.last_seq,
            .current_seq = cur,
            .format_count = clip.countFormats(),
        };
        _.last_seq = cur;
        _.events_seen += 1;
        try _.history.append(allocator, ev);
        return ev;
    }

    /// Shut down the monitor (`Shutdown::signal`).
    pub fn shutdown(*_) {
        _.active = false;
    }

    pub fn isActive(): bool {
        return _.active;
    }

    pub fn totalEvents(): u64 {
        return _.events_seen;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.active = false;
        _.history.deinit(allocator);
    }
}
