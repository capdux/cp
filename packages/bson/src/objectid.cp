// MongoDB 12-byte ObjectId implementation mirroring upstream `src/objectid.ts`.
// Layout: [4-byte big-endian Unix timestamp][5-byte random process unique][3-byte big-endian counter].
const std = @import("std");
import { BSONError } from "./error.cp";
import { getUint32BE, setUint32BE, toHex, toHexBuf, fromHexInto, toBase64 as encodeB64, fromBase64, randomBytes, bytesCompare, isValidHex as isHexStr } from "./byte_utils.cp";

let g_process_unique: [5]u8 = [0, 0, 0, 0, 0];
let g_process_unique_init: bool = false;
let g_index: u32 = 0;

fn ensureProcessUnique() {
    if (!g_process_unique_init) {
        randomBytes(&g_process_unique);
        let idx_bytes: [4]u8 = [0, 0, 0, 0];
        randomBytes(&idx_bytes);
        g_index = std.mem.readInt(u32, &idx_bytes, .big) & 0x00FFFFFF;
        g_process_unique_init = true;
    }
}

fn nextInc(): u32 {
    ensureProcessUnique();
    g_index = (g_index + 1) & 0x00FFFFFF;
    return g_index;
}

/// A class representation of the BSON ObjectId type (12 bytes).
pub struct ObjectId {
    pub id: [12]u8,

    /// Generate a new `ObjectId` using the current Unix timestamp (seconds) or a custom `time` value.
    pub static fn generate(time: u32?): ObjectId {
        ensureProcessUnique();
        const ts: u32 = time orelse blk: {
            let ts: std.c.timespec = undefined;
            * = std.c.clock_gettime(.REALTIME, &ts);
            const now_s: i64 = @intCast(ts.sec);
            break :blk if (now_s >= 0) @as(u32, @intCast(now_s)) else 0;
        };
        const inc = nextInc();
        let buf: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        // 4-byte timestamp (big-endian)
        std.mem.writeInt(u32, buf[0..4], ts, .big);
        // 5-byte process unique
        buf[4] = g_process_unique[0];
        buf[5] = g_process_unique[1];
        buf[6] = g_process_unique[2];
        buf[7] = g_process_unique[3];
        buf[8] = g_process_unique[4];
        // 3-byte counter (big-endian)
        buf[9] = @intCast((inc >> 16) & 0xFF);
        buf[10] = @intCast((inc >> 8) & 0xFF);
        buf[11] = @intCast(inc & 0xFF);
        return ObjectId { id: buf };
    }

    /// Generate a fresh ObjectId using the current wall-clock timestamp.
    pub static fn init(): ObjectId {
        return ObjectId.generate(null);
    }

    /// Construct an ObjectId from a 12-byte slice.
    pub static fn fromBytes(bytes: []const u8): !ObjectId {
        if (bytes.len != 12) return BSONError.InvalidObjectId;
        let out: [12]u8 = undefined;
        @memcpy(&out, bytes);
        return ObjectId { id: out };
    }

    /// Construct an ObjectId from a 24-character hexadecimal string.
    pub static fn createFromHexString(hex: []const u8): !ObjectId {
        if (hex.len != 24) return BSONError.InvalidObjectId;
        let out: [12]u8 = undefined;
        try fromHexInto(hex, &out);
        return ObjectId { id: out };
    }

    /// Alias for `createFromHexString`.
    pub static fn fromHex(hex: []const u8): !ObjectId {
        return try ObjectId.createFromHexString(hex);
    }

