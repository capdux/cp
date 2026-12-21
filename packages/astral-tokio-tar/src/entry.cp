// TAR archive Entry representation, reading, metadata resolution, and safe unpacking.
const std = @import("std");
import { EntryType } from "./entry_type.cp";
import { Header } from "./header.cp";
import { PaxExtensions, PaxOverrides, paxExtensions } from "./pax.cp";
import { sanitizeArchivePath, validateLinkTarget, VirtualFs } from "./fs.cp";

/// Outcome of unpacking an archive `Entry`.
pub const Unpacked = enum(u8) {
    /// Entry was extracted as a regular file, directory, symlink, or hard link.
    Extracted = 0,
    /// Entry was skipped (e.g. ignored special device or empty path).
    Skipped = 1,
};

/// Unpacking policy options mirroring `astral-tokio-tar`'s `Entry` / `Archive` flags.
pub const UnpackOptions = struct {
    preserve_permissions: bool,
    preserve_mtime: bool,
    preserve_ownerships: bool,
    unpack_xattrs: bool,
    overwrite: bool,
    allow_external_symlinks: bool,

    pub static fn default(): UnpackOptions {
        return UnpackOptions {
            preserve_permissions: false,
            preserve_mtime: true,
            preserve_ownerships: false,
            unpack_xattrs: false,
            overwrite: true,
            allow_external_symlinks: false,
        };
    }
};

