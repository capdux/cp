// Streaming TAR Archive, ArchiveBuilder, and Entries iterator with full PAX/GNU/Sparse support.
const std = @import("std");
import { EntryType } from "./entry_type.cp";
import { HEADER_SIZE, isZeroBlock, roundUpToBlock, truncateNull } from "./header_codec.cp";
import { Header } from "./header.cp";
import { PaxOverrides } from "./pax.cp";
import { Entry, UnpackOptions, Unpacked } from "./entry.cp";
import { VirtualFs } from "./fs.cp";

/// Builder for configuring an `Archive` reader before iteration or unpacking.
pub const ArchiveBuilder = struct {
    allocator: std.mem.Allocator,
    data: []const u8,
    ignore_zeros: bool,
    options: UnpackOptions,

    pub static fn new(allocator: std.mem.Allocator, data: []const u8): ArchiveBuilder {
        return ArchiveBuilder {
            allocator: allocator,
            data: data,
            ignore_zeros: false,
            options: UnpackOptions.default(),
        };
    }

    pub fn setIgnoreZeros(*_, ignore: bool): *ArchiveBuilder {
        _.ignore_zeros = ignore;
        return _;
    }

    pub fn setPreservePermissions(*_, preserve: bool): *ArchiveBuilder {
        _.options.preserve_permissions = preserve;
        return _;
    }

    pub fn setPreserveMtime(*_, preserve: bool): *ArchiveBuilder {
        _.options.preserve_mtime = preserve;
        return _;
    }

    pub fn setPreserveOwnerships(*_, preserve: bool): *ArchiveBuilder {
        _.options.preserve_ownerships = preserve;
        return _;
    }

    pub fn setUnpackXattrs(*_, unpack: bool): *ArchiveBuilder {
        _.options.unpack_xattrs = unpack;
        return _;
    }

    pub fn setOverwrite(*_, overwrite: bool): *ArchiveBuilder {
        _.options.overwrite = overwrite;
        return _;
    }

    pub fn setAllowExternalSymlinks(*_, allow: bool): *ArchiveBuilder {
        _.options.allow_external_symlinks = allow;
        return _;
    }

    pub fn build(): Archive {
        return Archive {
            allocator: _.allocator,
            data: _.data,
            ignore_zeros: _.ignore_zeros,
            options: _.options,
        };
    }
};

/// Streaming TAR archive reader over an in-memory byte slice.
pub const Archive = struct {
    allocator: std.mem.Allocator,
    data: []const u8,
    ignore_zeros: bool,
    options: UnpackOptions,

    pub static fn new(allocator: std.mem.Allocator, data: []const u8): Archive {
        return Archive {
            allocator: allocator,
            data: data,
            ignore_zeros: false,
            options: UnpackOptions.default(),
        };
    }

    pub fn setIgnoreZeros(*_, ignore: bool) { _.ignore_zeros = ignore; }
    pub fn setPreservePermissions(*_, preserve: bool) { _.options.preserve_permissions = preserve; }
    pub fn setPreserveMtime(*_, preserve: bool) { _.options.preserve_mtime = preserve; }
    pub fn setPreserveOwnerships(*_, preserve: bool) { _.options.preserve_ownerships = preserve; }
    pub fn setUnpackXattrs(*_, unpack: bool) { _.options.unpack_xattrs = unpack; }
    pub fn setOverwrite(*_, overwrite: bool) { _.options.overwrite = overwrite; }
    pub fn setAllowExternalSymlinks(*_, allow: bool) { _.options.allow_external_symlinks = allow; }

    /// Returns a resolved `Entries` iterator (applying PAX global/local and GNU longname/longlink extensions).
    pub fn entries(): Entries {
        return Entries.init(_.allocator, _.data, _.ignore_zeros, _.options);
    }

    /// Returns a `RawEntries` iterator yielding every raw 512-byte header and payload block without coalescing extensions.
    pub fn rawEntries(): RawEntries {
        return RawEntries.init(_.data, _.ignore_zeros);
    }

    /// Unpacks all entries in this archive into `vfs`, returning the count of extracted entries.
    pub fn unpackIntoVirtualFs(vfs: *VirtualFs): !usize {
        let it = _.entries();
        defer it.deinit();
        let count: usize = 0;
        while (entry_opt := it.next()?) {
            let entry = entry_opt;
            defer entry.deinit();
            const res = entry.unpackIntoVirtualFs(vfs)?;
            if (res == .Extracted) count += 1;
        }
        return count;
    }

    /// Counts the total number of resolved entries in this archive.
    pub fn entryCount(): !usize {
        let it = _.entries();
        defer it.deinit();
        let count: usize = 0;
        while (entry_opt := it.next()?) {
            let entry = entry_opt;
            entry.deinit();
            count += 1;
        }
        return count;
    }
};

