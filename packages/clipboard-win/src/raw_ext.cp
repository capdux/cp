// clipboard_win::raw_ext — Extended raw clipboard operations, priority lookup, snapshots & diffing
const std = @import("std");
import { ManagedVec } from "cap:col";

import { FormatSlot } from "./formats.cp";
import { RawClipboard } from "./raw.cp";
import { CF_LOCALE, CF_OEMTEXT, CF_TEXT, CF_UNICODETEXT, ClipboardError, ClipboardOptions } from "./types.cp";

/// Query the first available format from a caller-provided priority list
/// (mirrors Win32 `GetPriorityClipboardFormat`).
pub fn getPriorityFormat(clip: *const RawClipboard, priority_list: []const u32): u32? {
    for (fmt of priority_list) {
        if (clip.isFormatAvail(fmt)) return fmt;
    }
    return null;
}

/// Read raw bytes of `format_id` directly into a caller-provided fixed buffer (zero-allocation read).
/// Returns the number of bytes copied, or `ClipboardError.BufferTooSmall` if `dst.len < data.len`.
pub fn getBytesIntoBuffer(clip: *const RawClipboard, format_id: u32, dst: []u8): !usize {
    if (!clip.is_open) return ClipboardError.NotOpen;
    for (slot of clip.slots.items) {
        if (slot.format_id == format_id) {
            if (dst.len < slot.data.len) return ClipboardError.BufferTooSmall;
            @memcpy(dst[0..slot.data.len], slot.data);
            return slot.data.len;
        }
    }
    return ClipboardError.FormatNotAvailable;
}

/// Store a 32-bit Windows LCID (Locale Identifier, e.g. `0x0409` for en-US) as `CF_LOCALE`.
pub fn setLocaleId(allocator: std.mem.Allocator, clip: *RawClipboard, lcid: u32, opts: ClipboardOptions): !void {
    let buf: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &buf, lcid, .little);
    try clip.setBytes(allocator, CF_LOCALE, &buf, opts);
}

/// Retrieve the Windows LCID stored in `CF_LOCALE`, if present.
pub fn getLocaleId(clip: *const RawClipboard): !u32 {
    let buf: [4]u8 = std.mem.zeroes([4]u8);
    const n = try getBytesIntoBuffer(clip, CF_LOCALE, &buf);
    if (n < 4) return ClipboardError.InvalidData;
    return std.mem.readInt(u32, &buf, .little);
}

/// Store ANSI text (`CF_TEXT`) with NUL terminator.
pub fn setAnsiText(allocator: std.mem.Allocator, clip: *RawClipboard, text: []const u8, opts: ClipboardOptions): !void {
    let buf = try unsafe { allocator.alloc(u8, text.len + 1) };
    defer { unsafe { allocator.free(buf); } }
    @memcpy(buf[0..text.len], text);
    buf[text.len] = 0;
    try clip.setBytes(allocator, CF_TEXT, buf, opts);
}

/// Store OEM text (`CF_OEMTEXT`) with NUL terminator.
pub fn setOemText(allocator: std.mem.Allocator, clip: *RawClipboard, text: []const u8, opts: ClipboardOptions): !void {
    let buf = try unsafe { allocator.alloc(u8, text.len + 1) };
    defer { unsafe { allocator.free(buf); } }
    @memcpy(buf[0..text.len], text);
    buf[text.len] = 0;
    try clip.setBytes(allocator, CF_OEMTEXT, buf, opts);
}

/// Retrieve ANSI text (`CF_TEXT`) stripping any trailing NUL byte.
pub fn getAnsiText(allocator: std.mem.Allocator, clip: *const RawClipboard): ![]u8 {
    const raw = try clip.getBytes(allocator, CF_TEXT);
    defer { unsafe { allocator.free(raw); } }
    let end = raw.len;
    if (nul := std.mem.indexOfScalar(u8, raw, 0)) end = nul;
    return try unsafe { allocator.dupe(u8, raw[0..end]) };
}

