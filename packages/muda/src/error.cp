// muda core: MudaError, MenuId, MenuEvent, MenuEventChannel, and StateCell
// Ported from crates.io/muda@0.22.2 (error.rs, menu_event.rs, state_cell.rs)
const std = @import("std");

pub const MudaError = error{
    NotInitialized,
    AlreadyInitialized,
    NotMainThread,
    NotAChildOfThisMenu,
    InvalidAccelerator,
    UnsupportedModifier,
    UnsupportedKeyCode,
    InvalidIcon,
    ByteCountNotDivisibleBy4,
    DimensionsVsPixelCount,
    PlatformError,
    ItemNotFound,
    IndexOutOfBounds,
    OutOfMemory,
};

pub fn describeMudaError(err: MudaError): []const u8 {
    return switch (err) {
        .NotInitialized => "Menu is not initialized for this window.",
        .AlreadyInitialized => "Menu is already initialized for this window.",
        .NotMainThread => "Menu operations must be invoked on the UI main thread.",
        .NotAChildOfThisMenu => "Target item is not a child of this menu or submenu.",
        .InvalidAccelerator => "Invalid keyboard accelerator syntax.",
        .UnsupportedModifier => "Unknown or unsupported accelerator modifier key.",
        .UnsupportedKeyCode => "Unknown or unsupported accelerator key code.",
        .InvalidIcon => "Invalid menu item icon data.",
        .ByteCountNotDivisibleBy4 => "RGBA byte count is not divisible by 4.",
        .DimensionsVsPixelCount => "Icon dimensions do not match RGBA pixel count.",
        .PlatformError => "Underlying OS menu API returned an error.",
        .ItemNotFound => "Menu item ID was not found.",
        .IndexOutOfBounds => "Menu insertion or removal index is out of bounds.",
        .OutOfMemory => "Memory allocation failed.",
    };
}

pub struct MenuCounter {
    pub next_val: std.atomic.Value(u32),

    pub static fn init(start: u32): MenuCounter {
        return MenuCounter { next_val: std.atomic.Value(u32).init(start) };
    }

    pub fn next(*_): u32 {
        return _.next_val.fetchAdd(1, .monotonic);
    }
}

pub struct MenuId {
    pub value: []u8,

    pub static fn init(allocator: std.mem.Allocator, id: []const u8): !MenuId {
        return MenuId { value: try unsafe { allocator.dupe(u8, id) } };
    }

    pub static fn fromCounter(allocator: std.mem.Allocator, counter: *MenuCounter): !MenuId {
        const n = counter.next();
        return MenuId { value: try std.fmt.allocPrint(allocator, "{d}", .{n}) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.value); }
    }

    pub fn clone(allocator: std.mem.Allocator): !MenuId {
        return MenuId.init(allocator, _.value);
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }

    pub fn eql(other: MenuId): bool {
        return std.mem.eql(u8, _.value, other.value);
    }

    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.value, other);
    }
}

pub struct MenuEvent {
    pub id: MenuId,

    pub static fn init(allocator: std.mem.Allocator, id: []const u8): !MenuEvent {
        return MenuEvent { id: try MenuId.init(allocator, id) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.id.deinit(allocator);
    }

    pub fn idStr(): []const u8 {
        return _.id.asStr();
    }
}

pub const MenuEventHandlerFn = *const fn (user_data: usize, event: *const MenuEvent) void;

pub struct MenuEventChannel {
    pub queue: std.ArrayList(MenuEvent),
    pub handler: MenuEventHandlerFn?,
    pub handler_user_data: usize,
    pub dispatched_total: usize,

    pub static fn init(): MenuEventChannel {
        return MenuEventChannel {
            queue: .empty,
            handler: null,
            handler_user_data: 0,
            dispatched_total: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*ev of _.queue.items) ev.deinit(allocator);
        _.queue.deinit(allocator);
    }

    pub fn setEventHandler(*_, handler: MenuEventHandlerFn?, user_data: usize) {
        _.handler = handler;
        _.handler_user_data = user_data;
    }

    pub fn send(*_, allocator: std.mem.Allocator, id: []const u8): !void {
        _.dispatched_total += 1;
        const ev = try MenuEvent.init(allocator, id);
        if (cb := _.handler) {
            cb(_.handler_user_data, &ev);
            unsafe { allocator.free(ev.id.value); }
            return;
        }
        try _.queue.append(allocator, ev);
    }

    pub fn tryRecv(*_): MenuEvent? {
        if (_.queue.items.len == 0) return null;
        return _.queue.orderedRemove(0);
    }

    pub fn pendingCount(): usize {
        return _.queue.items.len;
    }
}

/// Thread-safe state cell mirroring `muda::state_cell::StateCell` for reactive menu item properties.
pub struct BoolStateCell {
    pub value: std.atomic.Value(bool),
    pub revision: std.atomic.Value(u64),

    pub static fn init(initial: bool): BoolStateCell {
        return BoolStateCell {
            value: std.atomic.Value(bool).init(initial),
            revision: std.atomic.Value(u64).init(1),
        };
    }

    pub fn get(): bool {
        return _.value.load(.acquire);
    }

    pub fn set(*_, next: bool) {
        _.value.store(next, .release);
        * = _.revision.fetchAdd(1, .monotonic);
    }

    pub fn toggle(*_): bool {
        const next = !_.get();
        _.set(next);
        return next;
    }

    pub fn currentRevision(): u64 {
        return _.revision.load(.monotonic);
    }
}
