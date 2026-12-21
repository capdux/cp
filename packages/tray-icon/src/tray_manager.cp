// TrayIconManager, Balloon notifications, Animation frames, and DoubleClick synthesizer
const std = @import("std");
import { TrayIconError, TrayIconId } from "./error.cp";
import { Icon } from "./icon.cp";
import {
    PhysicalPosition,
    Rect,
    MouseButton,
    MouseButtonState,
    TrayIconEvent,
    TrayIconEventKind,
    TrayIconEventChannel,
} from "./events.cp";
import { TrayIcon } from "./tray_icon.cp";

pub enum BalloonIconKind: u32 {
    None = 0,
    Info = 1,
    Warning = 2,
    Error = 3,
    User = 4,
}

pub struct BalloonNotification {
    pub title: []u8,
    pub body: []u8,
    pub icon_kind: BalloonIconKind,
    pub timeout_ms: u32,
    pub no_sound: bool,

    pub static fn init(
        allocator: std.mem.Allocator,
        title: []const u8,
        body: []const u8,
        icon_kind: BalloonIconKind,
        timeout_ms: u32,
    ): !BalloonNotification {
        const t = try unsafe { allocator.dupe(u8, title) };
        errdefer { unsafe { allocator.free(t); } }
        const b = try unsafe { allocator.dupe(u8, body) };
        return BalloonNotification {
            title: t,
            body: b,
            icon_kind: icon_kind,
            timeout_ms: timeout_ms,
            no_sound: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.title); }
        unsafe { allocator.free(_.body); }
    }
}

/// Animated sequence of tray icons (for sync/progress/status indicators).
pub struct TrayIconAnimation {
    pub frames: std.ArrayList(Icon),
    pub frame_interval_ms: u64,
    pub current_frame: usize,
    pub elapsed_ms: u64,
    pub looping: bool,
    pub running: bool,

    pub static fn init(frame_interval_ms: u64, looping: bool): TrayIconAnimation {
        return TrayIconAnimation {
            frames: .empty,
            frame_interval_ms: if (frame_interval_ms == 0) 100 else frame_interval_ms,
            current_frame: 0,
            elapsed_ms: 0,
            looping: looping,
            running: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*fr of _.frames.items) {
            fr.deinit(allocator);
        }
        _.frames.deinit(allocator);
    }

    pub fn addFrame(*_, allocator: std.mem.Allocator, icon: Icon): !void {
        try _.frames.append(allocator, try icon.clone(allocator));
    }

    pub fn start(*_) {
        _.running = true;
        _.current_frame = 0;
        _.elapsed_ms = 0;
    }

    pub fn stop(*_) {
        _.running = false;
    }

    /// Advance animation clock by `delta_ms`; returns true if the active frame changed.
    pub fn tick(*_, delta_ms: u64): bool {
        if (!_.running or _.frames.items.len <= 1) return false;
        _.elapsed_ms += delta_ms;
        if (_.elapsed_ms < _.frame_interval_ms) return false;
        const steps = _.elapsed_ms / _.frame_interval_ms;
        _.elapsed_ms = _.elapsed_ms % _.frame_interval_ms;
        const next_idx = _.current_frame + @as(usize, @truncate(steps));
        if (_.looping) {
            _.current_frame = next_idx % _.frames.items.len;
            return true;
        }
        if (next_idx >= _.frames.items.len) {
            _.current_frame = _.frames.items.len - 1;
            _.running = false;
            return true;
        }
        _.current_frame = next_idx;
        return true;
    }

    pub fn currentIcon(*_): (*const Icon)? {
        if (_.frames.items.len == 0) return null;
        return &_.frames.items[_.current_frame];
    }
}

/// Detects double-click gestures across backends that only report single click timestamps.
pub struct DoubleClickDetector {
    pub threshold_ms: u64,
    pub max_distance_px: f64,
    pub has_last: bool,
    pub last_time_ms: u64,
    pub last_button: MouseButton,
    pub last_pos: PhysicalPosition,

    pub static fn init(threshold_ms: u64, max_distance_px: f64): DoubleClickDetector {
        return DoubleClickDetector {
            threshold_ms: threshold_ms,
            max_distance_px: max_distance_px,
            has_last: false,
            last_time_ms: 0,
            last_button: MouseButton.Left,
            last_pos: PhysicalPosition.init(0.0, 0.0),
        };
    }

    pub fn recordClick(*_, button: MouseButton, pos: PhysicalPosition, timestamp_ms: u64): bool {
        if (_.has_last and _.last_button == button and timestamp_ms >= _.last_time_ms) {
            const dt = timestamp_ms - _.last_time_ms;
            const dist = _.last_pos.distanceTo(pos);
            if (dt <= _.threshold_ms and dist <= _.max_distance_px) {
                _.has_last = false;
                return true;
            }
        }
        _.has_last = true;
        _.last_time_ms = timestamp_ms;
        _.last_button = button;
        _.last_pos = pos;
        return false;
    }

    pub fn reset(*_) {
        _.has_last = false;
    }
}

/// Registry managing multiple active TrayIcon instances by unique TrayIconId.
pub struct TrayIconManager {
    pub icons: std.ArrayList(TrayIcon),
    pub notifications: std.ArrayList(BalloonNotification),

    pub static fn init(): TrayIconManager {
        return TrayIconManager {
            icons: .empty,
            notifications: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*ic of _.icons.items) {
            ic.deinit(allocator);
        }
        _.icons.deinit(allocator);
        for (*n of _.notifications.items) {
            n.deinit(allocator);
        }
        _.notifications.deinit(allocator);
    }

    pub fn register(*_, allocator: std.mem.Allocator, tray: TrayIcon): !void {
        for (existing of _.icons.items) {
            if (existing.id.eql(tray.id)) {
                return TrayIconError.DuplicateId;
            }
        }
        try _.icons.append(allocator, tray);
    }

    pub fn findMut(*_, id: []const u8): (*TrayIcon)? {
        let i: usize = 0;
        while (i < _.icons.items.len) : (i += 1) {
            if (_.icons.items[i].id.eqlStr(id)) {
                return &_.icons.items[i];
            }
        }
        return null;
    }

    pub fn remove(*_, allocator: std.mem.Allocator, id: []const u8): bool {
        let i: usize = 0;
        while (i < _.icons.items.len) : (i += 1) {
            if (_.icons.items[i].id.eqlStr(id)) {
                let removed = _.icons.orderedRemove(i);
                removed.deinit(allocator);
                return true;
            }
        }
        return false;
    }

    pub fn postBalloon(*_, allocator: std.mem.Allocator, notif: BalloonNotification): !void {
        try _.notifications.append(allocator, notif);
    }

    pub fn count(): usize {
        return _.icons.items.len;
    }

    pub fn visibleCount(): usize {
        let c: usize = 0;
        for (ic of _.icons.items) {
            if (ic.is_visible) c += 1;
        }
        return c;
    }
}
