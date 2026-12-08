// Typed header views matching upstream `OldHeader`, `UstarHeader`, and `GnuHeader`.
const std = @import("std");
import { EntryType } from "./entry_type.cp";
import {
    truncateNull,
    octalFrom,
    octalInto,
    numFieldFrom,
    numFieldInto,
    copyInto,
    splitUstarPath,
    computeUnsignedChecksum,
} from "./header_codec.cp";
import { Header, GnuSparseHeader } from "./header.cp";

/// Legacy v7 (`OldHeader`) typed view over a 512-byte TAR header.
pub const OldHeader = struct {
    header: Header,

    pub static fn new(): OldHeader {
        return OldHeader { header: Header.newOld() };
    }

    pub static fn fromHeader(h: Header): OldHeader {
        return OldHeader { header: h };
    }

    pub fn intoHeader(): Header { return _.header; }
    pub fn asBytes(): *const [512]u8 { return _.header.asBytes(); }
    pub fn nameBytes(): []const u8 { return truncateNull(_.header.bytes[0..100]); }
    pub fn setName(*_, name: []const u8): !void { return copyInto(_.header.bytes[0..100], name); }
    pub fn mode(): !u32 { return _.header.mode(); }
    pub fn setMode(*_, m: u32): !void { return _.header.setMode(m); }
    pub fn uid(): !u64 { return _.header.uid(); }
    pub fn setUid(*_, id: u64): !void { return _.header.setUid(id); }
    pub fn gid(): !u64 { return _.header.gid(); }
    pub fn setGid(*_, id: u64): !void { return _.header.setGid(id); }
    pub fn size(): !u64 { return _.header.size(); }
    pub fn setSize(*_, sz: u64): !void { return _.header.setSize(sz); }
    pub fn mtime(): !u64 { return _.header.mtime(); }
    pub fn setMtime(*_, ts: u64): !void { return _.header.setMtime(ts); }
    pub fn entryType(): EntryType { return _.header.entryType(); }
    pub fn setEntryType(*_, et: EntryType) { _.header.setEntryType(et); }
    pub fn linkNameBytes(): ([]const u8)? { return _.header.linkNameBytes(); }
    pub fn setLinkName(*_, target: []const u8): !void { return _.header.setLinkName(target); }
    pub fn cksum(): !u32 { return _.header.cksum(); }
    pub fn setCksum(*_) { _.header.setCksum(); }
};

/// POSIX.1-1988 (`UstarHeader`) typed view over a 512-byte TAR header.
pub const UstarHeader = struct {
    header: Header,

    pub static fn new(): UstarHeader {
        return UstarHeader { header: Header.newUstar() };
    }

    pub static fn fromHeader(h: Header): UstarHeader? {
        if (!h.isUstar()) return null;
        return UstarHeader { header: h };
    }

    pub fn intoHeader(): Header { return _.header; }
    pub fn asBytes(): *const [512]u8 { return _.header.asBytes(); }
    pub fn magic(): []const u8 { return _.header.bytes[257..263]; }
    pub fn version(): []const u8 { return _.header.bytes[263..265]; }
    pub fn nameBytes(): []const u8 { return truncateNull(_.header.bytes[0..100]); }
    pub fn prefixBytes(): []const u8 { return truncateNull(_.header.bytes[345..500]); }

    pub fn setPath(*_, path: []const u8): !void {
        const split = splitUstarPath(path)?;
        copyInto(_.header.bytes[0..100], split.name)?;
        copyInto(_.header.bytes[345..500], split.prefix)?;
    }

    pub fn pathAlloc(allocator: std.mem.Allocator): ![]u8 {
        return _.header.pathAlloc(allocator);
    }

    pub fn mode(): !u32 { return _.header.mode(); }
    pub fn setMode(*_, m: u32): !void { return _.header.setMode(m); }
    pub fn uid(): !u64 { return _.header.uid(); }
    pub fn setUid(*_, id: u64): !void { return _.header.setUid(id); }
    pub fn gid(): !u64 { return _.header.gid(); }
    pub fn setGid(*_, id: u64): !void { return _.header.setGid(id); }
    pub fn size(): !u64 { return _.header.size(); }
    pub fn setSize(*_, sz: u64): !void { return _.header.setSize(sz); }
    pub fn mtime(): !u64 { return _.header.mtime(); }
    pub fn setMtime(*_, ts: u64): !void { return _.header.setMtime(ts); }
    pub fn entryType(): EntryType { return _.header.entryType(); }
    pub fn setEntryType(*_, et: EntryType) { _.header.setEntryType(et); }
    pub fn linkNameBytes(): ([]const u8)? { return _.header.linkNameBytes(); }
    pub fn setLinkName(*_, target: []const u8): !void { return _.header.setLinkName(target); }
    pub fn username(): ([]const u8)? { return _.header.username(); }
    pub fn setUsername(*_, name: []const u8): !void { return _.header.setUsername(name); }
    pub fn groupname(): ([]const u8)? { return _.header.groupname(); }
    pub fn setGroupname(*_, name: []const u8): !void { return _.header.setGroupname(name); }
    pub fn deviceMajor(): !(u32?) { return _.header.deviceMajor(); }
    pub fn setDeviceMajor(*_, major: u32): !void { return _.header.setDeviceMajor(major); }
    pub fn deviceMinor(): !(u32?) { return _.header.deviceMinor(); }
    pub fn setDeviceMinor(*_, minor: u32): !void { return _.header.setDeviceMinor(minor); }
    pub fn cksum(): !u32 { return _.header.cksum(); }
    pub fn setCksum(*_) { _.header.setCksum(); }

    /// Checks whether this UStar header has valid PAX-compatible numeric fields
    /// (used to validate Solaris `X` extended headers, matching upstream `has_pax_numeric_fields`).
    pub fn hasPaxNumericFields(): bool {
        * = _.header.mode() catch return false;
        * = _.header.uid() catch return false;
        * = _.header.gid() catch return false;
        * = _.header.size() catch return false;
        * = _.header.mtime() catch return false;
        return true;
    }
};

