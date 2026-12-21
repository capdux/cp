// Ecosystem type adapters for PostgreSQL wire codecs:
// - `Uuid` (`uuid_08.rs` / `uuid_1.rs`)
// - `JsonValue` (`serde_json_1.rs` — `JSON` & `JSONB` with version byte 0x01)
// - `IpInet` & `IpCidr` (`cidr_02.rs` / `cidr_03.rs`)
// - `GeoPoint`, `GeoRect`, `GeoLineString` (`geo_types_06.rs` / `geo_types_07.rs`)
// - `MacAddress` (`eui48_04.rs` / `eui48_1.rs`)
// - `BitVec` (`bit_vec_06.rs` .. `bit_vec_09.rs`)
// - `SmolStr` (`smol_str_01.rs`)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    IsNull,
    ByteBuf,
    uuidToSql,
    uuidFromSql,
    macaddrToSql,
    macaddrFromSql,
    varbitToSql,
    varbitFromSql,
    Point,
    pointToSql,
    pointFromSql,
    PgBox,
    boxToSql,
    boxFromSql,
    Path,
    pathToSql,
    pathFromSql,
    IpAddr,
    Inet,
    inetToSql,
    inetFromSql,
    textToSql,
    textFromSql,
    writeLowerHex,
} from "../../postgres-protocol/src/index.cp";
import { Type } from "./type_gen.cp";
import { acceptsText } from "./core.cp";

// ======================== Uuid (uuid_08 / uuid_1) ========================

/// 128-bit UUID adapter for PostgreSQL `UUID` (`Type.UUID`).
pub struct Uuid {
    pub bytes: [16]u8,

    pub static fn fromBytes(b: [16]u8): Uuid {
        return Uuid { bytes: b };
    }

    pub fn asBytes(): [16]u8 {
        return _.bytes;
    }

    /// Parses a hyphenated or compact 32-hex-digit UUID string.
    pub static fn parse(s: []const u8): !Uuid {
        let out: [16]u8 = undefined;
        let hex_count: usize = 0;
        let hi_nibble: u8 = 0;
        let have_hi = false;

        for (i of 0..s.len) {
            const c = s[i];
            if (c == '-') continue;
            const nib: u8 = if (c >= '0' and c <= '9')
                c - '0'
            else if (c >= 'a' and c <= 'f')
                c - 'a' + 10
            else if (c >= 'A' and c <= 'F')
                c - 'A' + 10
            else
                return error.InvalidUuid;

            if (!have_hi) {
                hi_nibble = nib;
                have_hi = true;
            } else {
                if (hex_count >= 16) return error.InvalidUuid;
                out[hex_count] = (hi_nibble << 4) | nib;
                hex_count += 1;
                have_hi = false;
            }
        }
        if (have_hi or hex_count != 16) return error.InvalidUuid;
        return Uuid { bytes: out };
    }

    /// Formats as lowercase hyphenated UUID (`8-4-4-4-12`).
    pub fn formatHyphenated(alloc: std.mem.Allocator): ![]u8 {
        let hex: [32]u8 = undefined;
        * = writeLowerHex(&hex, &_.bytes);
        return std.fmt.allocPrint(
            alloc,
            "{s}-{s}-{s}-{s}-{s}",
            .{ hex[0..8], hex[8..12], hex[12..16], hex[16..20], hex[20..32] },
        );
    }

    pub fn eql(other: Uuid): bool {
        const a = _.bytes;
        const b = other.bytes;
        return std.mem.eql(u8, &a, &b);
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.UUID);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !Uuid {
        if (!Uuid.accepts(ty)) return error.WrongType;
        return Uuid { bytes: try uuidFromSql(raw) };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!Uuid.accepts(ty)) return error.WrongType;
        try uuidToSql(_.bytes, out);
        return IsNull.No;
    }
}

// ======================== Json / Jsonb (serde_json_1) ========================

