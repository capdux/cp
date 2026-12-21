// arboard::clipboard_ring — Cross-platform multi-format clipboard history ring with pinning & deduplication
const std = @import("std");
import { ImageData } from "./common.cp";
import { computeImageFingerprint } from "./image_transforms.cp";

/// Kind of entry stored in a `ClipboardRing`.
pub const RingEntryKind = enum {
    Text,
    Html,
    Image,
    FileList,

    pub fn label(): []const u8 {
        return switch (_) {
            .Text => "text",
            .Html => "html",
            .Image => "image",
            .FileList => "files",
        };
    }
};

/// Single entry inside a `ClipboardRing`.
pub struct RingEntry {
    pub id: u64,
    pub kind: RingEntryKind,
    pub fingerprint: u64,
    pub pinned: bool,
    pub text_payload: ([]u8)?,
    pub image_payload: ImageData?,
    pub byte_size: usize,

    pub fn preview(max_chars: usize): []const u8 {
        if (t := _.text_payload) {
            return if (t.len <= max_chars) t else t[0..max_chars];
        }
        return switch (_.kind) {
            .Image => "<image>",
            .FileList => "<files>",
            else => "",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (t := _.text_payload) unsafe { allocator.free(t); }
        if (_.image_payload != null) _.image_payload.?.deinit(allocator);
    }
}

fn fnv64Bytes(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of data) {
        h = (h ^ @as(u64, b)) *% 0x100000001b3;
    }
    return h;
}

/// Bounded multi-format clipboard history ring with pin protection & FNV-1a deduplication.
pub struct ClipboardRing {
    pub entries: std.ArrayList(RingEntry),
    pub max_entries: usize,
    pub next_id: u64,

    pub static fn init(max_entries: usize): ClipboardRing {
        return .{
            .entries = .empty,
            .max_entries = if (max_entries == 0) 16 else max_entries,
            .next_id = 1,
        };
    }

    fn evictIfFull(*_, allocator: std.mem.Allocator) {
        if (_.entries.items.len < _.max_entries) return;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (!_.entries.items[i].pinned) {
                let removed = _.entries.orderedRemove(i);
                removed.deinit(allocator);
                return;
            }
        }
        // All pinned: evict oldest entry
        let oldest = _.entries.orderedRemove(0);
        oldest.deinit(allocator);
    }

    fn isDuplicateLatest(kind: RingEntryKind, fp: u64): bool {
        if (_.entries.items.len == 0) return false;
        const last = _.entries.items[_.entries.items.len - 1];
        return last.kind == kind and last.fingerprint == fp;
    }

    pub fn pushText(*_, allocator: std.mem.Allocator, text: []const u8): !u64 {
        const fp = fnv64Bytes(text);
        if (_.isDuplicateLatest(.Text, fp)) return _.entries.items[_.entries.items.len - 1].id;
        _.evictIfFull(allocator);
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(allocator, .{
            .id = id,
            .kind = .Text,
            .fingerprint = fp,
            .pinned = false,
            .text_payload = try unsafe { allocator.dupe(u8, text) },
            .image_payload = null,
            .byte_size = text.len,
        });
        return id;
    }

    pub fn pushHtml(*_, allocator: std.mem.Allocator, html: []const u8): !u64 {
        const fp = fnv64Bytes(html);
        if (_.isDuplicateLatest(.Html, fp)) return _.entries.items[_.entries.items.len - 1].id;
        _.evictIfFull(allocator);
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(allocator, .{
            .id = id,
            .kind = .Html,
            .fingerprint = fp,
            .pinned = false,
            .text_payload = try unsafe { allocator.dupe(u8, html) },
            .image_payload = null,
            .byte_size = html.len,
        });
        return id;
    }

    pub fn pushImage(*_, allocator: std.mem.Allocator, img: ImageData): !u64 {
        const fp = computeImageFingerprint(img);
        if (_.isDuplicateLatest(.Image, fp)) return _.entries.items[_.entries.items.len - 1].id;
        _.evictIfFull(allocator);
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(allocator, .{
            .id = id,
            .kind = .Image,
            .fingerprint = fp,
            .pinned = false,
            .text_payload = null,
            .image_payload = try img.clone(allocator),
            .byte_size = img.byteLen(),
        });
        return id;
    }

    pub fn setPinned(*_, id: u64, pinned: bool): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].id == id) {
                _.entries.items[i].pinned = pinned;
                return true;
            }
        }
        return false;
    }

    pub fn clearUnpinned(*_, allocator: std.mem.Allocator): usize {
        let removed_count: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (!_.entries.items[i].pinned) {
                let item = _.entries.orderedRemove(i);
                item.deinit(allocator);
                removed_count += 1;
            } else {
                i += 1;
            }
        }
        return removed_count;
    }

    pub fn searchText(allocator: std.mem.Allocator, needle: []const u8): ![]u64 {
        let matches: std.ArrayList(u64) = .empty;
        errdefer matches.deinit(allocator);
        for (e of _.entries.items) {
            if (txt := e.text_payload) {
                if (std.mem.indexOf(u8, txt, needle) != null) {
                    try matches.append(allocator, e.id);
                }
            }
        }
        return try matches.toOwnedSlice(allocator);
    }

    pub fn totalBytes(): usize {
        let sum: usize = 0;
        for (e of _.entries.items) sum += e.byte_size;
        return sum;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn pinnedCount(): usize {
        let n: usize = 0;
        for (e of _.entries.items) {
            if (e.pinned) n += 1;
        }
        return n;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
    }
}