/// Enumerate human-readable names of all formats currently stored on the clipboard.
pub fn enumFormatNames(allocator: std.mem.Allocator, clip: *const RawClipboard): ![][]u8 {
    let names: std.ArrayList([]u8) = .empty;
    errdefer {
        for (n of names.items) unsafe { allocator.free(n); }
        names.deinit(allocator);
    }
    for (slot of clip.slots.items) {
        if (nm := clip.formatName(slot.format_id)) {
            try names.append(allocator, try unsafe { allocator.dupe(u8, nm) });
        } else {
            try names.append(allocator, try std.fmt.allocPrint(allocator, "FORMAT_0x{x:0>4}", .{slot.format_id}));
        }
    }
    return try names.toOwnedSlice(allocator);
}

/// Immutable snapshot of all clipboard formats at a point in time, enabling atomic backup & restore.
pub struct ClipboardSnapshot {
    pub seq_num: u32,
    pub slots: std.ArrayList(FormatSlot),

    pub static fn capture(allocator: std.mem.Allocator, clip: *const RawClipboard): !ClipboardSnapshot {
        if (!clip.is_open) return ClipboardError.NotOpen;
        let cloned = ManagedVec<FormatSlot>.init(allocator);
        errdefer {
            let i: usize = 0;
            while (i < cloned.items.len) : (i += 1) cloned.items[i].deinit(allocator);
            cloned.deinit();
        }
        for (slot of clip.slots.items) {
            try cloned.push(.{
                .format_id = slot.format_id,
                .data = try unsafe { allocator.dupe(u8, slot.data) },
            });
        }
        return .{
            .seq_num = clip.seqNum(),
            .slots = cloned,
        };
    }

    pub fn restore(allocator: std.mem.Allocator, clip: *RawClipboard): !void {
        if (!clip.is_open) return ClipboardError.NotOpen;
        try clip.empty(allocator);
        for (slot of _.slots.items) {
            try clip.setBytes(allocator, slot.format_id, slot.data, ClipboardOptions.noClear());
        }
    }

    pub fn formatCount(): usize {
        return _.slots.items.len;
    }

    pub fn totalBytes(): usize {
        let sum: usize = 0;
        for (slot of _.slots.items) sum += slot.data.len;
        return sum;
    }

    pub fn hasFormat(format_id: u32): bool {
        for (slot of _.slots.items) {
            if (slot.format_id == format_id) return true;
        }
        return false;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) _.slots.items[i].deinit(allocator);
        _.slots.deinit(allocator);
    }
}

/// Summary of differences between two `ClipboardSnapshot` instances.
pub struct ClipboardDiff {
    pub added_formats: usize,
    pub removed_formats: usize,
    pub modified_formats: usize,
    pub unchanged_formats: usize,

    pub fn hasChanges(): bool {
        return _.added_formats > 0 or _.removed_formats > 0 or _.modified_formats > 0;
    }
}

/// Compute a format-level diff between `before` and `after` clipboard snapshots.
pub fn diffSnapshots(before: *const ClipboardSnapshot, after: *const ClipboardSnapshot): ClipboardDiff {
    let added: usize = 0;
    let removed: usize = 0;
    let modified: usize = 0;
    let unchanged: usize = 0;

    for (a_slot of after.slots.items) {
        let found = false;
        for (b_slot of before.slots.items) {
            if (b_slot.format_id == a_slot.format_id) {
                found = true;
                if (std.mem.eql(u8, b_slot.data, a_slot.data)) {
                    unchanged += 1;
                } else {
                    modified += 1;
                }
                break;
            }
        }
        if (!found) added += 1;
    }

    for (b_slot of before.slots.items) {
        if (!after.hasFormat(b_slot.format_id)) removed += 1;
    }

    return .{
        .added_formats = added,
        .removed_formats = removed,
        .modified_formats = modified,
        .unchanged_formats = unchanged,
    };
}

/// Helper: check if the clipboard currently contains any text format (`CF_UNICODETEXT`, `CF_TEXT`, or `CF_OEMTEXT`).
pub fn hasAnyTextFormat(clip: *const RawClipboard): bool {
    return clip.isFormatAvail(CF_UNICODETEXT) or clip.isFormatAvail(CF_TEXT) or clip.isFormatAvail(CF_OEMTEXT);
}
