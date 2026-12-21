// msgpackr shared record structures & transitions table
const std = @import("std");
import { bytesEq } from "cap:bin";
import { MsgpackrError, Value, ValueKind, MapEntry } from "./types.cp";

pub const MAX_SINGLE_BYTE_RECORD_ID: usize = 64; // 0x40..0x7f -> IDs 0..63

pub struct RecordStructure {
    pub id: i32;
    pub keys: std.ArrayList([]const u8);
    pub high_byte: u8 = 0;
    pub shared: bool = false;

    pub static fn init(id: i32, shared: bool): RecordStructure {
        return RecordStructure {
            id: id,
            keys: .empty,
            high_byte: 0,
            shared: shared,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.keys.items.len) {
            unsafe { allocator.free(_.keys.items[i]); }
        }
        _.keys.deinit(allocator);
    }

    pub fn addKey(*_, allocator: std.mem.Allocator, key: []const u8): void! {
        const dup = try unsafe { allocator.dupe(u8, key) };
        try _.keys.append(allocator, dup);
    }

    pub fn clone(allocator: std.mem.Allocator): RecordStructure! {
        let copy = RecordStructure.init(_.id, _.shared);
        copy.high_byte = _.high_byte;
        errdefer copy.deinit(allocator);
        for (i of 0.._.keys.items.len) {
            try copy.addKey(allocator, _.keys.items[i]);
        }
        return copy;
    }

    pub fn matchesEntries(entries: []const MapEntry): bool {
        if (_.keys.items.len != entries.len) return false;
        for (i of 0..entries.len) {
            if (entries[i].key.kind != ValueKind.Str) return false;
            if (!bytesEq(_.keys.items[i], entries[i].key.bytes_val)) return false;
        }
        return true;
    }

    pub fn matchesKeySlices(key_slices: []const []const u8): bool {
        if (_.keys.items.len != key_slices.len) return false;
        for (i of 0..key_slices.len) {
            if (!bytesEq(_.keys.items[i], key_slices[i])) return false;
        }
        return true;
    }
}

pub struct StructureTable {
    pub allocator: std.mem.Allocator;
    pub structures: std.ArrayList(RecordStructure);
    pub shared_length: usize = 0;
    pub max_shared: usize = 64;
    pub max_own: usize = 32;
    pub next_id: i32 = 0;

    pub static fn init(allocator: std.mem.Allocator, max_shared: usize, max_own: usize): StructureTable {
        return StructureTable {
            allocator: allocator,
            structures: .empty,
            shared_length: 0,
            max_shared: max_shared,
            max_own: max_own,
            next_id: 0,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.structures.items.len) {
            _.structures.items[i].deinit(_.allocator);
        }
        _.structures.deinit(_.allocator);
    }

    pub fn clear(*_) {
        for (i of 0.._.structures.items.len) {
            _.structures.items[i].deinit(_.allocator);
        }
        _.structures.clearRetainingCapacity();
        _.shared_length = 0;
        _.next_id = 0;
    }

    pub fn clearLocal(*_) {
        let i = _.structures.items.len;
        while (i > _.shared_length) {
            i -= 1;
            _.structures.items[i].deinit(_.allocator);
            * = _.structures.pop();
        }
        _.next_id = @intCast(_.shared_length);
    }

    pub fn count(): usize {
        return _.structures.items.len;
    }

    pub fn findIndexById(id: i32): usize? {
        for (i of 0.._.structures.items.len) {
            if (_.structures.items[i].id == id) return i;
        }
        return null;
    }

    pub fn findById(*_, id: i32): (*const RecordStructure)? {
        for (i of 0.._.structures.items.len) {
            if (_.structures.items[i].id == id) {
                return &_.structures.items[i];
            }
        }
        return null;
    }

    pub fn findMatchingEntries(*_, entries: []const MapEntry): (*const RecordStructure)? {
        for (i of 0.._.structures.items.len) {
            if (_.structures.items[i].matchesEntries(entries)) {
                return &_.structures.items[i];
            }
        }
        return null;
    }

