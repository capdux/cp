// 512-byte TAR Header supporting Old (v7), POSIX UStar, and GNU (including sparse) formats.
const std = @import("std");
import { EntryType } from "./entry_type.cp";
import {
    HEADER_SIZE,
    isZeroBlock,
    truncateNull,
    octalFrom,
    octalInto,
    numFieldFrom,
    numFieldInto,
    copyInto,
    splitUstarPath,
    computeUnsignedChecksum,
    verifyHeaderChecksum,
} from "./header_codec.cp";

/// Controls which metadata fields `Builder` populates into generated headers.
pub const HeaderMode = enum(u8) {
    /// Populate all filesystem metadata (uid, gid, mtime, mode, dev, uname, gname).
    Complete = 0,
    /// Omit non-deterministic metadata (uid=0, gid=0, mtime=0, minimal permissions) for reproducible builds.
    Deterministic = 1,
};

/// A single GNU sparse extent descriptor (`offset` + `numbytes`, 24 bytes in header).
pub const GnuSparseHeader = struct {
    offset: [12]u8,
    numbytes: [12]u8,

    pub static fn fromBytes(bytes: *const [24]u8): GnuSparseHeader {
        let h: GnuSparseHeader = undefined;
        @memcpy(&h.offset, bytes[0..12]);
        @memcpy(&h.numbytes, bytes[12..24]);
        return h;
    }

    pub fn isEmpty(): bool {
        return _.offset[0] == 0 and _.numbytes[0] == 0;
    }

    pub fn entryOffset(): !u64 {
        return numFieldFrom(&_.offset);
    }

    pub fn entryNumBytes(): !u64 {
        return numFieldFrom(&_.numbytes);
    }
};

/// GNU extended sparse block (512 bytes: 21 sparse headers + 1-byte `isextended` flag).
pub const GnuExtSparseHeader = struct {
    raw: [512]u8,

    pub static fn fromBytes(bytes: [512]u8): GnuExtSparseHeader {
        return GnuExtSparseHeader { raw: bytes };
    }

    pub fn sparseEntry(idx: usize): GnuSparseHeader? {
        if (idx >= 21) return null;
        const start = idx * 24;
        return GnuSparseHeader.fromBytes(_.raw[start .. start + 24][0..24]);
    }

    pub fn isExtended(): bool {
        return _.raw[504] != 0;
    }
};

/// Format classification of a 512-byte TAR header.
pub const HeaderFormat = enum(u8) {
    Old = 0,
    Ustar = 1,
    Gnu = 2,
};