/// A resolved entry yielded by iterating a TAR `Archive`.
/// Combines the 512-byte `Header` with any preceding PAX (`x`/`g`) and GNU (`L`/`K`) extensions.
pub const Entry = struct {
    allocator: std.mem.Allocator,
    header_val: Header,
    resolved_path: []u8,
    resolved_link: ([]u8)?,
    pax_raw: ([]u8)?,
    payload: []const u8,
    logical_size: u64,
    resolved_mtime: u64,
    resolved_uid: u64,
    resolved_gid: u64,
    raw_header_pos: u64,
    raw_file_pos: u64,
    read_cursor: usize,
    options: UnpackOptions,

    pub static fn create(
        allocator: std.mem.Allocator,
        header_val: Header,
        overrides: PaxOverrides,
        gnu_long_name: ([]const u8)?,
        gnu_long_link: ([]const u8)?,
        pax_raw_slice: ([]const u8)?,
        payload: []const u8,
        raw_header_pos: u64,
        raw_file_pos: u64,
        options: UnpackOptions,
    ): !Entry {
        // Path precedence: PAX GNU.sparse.name > PAX path > GNU LongName > Header (UStar prefix + name)
        const resolved_path = if (sn := overrides.gnu_sparse_name)
            unsafe { allocator.dupe(u8, sn) }?
        else if (pp := overrides.path)
            unsafe { allocator.dupe(u8, pp) }?
        else if (gn := gnu_long_name)
            unsafe { allocator.dupe(u8, gn) }?
        else
            header_val.pathAlloc(allocator)?;
        errdefer { unsafe { allocator.free(resolved_path); } }

        // Linkname precedence: PAX linkpath > GNU LongLink > Header linkname
        let resolved_link: ([]u8)? = null;
        if (pl := overrides.linkpath) {
            resolved_link = unsafe { allocator.dupe(u8, pl) }?;
        } else if (gl := gnu_long_link) {
            resolved_link = unsafe { allocator.dupe(u8, gl) }?;
        } else if (hl := header_val.linkNameBytes()) {
            resolved_link = unsafe { allocator.dupe(u8, hl) }?;
        }
        errdefer {
            if (rl := resolved_link) unsafe { allocator.free(rl); }
        }

        let pax_copy: ([]u8)? = null;
        if (pr := pax_raw_slice) {
            pax_copy = unsafe { allocator.dupe(u8, pr) }?;
        }
        errdefer {
            if (pc := pax_copy) unsafe { allocator.free(pc); }
        }

        const logical_size = overrides.gnu_sparse_size orelse
            overrides.size orelse
            (header_val.entrySize()?);
        const resolved_mtime = overrides.mtime orelse (header_val.mtime() catch 0);
        const resolved_uid = overrides.uid orelse (header_val.uid() catch 0);
        const resolved_gid = overrides.gid orelse (header_val.gid() catch 0);

        return Entry {
            allocator: allocator,
            header_val: header_val,
            resolved_path: resolved_path,
            resolved_link: resolved_link,
            pax_raw: pax_copy,
            payload: payload,
            logical_size: logical_size,
            resolved_mtime: resolved_mtime,
            resolved_uid: resolved_uid,
            resolved_gid: resolved_gid,
            raw_header_pos: raw_header_pos,
            raw_file_pos: raw_file_pos,
            read_cursor: 0,
            options: options,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.resolved_path); }
        if (rl := _.resolved_link) unsafe { _.allocator.free(rl); }
        if (pc := _.pax_raw) unsafe { _.allocator.free(pc); }
    }

    /// Returns the resolved path of this entry.
    pub fn path(): []const u8 {
        return _.resolved_path;
    }

    /// Returns the resolved link target (for symlinks and hard links), or `null`.
    pub fn linkName(): ([]const u8)? {
        return _.resolved_link;
    }

    /// Returns a pointer to the underlying 512-byte TAR `Header`.
    pub fn header(): *const Header {
        return &_.header_val;
    }

    /// Returns the `EntryType` of this entry.
    pub fn entryType(): EntryType {
        return _.header_val.entryType();
    }

    /// Returns the logical size in bytes of this entry.
    pub fn size(): u64 {
        return _.logical_size;
    }

    /// Returns the resolved modification timestamp (Unix seconds).
    pub fn mtime(): u64 {
        return _.resolved_mtime;
    }

    /// Returns the resolved owner UID.
    pub fn uid(): u64 {
        return _.resolved_uid;
    }

    /// Returns the resolved owner GID.
    pub fn gid(): u64 {
        return _.resolved_gid;
    }

    /// Returns the byte offset of this entry's header inside the archive stream.
    pub fn rawHeaderPosition(): u64 {
        return _.raw_header_pos;
    }

    /// Returns the byte offset of this entry's payload inside the archive stream.
    pub fn rawFilePosition(): u64 {
        return _.raw_file_pos;
    }

    /// Returns an iterator over any PAX extensions attached to this entry, or `null`.
    pub fn paxExtensionsIter(): PaxExtensions? {
        if (pr := _.pax_raw) {
            return paxExtensions(pr);
        }
        return null;
    }

    /// Returns the full payload slice directly without copying.
    pub fn data(): []const u8 {
        return _.payload;
    }

    /// Streaming read into `dst`, advancing the internal read cursor.
    pub fn read(*_, dst: []u8): usize {
        if (_.read_cursor >= _.payload.len) return 0;
        const avail = _.payload.len - _.read_cursor;
        const n = @min(avail, dst.len);
        @memcpy(dst[0..n], _.payload[_.read_cursor .. _.read_cursor + n]);
        _.read_cursor += n;
        return n;
    }

    /// Reads all remaining payload bytes into a newly allocated buffer.
    pub fn readToEnd(*_, allocator: std.mem.Allocator): ![]u8 {
        const rem = _.payload[_.read_cursor..];
        _.read_cursor = _.payload.len;
        return unsafe { allocator.dupe(u8, rem) };
    }

    // Policy setters matching upstream `Entry::set_*`.
    pub fn setPreservePermissions(*_, preserve: bool) { _.options.preserve_permissions = preserve; }
    pub fn setPreserveMtime(*_, preserve: bool) { _.options.preserve_mtime = preserve; }
    pub fn setUnpackXattrs(*_, unpack: bool) { _.options.unpack_xattrs = unpack; }
    pub fn setOverwrite(*_, overwrite: bool) { _.options.overwrite = overwrite; }
    pub fn setAllowExternalSymlinks(*_, allow: bool) { _.options.allow_external_symlinks = allow; }

    /// Safely unpacks this entry into `vfs`, enforcing path traversal and symlink-escape checks.
    pub fn unpackIntoVirtualFs(*_, vfs: *VirtualFs): !Unpacked {
        const clean = sanitizeArchivePath(_.allocator, _.resolved_path)?;
        defer { unsafe { _.allocator.free(clean); } }
        if (clean.len == 0) return .Skipped;

        const mode_val: u32 = if (_.options.preserve_permissions)
            (_.header_val.mode() catch 0o644)
        else
            (if (_.entryType().isDir()) 0o755 else 0o644);
        const mtime_val: u64 = if (_.options.preserve_mtime) _.resolved_mtime else 0;

        const et = _.entryType();
        if (et.isDir()) {
            vfs.putDir(clean, mode_val, mtime_val, _.resolved_uid, _.resolved_gid, _.options.overwrite)?;
            return .Extracted;
        }
        if (et.isFile() or et.isContiguous()) {
            vfs.putFile(clean, _.payload, mode_val, mtime_val, _.resolved_uid, _.resolved_gid, _.options.overwrite)?;
            return .Extracted;
        }
        if (et.isSymlink() or et.isHardLink()) {
            const target = _.resolved_link orelse return error.InvalidHeader;
            validateLinkTarget(clean, target, _.options.allow_external_symlinks)?;
            vfs.putLink(clean, target, et.isSymlink(), mode_val, mtime_val, _.resolved_uid, _.resolved_gid, _.options.overwrite)?;
            return .Extracted;
        }
        return .Skipped;
    }
};