    pub fn findMatchingKeys(*_, keys: []const []const u8): (*const RecordStructure)? {
        for (i of 0.._.structures.items.len) {
            if (_.structures.items[i].matchesKeySlices(keys)) {
                return &_.structures.items[i];
            }
        }
        return null;
    }

    pub fn registerFromEntries(*_, entries: []const MapEntry, is_shared: bool): i32! {
        // Verify all keys are strings
        for (i of 0..entries.len) {
            if (entries[i].key.kind != ValueKind.Str) {
                return MsgpackrError.UnsupportedType;
            }
        }
        if (existing := _.findMatchingEntries(entries)) {
            return existing.id;
        }
        const limit = _.max_shared + _.max_own;
        if (_.structures.items.len >= limit) {
            return MsgpackrError.StructureLimitExceeded;
        }
        const id = _.next_id;
        _.next_id += 1;
        let rec = RecordStructure.init(id, is_shared);
        errdefer rec.deinit(_.allocator);
        for (i of 0..entries.len) {
            try rec.addKey(_.allocator, entries[i].key.bytes_val);
        }
        try _.structures.append(_.allocator, rec);
        if (is_shared) {
            _.shared_length = _.structures.items.len;
        }
        return id;
    }

    pub fn registerWithId(*_, id: i32, keys: []const []const u8, is_shared: bool): void! {
        // Replace if ID already exists
        for (i of 0.._.structures.items.len) {
            if (_.structures.items[i].id == id) {
                _.structures.items[i].deinit(_.allocator);
                let rec = RecordStructure.init(id, is_shared);
                errdefer rec.deinit(_.allocator);
                for (k of 0..keys.len) try rec.addKey(_.allocator, keys[k]);
                _.structures.items[i] = rec;
                return;
            }
        }
        let rec = RecordStructure.init(id, is_shared);
        errdefer rec.deinit(_.allocator);
        for (k of 0..keys.len) try rec.addKey(_.allocator, keys[k]);
        try _.structures.append(_.allocator, rec);
        if (id >= _.next_id) {
            _.next_id = id + 1;
        }
        if (is_shared && _.structures.items.len > _.shared_length) {
            _.shared_length = _.structures.items.len;
        }
    }

    pub fn allStringKeys(entries: []const MapEntry): bool {
        if (entries.len == 0) return false;
        for (i of 0..entries.len) {
            if (entries[i].key.kind != ValueKind.Str) return false;
        }
        return true;
    }
}

/// Checks if a single-byte record token (`0x40..0x7f`) maps to a valid record ID.
pub fn decodeRecordTokenId(token: u8): i32? {
    if (token >= 0x40 && token < 0x80) {
        return @intCast(token & 0x3f);
    }
    return null;
}

/// Encodes a record ID (0..63) to its single-byte inline token (`0x40..0x7f`).
pub fn encodeRecordTokenId(id: i32): u8? {
    if (id >= 0 && id < 64) {
        return @intCast(0x40 + id);
    }
    return null;
}

/// Collects strings for msgpackr bundled-string optimization (`0x62` extension).
pub struct StringBundle {
    pub allocator: std.mem.Allocator;
    pub one_byte: std.ArrayList(u8);
    pub multi_byte: std.ArrayList(u8);
    pub count: usize = 0;

    pub static fn init(allocator: std.mem.Allocator): StringBundle {
        return StringBundle {
            allocator: allocator,
            one_byte: .empty,
            multi_byte: .empty,
            count: 0,
        };
    }

    pub fn deinit(*_) {
        _.one_byte.deinit(_.allocator);
        _.multi_byte.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.one_byte.clearRetainingCapacity();
        _.multi_byte.clearRetainingCapacity();
        _.count = 0;
    }

    pub fn isAscii(s: []const u8): bool {
        for (i of 0..s.len) {
            if (s[i] >= 0x80) return false;
        }
        return true;
    }

    pub fn add(*_, s: []const u8): bool! {
        if (isAscii(s)) {
            try _.one_byte.appendSlice(_.allocator, s);
            _.count += 1;
            return true;
        }
        try _.multi_byte.appendSlice(_.allocator, s);
        _.count += 1;
        return false;
    }
}
