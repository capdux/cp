// msgpackr StructureScanner — incremental MessagePack value framing across arbitrary byte chunks
const std = @import("std");
import {
    MAX_DEPTH, RECORD_EXT_TYPE, BUNDLED_STRINGS_EXT_TYPE,
    MsgpackrError, getU16BE, getU32BE,
} from "./types.cp";
import { Unpackr } from "./unpack.cp";

pub const FRAME_ITEMS: u8 = 0;
pub const FRAME_DEFINITION: u8 = 1;
pub const FRAME_BUNDLE: u8 = 2;

pub struct ScanFrame {
    pub kind: u8 = FRAME_ITEMS;
    pub remaining: usize = 0;
    pub stage: u8 = 0;
    pub record_id: i32 = 0;
    pub bundle_end: usize = 0;
}

pub struct LocalRecordLen {
    pub id: i32;
    pub key_count: usize;
}

pub struct StructureScanner {
    pub allocator: std.mem.Allocator;
    pub frames: std.ArrayList(ScanFrame);
    pub local_records: std.ArrayList(LocalRecordLen);
    pub position: usize = 0;
    pub depth: usize = 0;
    pub needed_length: usize = 0;
    pub post_bundle_position: usize = 0;
    pub bundled: bool = false;
    pub headers: usize = 0;
    pub unframeable: bool = false;

    pub static fn init(allocator: std.mem.Allocator): StructureScanner! {
        let s = StructureScanner {
            allocator: allocator,
            frames: .empty,
            local_records: .empty,
        };
        errdefer s.deinit();
        try s.reset();
        return s;
    }

    pub fn deinit(*_) {
        _.frames.deinit(_.allocator);
        _.local_records.deinit(_.allocator);
    }

    pub fn reset(*_): void! {
        _.position = 0;
        _.depth = 0;
        _.needed_length = 0;
        _.post_bundle_position = 0;
        _.bundled = false;
        _.headers = 0;
        _.unframeable = false;
        _.local_records.clearRetainingCapacity();
        try _.push(FRAME_ITEMS, 1, 0);
    }

    fn push(*_, kind: u8, remaining: usize, record_id: i32): void! {
        if (_.depth >= MAX_DEPTH) return MsgpackrError.MaxDepthExceeded;
        if (_.depth < _.frames.items.len) {
            _.frames.items[_.depth] = ScanFrame {
                kind: kind,
                remaining: remaining,
                stage: 0,
                record_id: record_id,
                bundle_end: 0,
            };
        } else {
            try _.frames.append(_.allocator, ScanFrame {
                kind: kind,
                remaining: remaining,
                stage: 0,
                record_id: record_id,
                bundle_end: 0,
            });
        }
        _.depth += 1;
    }

    fn need(*_, length: usize): bool {
        _.needed_length = length;
        return false;
    }

    fn markInvalid(*_, end_pos: usize): bool {
        _.depth = 0;
        _.post_bundle_position = 0;
        _.position = end_pos;
        _.unframeable = true;
        return true;
    }

    fn lookupRecordKeyCount(unpackr: *const Unpackr, id: i32): usize? {
        // Check local records defined earlier in this same scan first
        let i = _.local_records.items.len;
        while (i > 0) {
            i -= 1;
            if (_.local_records.items[i].id == id) {
                return _.local_records.items[i].key_count;
            }
        }
        if (idx := unpackr.structures.findIndexById(id)) {
            return unpackr.structures.structures.items[idx].keys.items.len;
        }
        return null;
    }

    fn recordLocalDef(*_, id: i32, key_count: usize): void! {
        for (i of 0.._.local_records.items.len) {
            if (_.local_records.items[i].id == id) {
                _.local_records.items[i].key_count = key_count;
                return;
            }
        }
        try _.local_records.append(_.allocator, LocalRecordLen { id: id, key_count: key_count });
    }