/// Wrapper for PostgreSQL `JSON` and `JSONB` payloads, mirroring `postgres_types::Json<T>`.
/// Automatically handles the `JSONB` leading version byte `0x01`.
pub struct JsonValue {
    pub raw_json: []const u8,

    pub static fn new(json_str: []const u8): JsonValue {
        return JsonValue { raw_json: json_str };
    }

    pub fn asStr(): []const u8 {
        return _.raw_json;
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.JSON) or ty.eql(Type.JSONB);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !JsonValue {
        if (!JsonValue.accepts(ty)) return error.WrongType;
        let payload = raw;
        if (ty.eql(Type.JSONB)) {
            if (raw.len == 0 or raw[0] != 1) {
                return error.UnsupportedJsonbVersion;
            }
            payload = raw[1..];
        }
        if (!std.unicode.utf8ValidateSlice(payload)) {
            return error.InvalidUtf8;
        }
        return JsonValue { raw_json: payload };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!JsonValue.accepts(ty)) return error.WrongType;
        if (ty.eql(Type.JSONB)) {
            try out.putU8(1);
        }
        try out.putSlice(_.raw_json);
        return IsNull.No;
    }
}

// ======================== IpInet & IpCidr (cidr_02 / cidr_03) ========================

/// Adapter for PostgreSQL `INET` (host address + prefix length), mirroring `cidr::IpInet`.
pub struct IpInet {
    pub addr: IpAddr,
    pub prefix_len: u8,

    pub static fn newV4(octets: [4]u8, prefix_len: u8): !IpInet {
        if (prefix_len > 32) return error.InvalidNetmask;
        return IpInet { addr: IpAddr { V4: octets }, prefix_len: prefix_len };
    }

    pub static fn newV6(octets: [16]u8, prefix_len: u8): !IpInet {
        if (prefix_len > 128) return error.InvalidNetmask;
        return IpInet { addr: IpAddr { V6: octets }, prefix_len: prefix_len };
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.INET) or ty.eql(Type.CIDR);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !IpInet {
        if (!IpInet.accepts(ty)) return error.WrongType;
        const inet = try inetFromSql(raw);
        return IpInet { addr: inet.addr(), prefix_len: inet.netmask() };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!IpInet.accepts(ty)) return error.WrongType;
        try inetToSql(_.addr, _.prefix_len, out);
        return IsNull.No;
    }
}

/// Checks that host bits beyond `prefix_len` are all zero (required for strict `CIDR`).
fn hasZeroHostBits(addr: IpAddr, prefix_len: u8): bool {
    const bytes: []const u8 = switch (addr) {
        .V4 => |*b| b,
        .V6 => |*b| b,
    };
    const full_bytes: usize = @as(usize, prefix_len) / 8;
    const rem_bits: u3 = @intCast(@as(usize, prefix_len) % 8);
    if (full_bytes < bytes.len and rem_bits > 0) {
        const mask: u8 = (@as(u8, 1) << (7 - rem_bits + 1)) - 1;
        if ((bytes[full_bytes] & mask) != 0) return false;
        let i = full_bytes + 1;
        while (i < bytes.len) {
            if (bytes[i] != 0) return false;
            i += 1;
        }
        return true;
    }
    let i = full_bytes;
    while (i < bytes.len) {
        if (bytes[i] != 0) return false;
        i += 1;
    }
    return true;
}

/// Adapter for PostgreSQL `CIDR` (network address with zero host bits), mirroring `cidr::IpCidr`.
pub struct IpCidr {
    pub addr: IpAddr,
    pub prefix_len: u8,

    pub static fn new(addr: IpAddr, prefix_len: u8): !IpCidr {
        const max_bits: u8 = switch (addr) {
            .V4 => 32,
            .V6 => 128,
        };
        if (prefix_len > max_bits) return error.InvalidNetmask;
        if (!hasZeroHostBits(addr, prefix_len)) return error.NonZeroHostBits;
        return IpCidr { addr: addr, prefix_len: prefix_len };
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.CIDR) or ty.eql(Type.INET);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !IpCidr {
        if (!IpCidr.accepts(ty)) return error.WrongType;
        const inet = try inetFromSql(raw);
        return IpCidr.new(inet.addr(), inet.netmask());
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!IpCidr.accepts(ty)) return error.WrongType;
        try inetToSql(_.addr, _.prefix_len, out);
        return IsNull.No;
    }
}