/// A raw uncoalesced TAR record yielded by `RawEntries`.
pub const RawEntry = struct {
    header: Header,
    payload: []const u8,
    header_pos: u64,
    file_pos: u64,
};

/// Low-level iterator over raw 512-byte headers + payload blocks.
pub const RawEntries = struct {
    data: []const u8,
    pos: usize,
    ignore_zeros: bool,
    done: bool,

    pub static fn init(data: []const u8, ignore_zeros: bool): RawEntries {
        return RawEntries {
            data: data,
            pos: 0,
            ignore_zeros: ignore_zeros,
            done: false,
        };
    }

    pub fn next(*_): !(RawEntry?) {
        if (_.done) return null;

        while (true) {
            if (_.pos >= _.data.len) {
                _.done = true;
                return null;
            }
            if (_.pos + HEADER_SIZE > _.data.len) {
                _.done = true;
                return error.UnexpectedEof;
            }

            const hdr_pos: u64 = @intCast(_.pos);
            const raw_block = _.data[_.pos .. _.pos + HEADER_SIZE][0..HEADER_SIZE].*;
            if (isZeroBlock(&raw_block)) {
                _.pos += HEADER_SIZE;
                if (_.ignore_zeros) continue;
                // Standard TAR ends at two consecutive zero blocks (or EOF after one zero block)
                if (_.pos + HEADER_SIZE <= _.data.len) {
                    const next_block = _.data[_.pos .. _.pos + HEADER_SIZE][0..HEADER_SIZE].*;
                    if (isZeroBlock(&next_block)) {
                        _.pos += HEADER_SIZE;
                    }
                }
                _.done = true;
                return null;
            }

            const hdr = Header.fromBytes(raw_block);
            if (!(hdr.verifyCksum()?)) {
                _.done = true;
                return error.InvalidChecksum;
            }

            _.pos += HEADER_SIZE;
            const file_pos: u64 = @intCast(_.pos);
            const raw_size = hdr.size()?;
            const padded: usize = @intCast(roundUpToBlock(raw_size));
            const size_usize: usize = @intCast(raw_size);

            if (_.pos + size_usize > _.data.len) {
                _.done = true;
                return error.UnexpectedEof;
            }
            const payload = _.data[_.pos .. _.pos + size_usize];
            _.pos = @min(_.data.len, _.pos + padded);

            return RawEntry {
                header: hdr,
                payload: payload,
                header_pos: hdr_pos,
                file_pos: file_pos,
            };
        }
    }
};

/// High-level resolved iterator over TAR entries, handling PAX global (`g`), PAX local (`x`),
/// Solaris (`X`), GNU LongName (`L`), and GNU LongLink (`K`) extension records.
pub const Entries = struct {
    allocator: std.mem.Allocator,
    raw: RawEntries,
    options: UnpackOptions,
    global_pax_buf: ([]u8)?,
    global_overrides: PaxOverrides,

    pub static fn init(
        allocator: std.mem.Allocator,
        data: []const u8,
        ignore_zeros: bool,
        options: UnpackOptions,
    ): Entries {
        return Entries {
            allocator: allocator,
            raw: RawEntries.init(data, ignore_zeros),
            options: options,
            global_pax_buf: null,
            global_overrides: PaxOverrides.empty(),
        };
    }

    pub fn deinit(*_) {
        if (gb := _.global_pax_buf) {
            unsafe { _.allocator.free(gb); }
            _.global_pax_buf = null;
        }
    }

    pub fn next(*_): !(Entry?) {
        let local_overrides = PaxOverrides.empty();
        let local_pax_raw: ([]const u8)? = null;
        let gnu_long_name: ([]const u8)? = null;
        let gnu_long_link: ([]const u8)? = null;

        while (raw_entry := _.raw.next()?) {
            const et = raw_entry.header.entryType();

            if (et.isPaxGlobalExtensions()) {
                const copy = unsafe { _.allocator.dupe(u8, raw_entry.payload) }?;
                if (old := _.global_pax_buf) unsafe { _.allocator.free(old); }
                _.global_pax_buf = copy;
                _.global_overrides.applyRaw(copy)?;
                continue;
            }

            if (raw_entry.header.isPaxHeader()) {
                local_overrides.applyRaw(raw_entry.payload)?;
                local_pax_raw = raw_entry.payload;
                continue;
            }

            if (et.isGnuLongname()) {
                gnu_long_name = truncateNull(raw_entry.payload);
                continue;
            }

            if (et.isGnuLonglink()) {
                gnu_long_link = truncateNull(raw_entry.payload);
                continue;
            }

            const merged = _.global_overrides.mergedWith(local_overrides);
            const resolved = Entry.create(
                _.allocator,
                raw_entry.header,
                merged,
                gnu_long_name,
                gnu_long_link,
                local_pax_raw,
                raw_entry.payload,
                raw_entry.header_pos,
                raw_entry.file_pos,
                _.options,
            )?;
            return resolved;
        }

        return null;
    }
};
