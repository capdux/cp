// tray-icon errors, monotonic counter, and TrayIconId
// Ported from crates.io/tray-icon@0.28.0 (error.rs, counter.rs, tray_icon_id.rs)
const std = @import("std");

pub const TrayIconError = error{
    OsError,
    IconNotFound,
    InvalidIcon,
    ByteCountNotDivisibleBy4,
    DimensionsVsPixelCount,
    NotOnMainThread,
    BackendNotInitialized,
    MenuNotAttached,
    DuplicateId,
    EmptyQueue,
    OutOfMemory,
    InvalidArgument,
};

pub fn describeTrayError(err: TrayIconError): []const u8 {
    return switch (err) {
        TrayIconError.OsError => "Underlying OS tray service returned an error.",
        TrayIconError.IconNotFound => "Requested icon resource or file path could not be found.",
        TrayIconError.InvalidIcon => "Icon pixel buffer or format is invalid.",
        TrayIconError.ByteCountNotDivisibleBy4 => "RGBA byte length is not divisible by 4.",
        TrayIconError.DimensionsVsPixelCount => "Icon dimensions do not match RGBA pixel count.",
        TrayIconError.NotOnMainThread => "Tray icon must be created on the UI main thread.",
        TrayIconError.BackendNotInitialized => "Platform tray backend has not been initialized.",
        TrayIconError.MenuNotAttached => "No context menu is attached to this tray icon.",
        TrayIconError.DuplicateId => "A tray icon with this identifier already exists.",
        TrayIconError.EmptyQueue => "Tray event queue is empty.",
        TrayIconError.OutOfMemory => "Memory allocation failed.",
        TrayIconError.InvalidArgument => "Invalid argument provided to tray icon API.",
    };
}

/// Thread-safe monotonic counter matching `crate::counter::Counter`.
pub struct Counter {
    pub value: std.atomic.Value(u32),

    pub static fn init(start: u32): Counter {
        return Counter { value: std.atomic.Value(u32).init(start) };
    }

    pub fn next(*_): u32 {
        return _.value.fetchAdd(1, .monotonic);
    }

    pub fn current(): u32 {
        return _.value.load(.monotonic);
    }

    pub fn reset(*_, v: u32) {
        _.value.store(v, .monotonic);
    }
}

/// Unique string identifier for a TrayIcon (`tray_icon::TrayIconId`).
pub struct TrayIconId {
    pub value: []u8,

    pub static fn init(allocator: std.mem.Allocator, id: []const u8): !TrayIconId {
        const dup = try unsafe { allocator.dupe(u8, id) };
        return TrayIconId { value: dup };
    }

    pub static fn fromCounter(allocator: std.mem.Allocator, counter: *Counter): !TrayIconId {
        const n = counter.next();
        const text = try std.fmt.allocPrint(allocator, "{d}", .{n});
        return TrayIconId { value: text };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.value); }
    }

    pub fn clone(allocator: std.mem.Allocator): !TrayIconId {
        return TrayIconId.init(allocator, _.value);
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }

    pub fn eql(other: TrayIconId): bool {
        return std.mem.eql(u8, _.value, other.value);
    }

    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.value, other);
    }

    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        for (b of _.value) {
            h ^= @as(u64, b);
            h = h *% 1099511628211;
        }
        return h;
    }
}