// ======================== Geometry (geo_types_06 / geo_types_07) ========================

/// 2D point adapter for PostgreSQL `POINT`, mirroring `geo_types::Point<f64>`.
pub struct GeoPoint {
    pub x: f64,
    pub y: f64,

    pub static fn new(x: f64, y: f64): GeoPoint {
        return GeoPoint { x: x, y: y };
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.POINT);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !GeoPoint {
        if (!GeoPoint.accepts(ty)) return error.WrongType;
        const p = try pointFromSql(raw);
        return GeoPoint { x: p.x(), y: p.y() };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!GeoPoint.accepts(ty)) return error.WrongType;
        try pointToSql(_.x, _.y, out);
        return IsNull.No;
    }
}

/// 2D axis-aligned rectangle adapter for PostgreSQL `BOX`, mirroring `geo_types::Rect<f64>`.
pub struct GeoRect {
    pub min: GeoPoint,
    pub max: GeoPoint,

    pub static fn new(p1: GeoPoint, p2: GeoPoint): GeoRect {
        return GeoRect {
            min: GeoPoint {
                x: if (p1.x < p2.x) p1.x else p2.x,
                y: if (p1.y < p2.y) p1.y else p2.y,
            },
            max: GeoPoint {
                x: if (p1.x > p2.x) p1.x else p2.x,
                y: if (p1.y > p2.y) p1.y else p2.y,
            },
        };
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.BOX);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !GeoRect {
        if (!GeoRect.accepts(ty)) return error.WrongType;
        const b = try boxFromSql(raw);
        return GeoRect.new(
            GeoPoint.new(b.lowerLeft().x(), b.lowerLeft().y()),
            GeoPoint.new(b.upperRight().x(), b.upperRight().y()),
        );
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!GeoRect.accepts(ty)) return error.WrongType;
        try boxToSql(_.max.x, _.max.y, _.min.x, _.min.y, out);
        return IsNull.No;
    }
}

/// Polyline adapter for PostgreSQL `PATH`, mirroring `geo_types::LineString<f64>`.
pub struct GeoLineString {
    pub points: std.ArrayList(GeoPoint),
    pub closed: bool,

    pub static fn new(closed: bool): GeoLineString {
        return GeoLineString {
            points: std.ArrayList(GeoPoint).empty,
            closed: closed,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.points.deinit(alloc);
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.PATH);
    }

    pub static fn fromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): !GeoLineString {
        if (!GeoLineString.accepts(ty)) return error.WrongType;
        const pth = try pathFromSql(raw);
        let ls = GeoLineString.new(pth.closed());
        errdefer ls.deinit(alloc);
        let it = pth.points();
        while (pt := try it.next()) {
            try ls.points.append(alloc, GeoPoint.new(pt.x(), pt.y()));
        }
        return ls;
    }

    pub fn toSql(alloc: std.mem.Allocator, ty: Type, out: *ByteBuf): !IsNull {
        if (!GeoLineString.accepts(ty)) return error.WrongType;
        let pts = try unsafe { alloc.alloc(Point, _.points.items.len) };
        defer { unsafe { alloc.free(pts); } }
        for (i of 0.._.points.items.len) {
            pts[i] = Point { x_val: _.points.items[i].x, y_val: _.points.items[i].y };
        }
        try pathToSql(_.closed, pts, out);
        return IsNull.No;
    }
}

// ======================== MacAddress (eui48_04 / eui48_1) ========================

/// 6-byte IEEE EUI-48 MAC address adapter for PostgreSQL `MACADDR`.
pub struct MacAddress {
    pub bytes: [6]u8,