    /// Incrementally scans `source[0..end_pos]`. Returns `true` when a complete value is framed
    /// (or marked unframeable), or `false` when more bytes are needed (`needed_length` set).
    pub fn scan(*_, unpackr: *const Unpackr, source: []const u8, end_pos: usize): bool! {
        while (_.depth > 0) {
            if (_.position > end_pos) return _.need(_.position);
            const idx = _.depth - 1;
            const kind = _.frames.items[idx].kind;
            if (kind == FRAME_ITEMS) {
                if (_.frames.items[idx].remaining == 0) {
                    _.depth -= 1;
                } else {
                    const ok = try _.scanItem(unpackr, source, end_pos, idx);
                    if (!ok) return false;
                }
            } else if (kind == FRAME_DEFINITION) {
                const ok = try _.scanDefinition(source, end_pos, idx);
                if (!ok) return false;
            } else {
                const ok = try _.scanBundle(source, end_pos, idx);
                if (!ok) return false;
            }
        }
        if (_.post_bundle_position > 0) {
            _.position = _.post_bundle_position;
        }
        if (_.frames.items.len > 256) {
            _.frames.shrinkRetainingCapacity(256);
        }
        return true;
    }

    fn scanItem(*_, unpackr: *const Unpackr, source: []const u8, end_pos: usize, frame_idx: usize): bool! {
        const start = _.position;
        if (start >= end_pos) return _.need(start + 1);
        const token = source[start];
        let size: usize = 1;
        let payload_len: usize = 0;
        let sub_items: usize = 0;
        let is_ext = false;

        if (token < 0xc0) {
            if (token < 0x80) {
                if (token >= 0x40 && unpackr.options.use_records) {
                    const id: i32 = @intCast(token & 0x3f);
                    if (key_count := _.lookupRecordKeyCount(unpackr, id)) {
                        _.position = start + 1;
                        _.headers += 1;
                        _.frames.items[frame_idx].remaining -= 1;
                        if (key_count > 0) {
                            try _.push(FRAME_ITEMS, key_count, 0);
                        }
                        return true;
                    }
                }
            } else if (token < 0x90) {
                sub_items = @as(usize, token - 0x80) * 2;
            } else if (token < 0xa0) {
                sub_items = @as(usize, token - 0x90);
            } else {
                payload_len = @as(usize, token - 0xa0);
            }
        } else if (token < 0xe0) {
            switch (token) {
                0xc0, 0xc2, 0xc3 => {},
                0xc1 => {
                    if (_.bundled) sub_items = 1;
                },
                0xc4, 0xd9 => {
                    if (start + 2 > end_pos) return _.need(start + 2);
                    size = 2;
                    payload_len = source[start + 1];
                },
                0xc5, 0xda => {
                    if (start + 3 > end_pos) return _.need(start + 3);
                    size = 3;
                    payload_len = try getU16BE(source, start + 1);
                },
                0xc6, 0xdb => {
                    if (start + 5 > end_pos) return _.need(start + 5);
                    size = 5;
                    payload_len = try getU32BE(source, start + 1);
                },
                0xc7 => {
                    if (start + 3 > end_pos) return _.need(start + 3);
                    size = 3;
                    payload_len = source[start + 1];
                    is_ext = true;
                },
                0xc8 => {
                    if (start + 4 > end_pos) return _.need(start + 4);
                    size = 4;
                    payload_len = try getU16BE(source, start + 1);
                    is_ext = true;
                },
                0xc9 => {
                    if (start + 6 > end_pos) return _.need(start + 6);
                    size = 6;
                    payload_len = try getU32BE(source, start + 1);
                    is_ext = true;
                },
                0xca, 0xce, 0xd2 => size = 5,
                0xcb, 0xcf, 0xd3 => size = 9,
                0xcc, 0xd0 => size = 2,
                0xcd, 0xd1 => size = 3,
                0xd4 => {
                    if (start + 2 > end_pos) return _.need(start + 2);
                    size = 2;
                    payload_len = 1;
                    is_ext = true;
                },
                0xd5 => {
                    if (start + 2 > end_pos) return _.need(start + 2);
                    size = 2;
                    payload_len = 2;
                    is_ext = true;
                },
                0xd6 => {
                    if (start + 2 > end_pos) return _.need(start + 2);
                    size = 2;
                    payload_len = 4;
                    is_ext = true;
                },
                0xd7 => {
                    if (start + 2 > end_pos) return _.need(start + 2);
                    size = 2;
                    payload_len = 8;
                    is_ext = true;
                },
                0xd8 => {
                    if (start + 2 > end_pos) return _.need(start + 2);
                    size = 2;
                    payload_len = 16;
                    is_ext = true;
                },
                0xdc => {
                    if (start + 3 > end_pos) return _.need(start + 3);
                    size = 3;
                    sub_items = try getU16BE(source, start + 1);
                },
                0xdd => {
                    if (start + 5 > end_pos) return _.need(start + 5);
                    size = 5;
                    sub_items = try getU32BE(source, start + 1);
                },
                0xde => {
                    if (start + 3 > end_pos) return _.need(start + 3);
                    size = 3;
                    sub_items = @as(usize, try getU16BE(source, start + 1)) * 2;
                },
                0xdf => {
                    if (start + 5 > end_pos) return _.need(start + 5);
                    size = 5;
                    sub_items = @as(usize, try getU32BE(source, start + 1)) * 2;
                },
                else => return _.markInvalid(end_pos),
            }
        }

        const total_end = start + size + payload_len;
        if (total_end > end_pos) return _.need(total_end);

        if (is_ext) {
            const ext_type: i8 = @bitCast(source[start + size - 1]);
            if (ext_type == RECORD_EXT_TYPE && payload_len >= 1) {
                const tok = source[start + size];
                if (tok >= 0x40 && tok < 0x80) {
                    const rec_id: i32 = @intCast(tok & 0x3f);
                    _.position = total_end;
                    _.headers += 1;
                    // Do NOT decrement remaining: a record definition precedes the actual value
                    try _.push(FRAME_DEFINITION, 1, rec_id);
                    return true;
                }
                return _.markInvalid(end_pos);
            }
            if (ext_type == BUNDLED_STRINGS_EXT_TYPE) {
                _.position = total_end;
                _.bundled = true;
                return _.markInvalid(end_pos);
            }
        }

        _.position = total_end;
        _.headers += 1;
        _.frames.items[frame_idx].remaining -= 1;
        if (sub_items > 0) {
            try _.push(FRAME_ITEMS, sub_items, 0);
        }
        return true;
    }

