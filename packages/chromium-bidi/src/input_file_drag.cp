// packages/chromium-bidi/src/input_file_drag.cp
// W3C WebDriver BiDi file input (`input.setFiles` / `input.fileDialogOpened`),
// pointer button mapping, and multi-click streak detector (`InputProcessor.js` + `ActionDispatcher.js`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BidiException } from "./protocol_errors.cp";

/// Map W3C WebDriver pointer button index (0..4) to CDP `Input.MouseButton` name.
pub fn pointerButtonToCdpName(button: u8): string {
    return switch (button) {
        0 => "left",
        1 => "middle",
        2 => "right",
        3 => "back",
        4 => "forward",
        else => "none",
    };
}

/// Map W3C WebDriver pointer button index (0..4) to CDP `buttons` bitmask.
pub fn pointerButtonToCdpMask(button: u8): u8 {
    return switch (button) {
        0 => 1,  // left
        1 => 4,  // middle
        2 => 2,  // right
        3 => 8,  // back
        4 => 16, // forward
        else => 0,
    };
}

/// Multi-click streak detector (tracks double-click / triple-click `clickCount` within 500ms & 4px).
pub struct ClickStreakTracker {
    pub lastClickTimeMs: u64;
    pub lastX: f64;
    pub lastY: f64;
    pub lastButton: u8;
    pub currentCount: u32;
    pub maxIntervalMs: u64;
    pub maxRadiusPx: f64;

    pub static fn init(): ClickStreakTracker {
        return ClickStreakTracker{
            lastClickTimeMs: 0,
            lastX: 0.0,
            lastY: 0.0,
            lastButton: 255,
            currentCount: 0,
            maxIntervalMs: 500,
            maxRadiusPx: 4.0,
        };
    }

    /// Record a mousePressed event and return the resulting `clickCount` (1, 2, 3, ...).
    pub fn recordPress(*_, button: u8, x: f64, y: f64, nowMs: u64): u32 {
        const dx = x - _.lastX;
        const dy = y - _.lastY;
        const distSq = dx * dx + dy * dy;
        const withinTime = _.currentCount > 0 && nowMs >= _.lastClickTimeMs && (nowMs - _.lastClickTimeMs) <= _.maxIntervalMs;
        const withinDist = distSq <= (_.maxRadiusPx * _.maxRadiusPx);

        if (withinTime && withinDist && button == _.lastButton) {
            _.currentCount += 1;
        } else {
            _.currentCount = 1;
        }
        _.lastClickTimeMs = nowMs;
        _.lastX = x;
        _.lastY = y;
        _.lastButton = button;
        return _.currentCount;
    }

    pub fn reset(*_) {
        _.currentCount = 0;
        _.lastButton = 255;
    }
}

/// Tracked `<input type="file">` element constraints for `input.setFiles` validation.
pub struct FileInputTarget {
    pub sharedId: string = "";
    pub isFileInput: bool = true;
    pub multiple: bool = false;
    pub disabled: bool = false;
}

/// Validate `input.setFiles` against the target `<input>` element (`InputProcessor.js`).
pub fn validateSetFiles(target: FileInputTarget, filePaths: []const string): BidiException? {
    if (!target.isFileInput) {
        return BidiException{ errorCode: .UnableToSetFileInput, message: "Target element is not a file input" };
    }
    if (target.disabled) {
        return BidiException{ errorCode: .UnableToSetFileInput, message: "File input element is disabled" };
    }
    if (!target.multiple && filePaths.len > 1) {
        return BidiException{ errorCode: .UnableToSetFileInput, message: "Cannot set multiple files on single-file input" };
    }
    let i: usize = 0;
    while (i < filePaths.len) {
        if (filePaths[i].len == 0) {
            return BidiException.invalidArgument("File path cannot be empty");
        }
        i += 1;
    }
    return null;
}

/// Recorded `input.fileDialogOpened` event entry.
pub struct FileDialogRecord {
    pub contextId: string = "";
    pub elementSharedId: string = "";
    pub multiple: bool = false;
    pub timestampMs: u64 = 0;
}

/// Tracks opened file dialogs per browsing context.
pub struct FileDialogTracker {
    pub dialogs: ManagedVec<FileDialogRecord>;

    pub static fn init(): FileDialogTracker {
        return FileDialogTracker{ dialogs: ManagedVec<FileDialogRecord>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.dialogs.deinit();
    }

    pub fn recordOpened(*_, alloc: std.mem.Allocator, contextId: string, sharedId: string, multiple: bool, nowMs: u64): void! {
        if (_.dialogs.capacity() == 0) _.dialogs.alloc = alloc;
        try _.dialogs.push(FileDialogRecord{
            contextId: contextId,
            elementSharedId: sharedId,
            multiple: multiple,
            timestampMs: nowMs,
        });
    }

    pub fn latestForContext(contextId: string): FileDialogRecord? {
        let i = _.dialogs.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.dialogs.items[i].contextId, contextId)) return _.dialogs.items[i];
        }
        return null;
    }
}