    pub static fn new(b: [6]u8): MacAddress {
        return MacAddress { bytes: b };
    }

    pub fn formatColon(alloc: std.mem.Allocator): ![]u8 {
        let hex: [12]u8 = undefined;
        * = writeLowerHex(&hex, &_.bytes);
        return std.fmt.allocPrint(
            alloc,
            "{s}:{s}:{s}:{s}:{s}:{s}",
            .{ hex[0..2], hex[2..4], hex[4..6], hex[6..8], hex[8..10], hex[10..12] },
        );
    }

    pub fn eql(other: MacAddress): bool {
        const a = _.bytes;
        const b = other.bytes;
        return std.mem.eql(u8, &a, &b);
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.MACADDR);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !MacAddress {
        if (!MacAddress.accepts(ty)) return error.WrongType;
        return MacAddress { bytes: try macaddrFromSql(raw) };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!MacAddress.accepts(ty)) return error.WrongType;
        try macaddrToSql(_.bytes, out);
        return IsNull.No;
    }
}

// ======================== BitVec (bit_vec_06 .. bit_vec_09) ========================

/// Bit vector adapter for PostgreSQL `BIT` and `VARBIT`, mirroring `bit_vec::BitVec`.
pub struct BitVec {
    pub alloc: std.mem.Allocator,
    pub bit_len: usize,
    pub data: std.ArrayList(u8),

    pub static fn fromBytes(alloc: std.mem.Allocator, bit_len: usize, bytes: []const u8): !BitVec {
        let list = OwnedBytes.init(alloc);
        try list.appendSlice(bytes);
        return BitVec { alloc: alloc, bit_len: bit_len, data: list };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.bit_len;
    }

    pub fn get(idx: usize): bool? {
        if (idx >= _.bit_len) return null;
        const byte_idx = idx / 8;
        const shift: u3 = @intCast(7 - (idx % 8));
        return ((_.data.items[byte_idx] >> shift) & 1) != 0;
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.BIT) or ty.eql(Type.VARBIT);
    }

    pub static fn fromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): !BitVec {
        if (!BitVec.accepts(ty)) return error.WrongType;
        const vb = try varbitFromSql(raw);
        return BitVec.fromBytes(alloc, vb.len(), vb.bytes());
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!BitVec.accepts(ty)) return error.WrongType;
        try varbitToSql(_.bit_len, _.data.items, out);
        return IsNull.No;
    }
}

// ======================== SmolStr (smol_str_01) ========================

/// Inline-optimized small string adapter for PostgreSQL text types, mirroring `smol_str::SmolStr`.
pub struct SmolStr {
    pub inline_buf: [24]u8,
    pub heap_buf: ([]u8)?,
    pub length: usize,

    pub static fn new(alloc: std.mem.Allocator, s: []const u8): !SmolStr {
        let out = SmolStr {
            inline_buf: undefined,
            heap_buf: null,
            length: s.len,
        };
        if (s.len <= 24) {
            @memcpy(out.inline_buf[0..s.len], s);
        } else {
            out.heap_buf = try unsafe { alloc.dupe(u8, s) };
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (hb := _.heap_buf) {
            unsafe { alloc.free(hb); }
            _.heap_buf = null;
        }
    }

    pub fn asStr(): []const u8 {
        if (hb := _.heap_buf) {
            return hb;
        }
        return _.inline_buf[0.._.length];
    }

    pub fn isInline(): bool {
        return _.heap_buf == null;
    }

    pub static fn accepts(ty: Type): bool {
        return acceptsText(ty);
    }

    pub static fn fromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): !SmolStr {
        if (!SmolStr.accepts(ty)) return error.WrongType;
        const s = try textFromSql(raw);
        return SmolStr.new(alloc, s);
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!SmolStr.accepts(ty)) return error.WrongType;
        try textToSql(_.asStr(), out);
        return IsNull.No;
    }
}