    fn scanDefinition(*_, source: []const u8, end_pos: usize, frame_idx: usize): bool! {
        // Expect an array of key strings immediately after 0x72 extension
        const start = _.position;
        if (start >= end_pos) return _.need(start + 1);
        const token = source[start];
        let count: usize = 0;
        let hdr_len: usize = 1;
        if (token >= 0x90 && token < 0xa0) {
            count = token - 0x90;
        } else if (token == 0xdc) {
            if (start + 3 > end_pos) return _.need(start + 3);
            count = try getU16BE(source, start + 1);
            hdr_len = 3;
        } else if (token == 0xdd) {
            if (start + 5 > end_pos) return _.need(start + 5);
            count = try getU32BE(source, start + 1);
            hdr_len = 5;
        } else {
            return _.markInvalid(end_pos);
        }
        const rec_id = _.frames.items[frame_idx].record_id;
        try _.recordLocalDef(rec_id, count);
        _.position = start + hdr_len;
        _.depth -= 1; // pop DEFINITION frame
        if (count > 0) {
            try _.push(FRAME_ITEMS, count, 0);
        }
        return true;
    }

    fn scanBundle(*_, source: []const u8, end_pos: usize, frame_idx: usize): bool! {
        * = source;
        * = frame_idx;
        return _.markInvalid(end_pos);
    }
}