/// Representation of a 512-byte TAR header (`OldHeader`, `UstarHeader`, or `GnuHeader`).
///
/// Field layout (standard POSIX UStar / GNU):
/// - `[0..100]`   name
/// - `[100..108]` mode
/// - `[108..116]` uid
/// - `[116..124]` gid
/// - `[124..136]` size
/// - `[136..148]` mtime
/// - `[148..156]` cksum
/// - `[156]`      typeflag
/// - `[157..257]` linkname
/// - `[257..263]` magic (`"ustar\0"` for UStar, `"ustar "` for GNU)
/// - `[263..265]` version (`"00"` for UStar, `" \0"` for GNU)
/// - `[265..297]` uname
/// - `[297..329]` gname
/// - `[329..337]` devmajor
/// - `[337..345]` devminor
/// - `[345..500]` UStar prefix (155 bytes) OR GNU atime/ctime/offset/longnames/sparse/isextended/realsize
pub const Header = struct {
    bytes: [512]u8,

    /// Creates a blank zero-initialized v7 `OldHeader`.
    pub static fn newOld(): Header {
        return Header { bytes: @splat(0) };
    }

    /// Creates a new POSIX UStar header (`magic = "ustar\0"`, `version = "00"`).
    pub static fn newUstar(): Header {
        let h = Header { bytes: @splat(0) };
        @memcpy(h.bytes[257..263], "ustar\x00");
        @memcpy(h.bytes[263..265], "00");
        return h;
    }

    /// Creates a new GNU TAR header (`magic = "ustar "`, `version = " \0"`).
    pub static fn newGnu(): Header {
        let h = Header { bytes: @splat(0) };
        @memcpy(h.bytes[257..263], "ustar ");
        @memcpy(h.bytes[263..265], " \x00");
        return h;
    }

    /// Wraps an existing 512-byte raw header buffer.
    pub static fn fromBytes(raw: [512]u8): Header {
        return Header { bytes: raw };
    }

    /// Returns a read-only pointer to the 512-byte raw header.
    pub fn asBytes(): *const [512]u8 {
        return &_.bytes;
    }

    /// Returns a mutable pointer to the 512-byte raw header.
    pub fn asBytesMut(*_): *[512]u8 {
        return &_.bytes;
    }

    /// Returns `true` if all 512 bytes are zero.
    pub fn isZero(): bool {
        return isZeroBlock(&_.bytes);
    }

    /// Detects whether this header is `Ustar`, `Gnu`, or legacy `Old`.
    pub fn format(): HeaderFormat {
        if (std.mem.eql(u8, _.bytes[257..263], "ustar\x00")) return .Ustar;
        if (std.mem.eql(u8, _.bytes[257..263], "ustar ")) return .Gnu;
        return .Old;
    }

    pub fn isOld(): bool { return _.format() == .Old; }
    pub fn isUstar(): bool { return _.format() == .Ustar; }
    pub fn isGnu(): bool { return _.format() == .Gnu; }

    /// Returns the raw `name` field `[0..100]` truncated at the first NUL byte.
    pub fn pathBytes(): []const u8 {
        return truncateNull(_.bytes[0..100]);
    }

    /// Returns the UStar `prefix` field `[345..500]` truncated at NUL (empty for non-UStar).
    pub fn ustarPrefixBytes(): []const u8 {
        if (!_.isUstar()) return "";
        return truncateNull(_.bytes[345..500]);
    }

    /// Reconstructs the full header path (combining UStar `prefix + "/" + name` if prefix is non-empty).
    pub fn pathAlloc(allocator: std.mem.Allocator): ![]u8 {
        const name_part = _.pathBytes();
        const prefix = _.ustarPrefixBytes();
        if (prefix.len == 0) {
            return unsafe { allocator.dupe(u8, name_part) };
        }
        let out = unsafe { allocator.alloc(u8, prefix.len + 1 + name_part.len) }?;
        @memcpy(out[0..prefix.len], prefix);
        out[prefix.len] = '/';
        @memcpy(out[prefix.len + 1 ..], name_part);
        return out;
    }

    /// Sets the header path (using UStar `prefix` split if `isUstar()` and path > 100 bytes).
    pub fn setPath(*_, path: []const u8): !void {
        if (_.isUstar()) {
            const split = splitUstarPath(path)?;
            copyInto(_.bytes[0..100], split.name)?;
            copyInto(_.bytes[345..500], split.prefix)?;
            return;
        }
        copyInto(_.bytes[0..100], path)?;
    }

    /// Returns the raw `linkname` field `[157..257]` truncated at NUL, or `null` if empty.
    pub fn linkNameBytes(): ([]const u8)? {
        const s = truncateNull(_.bytes[157..257]);
        if (s.len == 0) return null;
        return s;
    }

    /// Sets the `linkname` field `[157..257]`.
    pub fn setLinkName(*_, target: []const u8): !void {
        copyInto(_.bytes[157..257], target)?;
    }

    /// Decodes the POSIX permission `mode` field `[100..108]`.
    pub fn mode(): !u32 {
        const v = numFieldFrom(_.bytes[100..108])?;
        return @intCast(v & 0xFFFF_FFFF);
    }

    /// Encodes the POSIX permission `mode` field `[100..108]`.
    pub fn setMode(*_, m: u32): !void {
        return octalInto(_.bytes[100..108], @as(u64, m));
    }

    /// Decodes the owner user ID `uid` field `[108..116]`.
    pub fn uid(): !u64 {
        return numFieldFrom(_.bytes[108..116]);
    }

    /// Encodes the owner user ID `uid` field `[108..116]`.
    pub fn setUid(*_, id: u64): !void {
        return numFieldInto(_.bytes[108..116], id);
    }

    /// Decodes the owner group ID `gid` field `[116..124]`.
    pub fn gid(): !u64 {
        return numFieldFrom(_.bytes[116..124]);
    }

    /// Encodes the owner group ID `gid` field `[116..124]`.
    pub fn setGid(*_, id: u64): !void {
        return numFieldInto(_.bytes[116..124], id);
    }

    /// Decodes the raw payload `size` field `[124..136]`.
    pub fn size(): !u64 {
        return numFieldFrom(_.bytes[124..136]);
    }

    /// Returns the logical entry size (0 for links/symlinks/dirs/fifos/devices, else `size()`).
    pub fn entrySize(): !u64 {
        const et = _.entryType();
        if (et.isDir() or et.isSymlink() or et.isHardLink() or et.isFifo() or et.isCharacterSpecial() or et.isBlockSpecial()) {
            return 0;
        }
        return _.size();
    }

    /// Encodes the payload `size` field `[124..136]`.
    pub fn setSize(*_, sz: u64): !void {
        return numFieldInto(_.bytes[124..136], sz);
    }

    /// Decodes the modification timestamp `mtime` field `[136..148]` (Unix seconds).
    pub fn mtime(): !u64 {
        return numFieldFrom(_.bytes[136..148]);
    }

    /// Encodes the modification timestamp `mtime` field `[136..148]` (Unix seconds).
    pub fn setMtime(*_, ts: u64): !void {
        return numFieldInto(_.bytes[136..148], ts);
    }

    /// Returns the `EntryType` decoded from byte `[156]`.
    pub fn entryType(): EntryType {
        return EntryType.fromByte(_.bytes[156]);
    }

    /// Sets the `EntryType` byte `[156]`.
    pub fn setEntryType(*_, et: EntryType) {
        _.bytes[156] = et.asByte();
    }

    /// Returns the UStar/GNU `uname` field `[265..297]` truncated at NUL.
    pub fn username(): ([]const u8)? {
        if (_.isOld()) return null;
        const s = truncateNull(_.bytes[265..297]);
        if (s.len == 0) return null;
        return s;
    }

    /// Sets the UStar/GNU `uname` field `[265..297]`.
    pub fn setUsername(*_, name: []const u8): !void {
        copyInto(_.bytes[265..297], name)?;
    }

    /// Returns the UStar/GNU `gname` field `[297..329]` truncated at NUL.
    pub fn groupname(): ([]const u8)? {
        if (_.isOld()) return null;
        const s = truncateNull(_.bytes[297..329]);
        if (s.len == 0) return null;
        return s;
    }

    /// Sets the UStar/GNU `gname` field `[297..329]`.
    pub fn setGroupname(*_, name: []const u8): !void {
        copyInto(_.bytes[297..329], name)?;
    }

    /// Returns the device major number `[329..337]`, or `null` if blank/old.
    pub fn deviceMajor(): !(u32?) {
        if (_.isOld()) return null;
        const tr = truncateNull(_.bytes[329..337]);
        if (std.mem.trim(u8, tr, " \x00").len == 0) return null;
        const v = numFieldFrom(_.bytes[329..337])?;
        return @intCast(v & 0xFFFF_FFFF);
    }

    /// Sets the device major number `[329..337]`.
    pub fn setDeviceMajor(*_, major: u32): !void {
        return octalInto(_.bytes[329..337], @as(u64, major));
    }

    /// Returns the device minor number `[337..345]`, or `null` if blank/old.
    pub fn deviceMinor(): !(u32?) {
        if (_.isOld()) return null;
        const tr = truncateNull(_.bytes[337..345]);
        if (std.mem.trim(u8, tr, " \x00").len == 0) return null;
        const v = numFieldFrom(_.bytes[337..345])?;
        return @intCast(v & 0xFFFF_FFFF);
    }

    /// Sets the device minor number `[337..345]`.
    pub fn setDeviceMinor(*_, minor: u32): !void {
        return octalInto(_.bytes[337..345], @as(u64, minor));
    }

    /// Reads the stored checksum value from `[148..156]`.
    pub fn cksum(): !u32 {
        const v = octalFrom(_.bytes[148..156])?;
        return @intCast(v & 0xFFFF_FFFF);
    }

    /// Recomputes and writes the 8-byte octal checksum into `[148..156]` (`6 octal digits + NUL + space`).
    pub fn setCksum(*_) {
        const sum = computeUnsignedChecksum(&_.bytes);
        octalInto(_.bytes[148..155], @as(u64, sum)) catch {};
        _.bytes[155] = ' ';
    }

    /// Verifies the stored checksum against the header bytes.
    pub fn verifyCksum(): !bool {
        return verifyHeaderChecksum(&_.bytes);
    }

    /// GNU sparse inline entry `idx` (`0..4`) at `[386..482]`.
    pub fn gnuSparseEntry(idx: usize): GnuSparseHeader? {
        if (!_.isGnu() or idx >= 4) return null;
        const start = 386 + idx * 24;
        return GnuSparseHeader.fromBytes(_.bytes[start .. start + 24][0..24]);
    }

    /// GNU sparse `isextended` flag at byte `[482]`.
    pub fn gnuSparseIsExtended(): bool {
        if (!_.isGnu()) return false;
        return _.bytes[482] != 0;
    }

    /// GNU sparse `realsize` field at `[483..495]`.
    pub fn gnuRealSize(): !(u64?) {
        if (!_.isGnu()) return null;
        if (_.bytes[483] == 0) return null;
        return numFieldFrom(_.bytes[483..495])?;
    }

    /// Returns `true` if this header is a valid PAX local (`x`), global (`g`), or Solaris (`X`) header.
    pub fn isPaxHeader(): bool {
        const et = _.entryType();
        if (et.isPaxLocalExtensions() or et.isPaxGlobalExtensions()) return true;
        if (et.isSolarisXHeader() and _.isUstar()) return true;
        return false;
    }

    /// Prepares a default UStar header for a given size and entry type with deterministic defaults.
    pub static fn prepare(sz: u64, et: EntryType, header_mode: HeaderMode): !Header {
        let h = Header.newUstar();
        h.setEntryType(et);
        h.setSize(sz)?;
        if (header_mode == .Deterministic) {
            h.setMode(if (et.isDir()) 0o755 else 0o644)?;
            h.setUid(0)?;
            h.setGid(0)?;
            h.setMtime(0)?;
        } else {
            h.setMode(if (et.isDir()) 0o755 else 0o644)?;
            h.setUid(0)?;
            h.setGid(0)?;
            h.setMtime(0)?;
        }
        return h;
    }
};