/// GNU TAR (`GnuHeader`) typed view with atime, ctime, offset, sparse entries, and realsize fields.
pub const GnuHeader = struct {
    header: Header,

    pub static fn new(): GnuHeader {
        return GnuHeader { header: Header.newGnu() };
    }

    pub static fn fromHeader(h: Header): GnuHeader? {
        if (!h.isGnu()) return null;
        return GnuHeader { header: h };
    }

    pub fn intoHeader(): Header { return _.header; }
    pub fn asBytes(): *const [512]u8 { return _.header.asBytes(); }
    pub fn magic(): []const u8 { return _.header.bytes[257..263]; }
    pub fn version(): []const u8 { return _.header.bytes[263..265]; }
    pub fn nameBytes(): []const u8 { return truncateNull(_.header.bytes[0..100]); }
    pub fn setName(*_, name: []const u8): !void { return copyInto(_.header.bytes[0..100], name); }
    pub fn mode(): !u32 { return _.header.mode(); }
    pub fn setMode(*_, m: u32): !void { return _.header.setMode(m); }
    pub fn uid(): !u64 { return _.header.uid(); }
    pub fn setUid(*_, id: u64): !void { return _.header.setUid(id); }
    pub fn gid(): !u64 { return _.header.gid(); }
    pub fn setGid(*_, id: u64): !void { return _.header.setGid(id); }
    pub fn size(): !u64 { return _.header.size(); }
    pub fn setSize(*_, sz: u64): !void { return _.header.setSize(sz); }
    pub fn mtime(): !u64 { return _.header.mtime(); }
    pub fn setMtime(*_, ts: u64): !void { return _.header.setMtime(ts); }
    pub fn entryType(): EntryType { return _.header.entryType(); }
    pub fn setEntryType(*_, et: EntryType) { _.header.setEntryType(et); }
    pub fn linkNameBytes(): ([]const u8)? { return _.header.linkNameBytes(); }
    pub fn setLinkName(*_, target: []const u8): !void { return _.header.setLinkName(target); }
    pub fn username(): ([]const u8)? { return _.header.username(); }
    pub fn setUsername(*_, name: []const u8): !void { return _.header.setUsername(name); }
    pub fn groupname(): ([]const u8)? { return _.header.groupname(); }
    pub fn setGroupname(*_, name: []const u8): !void { return _.header.setGroupname(name); }
    pub fn cksum(): !u32 { return _.header.cksum(); }
    pub fn setCksum(*_) { _.header.setCksum(); }

    /// GNU `atime` field `[345..357]`.
    pub fn atime(): !(u64?) {
        if (_.header.bytes[345] == 0) return null;
        return numFieldFrom(_.header.bytes[345..357])?;
    }

    pub fn setAtime(*_, ts: u64): !void {
        return numFieldInto(_.header.bytes[345..357], ts);
    }

    /// GNU `ctime` field `[357..369]`.
    pub fn ctime(): !(u64?) {
        if (_.header.bytes[357] == 0) return null;
        return numFieldFrom(_.header.bytes[357..369])?;
    }

    pub fn setCtime(*_, ts: u64): !void {
        return numFieldInto(_.header.bytes[357..369], ts);
    }

    /// GNU multi-volume `offset` field `[369..381]`.
    pub fn offset(): !(u64?) {
        if (_.header.bytes[369] == 0) return null;
        return numFieldFrom(_.header.bytes[369..381])?;
    }

    pub fn setOffset(*_, off: u64): !void {
        return numFieldInto(_.header.bytes[369..381], off);
    }

    /// GNU sparse `realsize` field `[483..495]`.
    pub fn realSize(): !(u64?) {
        return _.header.gnuRealSize();
    }

    pub fn setRealSize(*_, sz: u64): !void {
        return numFieldInto(_.header.bytes[483..495], sz);
    }

    /// Sets inline GNU sparse entry `idx` (`0..4`) at `[386 + idx*24 ..]`.
    pub fn setSparseEntry(*_, idx: usize, off: u64, numbytes: u64): !void {
        if (idx >= 4) return error.OutOfBounds;
        const start = 386 + idx * 24;
        numFieldInto(_.header.bytes[start .. start + 12], off)?;
        numFieldInto(_.header.bytes[start + 12 .. start + 24], numbytes)?;
    }

    pub fn sparseEntry(idx: usize): GnuSparseHeader? {
        return _.header.gnuSparseEntry(idx);
    }

    pub fn setIsExtended(*_, ext: bool) {
        _.header.bytes[482] = if (ext) 1 else 0;
    }

    pub fn isExtended(): bool {
        return _.header.gnuSparseIsExtended();
    }
};

/// Formats a human-readable single-line summary of a `Header` (mode, size, type, path).
pub fn formatHeaderSummary(buf: []u8, header: *const Header): ![]const u8 {
    const mode_val = header.mode() catch 0;
    const sz = header.size() catch 0;
    const et = header.entryType();
    const name = header.pathBytes();
    return std.fmt.bufPrint(
        buf,
        "{s} mode=0o{o} size={d} path=\"{s}\"",
        .{ et.name(), mode_val, sz, name },
    );
}
