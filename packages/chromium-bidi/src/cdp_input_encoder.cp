// packages/chromium-bidi/src/cdp_input_encoder.cp
// CDP `Input.dispatchKeyEvent`, `Input.dispatchMouseEvent`, `Input.dispatchTouchEvent`,
// and `Input.insertText` JSON parameter builders (`ActionDispatcher.js`).

const std = @import("std");
import { appendJsonQuoted } from "./bidi_event_serializers.cp";
import { pointerButtonToCdpName, pointerButtonToCdpMask } from "./input_file_drag.cp";

/// Build CDP `Input.dispatchKeyEvent` params JSON.
pub fn buildCdpKeyEventParams(
    alloc: std.mem.Allocator,
    eventType: string, // "keyDown" | "rawKeyDown" | "keyUp" | "char"
    key: string,
    code: string,
    text: string,
    keyCode: u32,
    modifiers: u8,
    location: u8,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"type\":");
    try appendJsonQuoted(alloc, &out, eventType);
    try out.appendSlice(alloc, ",\"key\":");
    try appendJsonQuoted(alloc, &out, key);
    if (code.len > 0) {
        try out.appendSlice(alloc, ",\"code\":");
        try appendJsonQuoted(alloc, &out, code);
    }
    if (text.len > 0) {
        try out.appendSlice(alloc, ",\"text\":");
        try appendJsonQuoted(alloc, &out, text);
    }
    const nums = try std.fmt.allocPrint(
        alloc,
        ",\"windowsVirtualKeyCode\":{d},\"modifiers\":{d},\"location\":{d}}}",
        .{ keyCode, modifiers, location },
    );
    defer { unsafe { alloc.free(nums); } }
    try out.appendSlice(alloc, nums);
    return out.toOwnedSlice(alloc);
}

/// Build CDP `Input.dispatchMouseEvent` params JSON (`mousePressed`/`mouseReleased`/`mouseMoved`/`mouseWheel`).
pub fn buildCdpMouseEventParams(
    alloc: std.mem.Allocator,
    eventType: string,
    x: f64,
    y: f64,
    buttonIdx: u8,
    clickCount: u32,
    modifiers: u8,
    deltaX: f64,
    deltaY: f64,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"type\":");
    try appendJsonQuoted(alloc, &out, eventType);
    const coords = try std.fmt.allocPrint(
        alloc,
        ",\"x\":{d},\"y\":{d},\"button\":\"{s}\",\"buttons\":{d},\"clickCount\":{d},\"modifiers\":{d}",
        .{ x, y, pointerButtonToCdpName(buttonIdx), pointerButtonToCdpMask(buttonIdx), clickCount, modifiers },
    );
    defer { unsafe { alloc.free(coords); } }
    try out.appendSlice(alloc, coords);
    if (std.mem.eql(u8, eventType, "mouseWheel")) {
        const wheel = try std.fmt.allocPrint(alloc, ",\"deltaX\":{d},\"deltaY\":{d}", .{ deltaX, deltaY });
        defer { unsafe { alloc.free(wheel); } }
        try out.appendSlice(alloc, wheel);
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build CDP `Input.dispatchTouchEvent` params JSON for a single touch point.
pub fn buildCdpTouchEventParams(
    alloc: std.mem.Allocator,
    eventType: string, // "touchStart" | "touchEnd" | "touchMove" | "touchCancel"
    x: f64,
    y: f64,
    radiusX: f64,
    radiusY: f64,
    force: f64,
    touchId: u32,
): []u8! {
    return std.fmt.allocPrint(
        alloc,
        "{{\"type\":\"{s}\",\"touchPoints\":[{{\"x\":{d},\"y\":{d},\"radiusX\":{d},\"radiusY\":{d},\"force\":{d},\"id\":{d}}}]}}",
        .{ eventType, x, y, radiusX, radiusY, force, touchId },
    );
}

/// Build CDP `Input.insertText` params JSON.
pub fn buildCdpInsertTextParams(alloc: std.mem.Allocator, text: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"text\":");
    try appendJsonQuoted(alloc, &out, text);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}
