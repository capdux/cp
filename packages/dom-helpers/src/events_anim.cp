import { bytesEq } from "cap:bin";
import { DomNode, DomEventFn, DomEventListener } from "./dom.cp";
import { getStyle, setStyle, hyphenate, isTransform, parsePx } from "./style.cp";
const std = @import("std");

pub fn addEventListener(node: *DomNode, event_type: []const u8, handler: DomEventFn, ctx: (*anyopaque)?, capture: bool): !void {
    try node.listeners.append(node.allocator, DomEventListener{
        .event_type = event_type,
        .handler = handler,
        .ctx = ctx,
        .capture = capture,
    });
}

pub fn removeEventListener(node: *DomNode, event_type: []const u8, handler: DomEventFn, capture: bool) {
    let i: usize = 0;
    while (i < node.listeners.items.len) {
        const l = node.listeners.items[i];
        if (bytesEq(l.event_type, event_type) and l.handler == handler and l.capture == capture) {
            * = node.listeners.orderedRemove(i);
        } else {
            i += 1;
        }
    }
}

pub fn triggerEvent(node: *DomNode, event_type: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < node.listeners.items.len) {
        const l = node.listeners.items[i];
        if (bytesEq(l.event_type, event_type)) {
            l.handler(l.ctx, node, event_type);
            count += 1;
        }
        i += 1;
    }
    return count;
}

pub struct AnimationFrameEntry {
    pub id: u64,
    pub active: bool = true,
}

pub struct AnimationFrameQueue {
    allocator: std.mem.Allocator,
    next_id: u64 = 1,
    entries: std.ArrayListUnmanaged(AnimationFrameEntry),

    pub static fn init(allocator: std.mem.Allocator): AnimationFrameQueue {
        return AnimationFrameQueue{ .allocator = allocator, .entries = .empty };
    }

    pub fn deinit(*_) { _.entries.deinit(_.allocator); }

    pub fn request(*_): !u64 {
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(_.allocator, AnimationFrameEntry{ .id = id });
        return id;
    }

    pub fn cancel(*_, id: u64) {
        for (*e in _.entries.items) {
            if (e.id == id) {
                e.active = false;
                return;
            }
        }
    }

    pub fn activeCount(): usize {
        let n: usize = 0;
        for (e in _.entries.items) {
            if (e.active) n += 1;
        }
        return n;
    }
}

pub fn parseDurationMs(node: *const DomNode): u64 {
    const dur_str = getStyle(node, "transition-duration");
    const delay_str = getStyle(node, "transition-delay");
    const dur_s = parsePx(dur_str);
    const delay_s = parsePx(delay_str);
    const total_ms = (dur_s + delay_s) * 1000.0;
    if (total_ms <= 0.0) return 0;
    return @intFromFloat(total_ms);
}

pub struct AnimateProp {
    pub name: []const u8,
    pub value: []const u8,
}

pub fn animate(node: *DomNode, props: []const AnimateProp, duration_ms: u64, easing: []const u8): !void {
    let css_props = std.ArrayListUnmanaged(u8).empty;
    defer css_props.deinit(node.allocator);
    let transforms = std.ArrayListUnmanaged(u8).empty;
    defer transforms.deinit(node.allocator);

    for (p in props) {
        if (isTransform(p.name)) {
            try transforms.appendSlice(node.allocator, p.name);
            try transforms.append(node.allocator, '(');
            try transforms.appendSlice(node.allocator, p.value);
            try transforms.appendSlice(node.allocator, ") ");
        } else {
            try setStyle(node, p.name, p.value);
            const hyph = try hyphenate(node.allocator, p.name);
            defer node.allocator.free(hyph);
            if (css_props.items.len > 0) try css_props.appendSlice(node.allocator, ", ");
            try css_props.appendSlice(node.allocator, hyph);
        }
    }
    if (transforms.items.len > 0) {
        try setStyle(node, "transform", transforms.items);
        if (css_props.items.len > 0) try css_props.appendSlice(node.allocator, ", ");
        try css_props.appendSlice(node.allocator, "transform");
    }
    if (duration_ms > 0) {
        try setStyle(node, "transition", css_props.items);
        const dur_s: f64 = @as(f64, @floatFromInt(duration_ms)) / 1000.0;
        const dur_str = try std.fmt.allocPrint(node.allocator, "{d:.3}s", .{dur_s});
        defer node.allocator.free(dur_str);
        try setStyle(node, "transition-duration", dur_str);
        try setStyle(node, "transition-delay", "0s");
        try setStyle(node, "transition-timing-function", if (easing.len > 0) easing else "linear");
    }
}

pub fn resetTransition(node: *DomNode): !void {
    try setStyle(node, "transition", "");
    try setStyle(node, "transition-duration", "");
    try setStyle(node, "transition-delay", "");
    try setStyle(node, "transition-timing-function", "");
}