    /// Create an ObjectId with a specific Unix timestamp (in seconds) and zeroed random/counter bytes.
    pub static fn createFromTime(time: u32): ObjectId {
        let buf: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u32, buf[0..4], time, .big);
        return ObjectId { id: buf };
    }

    /// Create an ObjectId from a Base64 string encoding 12 bytes.
    pub static fn createFromBase64(alloc: std.mem.Allocator, b64: []const u8): !ObjectId {
        const bytes = try fromBase64(alloc, b64);
        defer { unsafe { alloc.free(bytes); } }
        return try ObjectId.fromBytes(bytes);
    }

    /// Return true if `hex` is a valid 24-character hexadecimal ObjectId string.
    pub static fn isValidHex(hex: []const u8): bool {
        return hex.len == 24 and isHexStr(hex);
    }

    /// Return true if `bytes` is a valid 12-byte ObjectId slice.
    pub static fn isValidBytes(bytes: []const u8): bool {
        return bytes.len == 12;
    }

    /// Return the 24-character lowercase hexadecimal string representation (allocated).
    pub fn toHexString(alloc: std.mem.Allocator): ![]u8 {
        return try toHex(alloc, &_.id);
    }

    /// Format the 24-character lowercase hex string into a fixed `[24]u8` buffer (zero allocation).
    pub fn toHexFixed(): [24]u8 {
        let out: [24]u8 = undefined;
        toHexBuf(&_.id, &out);
        return out;
    }

    /// Alias for `toHexString`.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return try _.toHexString(alloc);
    }

    /// Return the generation Unix timestamp in seconds (first 4 bytes, big-endian).
    pub fn getTimestamp(): u32 {
        return std.mem.readInt(u32, _.id[0..4], .big);
    }

    /// Return the generation timestamp in milliseconds since Unix epoch.
    pub fn getTimestampMs(): i64 {
        return @as(i64, _.getTimestamp()) * 1000;
    }

    /// Return true if this ObjectId equals `other`.
    pub fn equals(other: ObjectId): bool {
        const a = _.id;
        const b = other.id;
        return std.mem.eql(u8, &a, &b);
    }

    /// Compare two ObjectIds lexicographically (-1, 0, or 1).
    pub fn compare(other: ObjectId): i8 {
        const a = _.id;
        const b = other.id;
        return bytesCompare(&a, &b);
    }

    /// Return a copy of the raw 12 bytes.
    pub fn toBytes(): [12]u8 {
        return _.id;
    }

    /// Format as Extended JSON `{"$oid":"<24-hex>"}`.
    pub fn toExtendedJSON(alloc: std.mem.Allocator): ![]u8 {
        const hex = _.toHexFixed();
        return try std.fmt.allocPrint(alloc, "{{\"$oid\":\"{s}\"}}", .{ &hex });
    }

    /// Format for debugging: `new ObjectId('<24-hex>')`.
    pub fn inspect(alloc: std.mem.Allocator): ![]u8 {
        const hex = _.toHexFixed();
        return try std.fmt.allocPrint(alloc, "new ObjectId('{s}')", .{ &hex });
    }

    /// Encode this 12-byte ObjectId to a 16-char Base64 string.
    pub fn toBase64(alloc: std.mem.Allocator): ![]u8 {
        const raw = _.id;
        return try encodeB64(alloc, &raw);
    }

    /// Return the minimum possible ObjectId for a given Unix timestamp (seconds).
    pub static fn minForTimestamp(ts: u32): ObjectId {
        return ObjectId.createFromTime(ts);
    }

    /// Return the maximum possible ObjectId for a given Unix timestamp (seconds).
    pub static fn maxForTimestamp(ts: u32): ObjectId {
        let buf: [12]u8 = [0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF];
        std.mem.writeInt(u32, buf[0..4], ts, .big);
        return ObjectId { id: buf };
    }

    /// Try parsing an ObjectId hex string, returning `null` instead of an error if invalid.
    pub static fn parseOrNull(hex: []const u8): ObjectId? {
        return ObjectId.createFromHexString(hex) catch null;
    }

    /// Extract the 3-byte big-endian counter component (bytes 9..12).
    pub fn getCounter(): u32 {
        return (@as(u32, _.id[9]) << 16) | (@as(u32, _.id[10]) << 8) | @as(u32, _.id[11]);
    }

    /// Extract the 5-byte random process-unique component (bytes 4..9).
    pub fn getRandomBytes(): [5]u8 {
        let out: [5]u8 = undefined;
        @memcpy(&out, _.id[4..9]);
        return out;
    }

    /// Return true if all 12 bytes are zero.
    pub fn isZero(): bool {
        for (b of _.id) {
            if (b != 0) return false;
        }
        return true;
    }
}
