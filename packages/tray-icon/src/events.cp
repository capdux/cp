// TrayIconEvent, geometry types (PhysicalPosition, PhysicalSize, Rect), and event channel
// Ported from crates.io/tray-icon@0.28.0/src/lib.rs
const std = @import("std");
import { TrayIconError, TrayIconId } from "./error.cp";

pub struct PhysicalPosition {
    pub x: f64,
    pub y: f64,

    pub static fn init(x: f64, y: f64): PhysicalPosition {
        return PhysicalPosition { x: x, y: y };
    }

    pub fn distanceTo(other: PhysicalPosition): f64 {
        const dx = _.x - other.x;
        const dy = _.y - other.y;
        return @sqrt(dx * dx + dy * dy);
    }

    pub fn toLogical(scale_factor: f64): PhysicalPosition {
        const sf = if (scale_factor > 0.0) scale_factor else 1.0;
        return PhysicalPosition { x: _.x / sf, y: _.y / sf };
    }
}

pub struct PhysicalSize {
    pub width: u32,
    pub height: u32,

    pub static fn init(width: u32, height: u32): PhysicalSize {
        return PhysicalSize { width: width, height: height };
    }

    pub fn area(): u64 {
        return @as(u64, _.width) * @as(u64, _.height);
    }

    pub fn isEmpty(): bool {
        return _.width == 0 or _.height == 0;
    }
}

pub struct Rect {
    pub size: PhysicalSize,
    pub position: PhysicalPosition,

    pub static fn init(x: f64, y: f64, width: u32, height: u32): Rect {
        return Rect {
            position: PhysicalPosition.init(x, y),
            size: PhysicalSize.init(width, height),
        };
    }

    pub fn contains(pt: PhysicalPosition): bool {
        const max_x = _.position.x + @as(f64, @floatFromInt(_.size.width));
        const max_y = _.position.y + @as(f64, @floatFromInt(_.size.height));
        return pt.x >= _.position.x and pt.x <= max_x and pt.y >= _.position.y and pt.y <= max_y;
    }

    pub fn center(): PhysicalPosition {
        return PhysicalPosition {
            x: _.position.x + @as(f64, @floatFromInt(_.size.width)) * 0.5,
            y: _.position.y + @as(f64, @floatFromInt(_.size.height)) * 0.5,
        };
    }

    pub fn intersects(other: Rect): bool {
        const a_r = _.position.x + @as(f64, @floatFromInt(_.size.width));
        const a_b = _.position.y + @as(f64, @floatFromInt(_.size.height));
        const b_r = other.position.x + @as(f64, @floatFromInt(other.size.width));
        const b_b = other.position.y + @as(f64, @floatFromInt(other.size.height));
        return _.position.x < b_r and a_r > other.position.x and _.position.y < b_b and a_b > other.position.y;
    }
}

pub enum MouseButton: u8 {
    Left,
    Right,
    Middle,
}

pub enum MouseButtonState: u8 {
    Up,
    Down,
}

pub enum TrayIconEventKind: u8 {
    Click,
    DoubleClick,
    Enter,
    Move,
    Leave,
}

pub struct TrayIconEvent {
    pub kind: TrayIconEventKind,
    pub id: TrayIconId,
    pub position: PhysicalPosition,
    pub rect: Rect,
    pub button: MouseButton,
    pub button_state: MouseButtonState,

    pub static fn click(
        allocator: std.mem.Allocator,
        id: []const u8,
        position: PhysicalPosition,
        rect: Rect,
        button: MouseButton,
        button_state: MouseButtonState,
    ): !TrayIconEvent {
        return TrayIconEvent {
            kind: TrayIconEventKind.Click,
            id: try TrayIconId.init(allocator, id),
            position: position,
            rect: rect,
            button: button,
            button_state: button_state,
        };
    }

    pub static fn doubleClick(
        allocator: std.mem.Allocator,
        id: []const u8,
        position: PhysicalPosition,
        rect: Rect,
        button: MouseButton,
    ): !TrayIconEvent {
        return TrayIconEvent {
            kind: TrayIconEventKind.DoubleClick,
            id: try TrayIconId.init(allocator, id),
            position: position,
            rect: rect,
            button: button,
            button_state: MouseButtonState.Down,
        };
    }

    pub static fn enter(
        allocator: std.mem.Allocator,
        id: []const u8,
        position: PhysicalPosition,
        rect: Rect,
    ): !TrayIconEvent {
        return TrayIconEvent {
            kind: TrayIconEventKind.Enter,
            id: try TrayIconId.init(allocator, id),
            position: position,
            rect: rect,
            button: MouseButton.Left,
            button_state: MouseButtonState.Up,
        };
    }

    pub static fn move(
        allocator: std.mem.Allocator,
        id: []const u8,
        position: PhysicalPosition,
        rect: Rect,
    ): !TrayIconEvent {
        return TrayIconEvent {
            kind: TrayIconEventKind.Move,
            id: try TrayIconId.init(allocator, id),
            position: position,
            rect: rect,
            button: MouseButton.Left,
            button_state: MouseButtonState.Up,
        };
    }

    pub static fn leave(
        allocator: std.mem.Allocator,
        id: []const u8,
        position: PhysicalPosition,
        rect: Rect,
    ): !TrayIconEvent {
        return TrayIconEvent {
            kind: TrayIconEventKind.Leave,
            id: try TrayIconId.init(allocator, id),
            position: position,
            rect: rect,
            button: MouseButton.Left,
            button_state: MouseButtonState.Up,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.id.deinit(allocator);
    }

    pub fn idStr(): []const u8 {
        return _.id.asStr();
    }
}

pub const TrayEventHandlerFn = *const fn (user_data: usize, event: *const TrayIconEvent) void;

/// Event channel with optional custom handler hook (`TrayIconEvent::receiver` / `set_event_handler`).
pub struct TrayIconEventChannel {
    pub queue: std.ArrayList(TrayIconEvent),
    pub handler: TrayEventHandlerFn?,
    pub handler_user_data: usize,
    pub total_emitted: usize,

    pub static fn init(): TrayIconEventChannel {
        return TrayIconEventChannel {
            queue: .empty,
            handler: null,
            handler_user_data: 0,
            total_emitted: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*ev of _.queue.items) {
            ev.deinit(allocator);
        }
        _.queue.deinit(allocator);
    }

    pub fn setEventHandler(*_, handler: TrayEventHandlerFn?, user_data: usize) {
        _.handler = handler;
        _.handler_user_data = user_data;
    }

    pub fn send(*_, allocator: std.mem.Allocator, event: TrayIconEvent): !void {
        _.total_emitted += 1;
        if (cb := _.handler) {
            cb(_.handler_user_data, &event);
            unsafe { allocator.free(event.id.value); }
            return;
        }
        try _.queue.append(allocator, event);
    }

    pub fn tryRecv(*_): TrayIconEvent? {
        if (_.queue.items.len == 0) return null;
        return _.queue.orderedRemove(0);
    }

    pub fn pendingCount(): usize {
        return _.queue.items.len;
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (*ev of _.queue.items) {
            ev.deinit(allocator);
        }
        _.queue.clearRetainingCapacity();
    }
}
