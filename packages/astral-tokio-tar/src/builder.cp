// Streaming TAR archive Builder with automatic UStar / GNU LongName / PAX extension emission.
const std = @import("std");
import { EntryType } from "./entry_type.cp";
import { HEADER_SIZE, paddingForSize, splitUstarPath } from "./header_codec.cp";
import { Header, HeaderMode } from "./header.cp";
import { appendPaxRecord } from "./pax.cp";

const ZERO_BLOCK: [512]u8 = @splat(0);

/// Builder for constructing POSIX UStar / GNU / PAX TAR archives into a byte buffer.
pub const Builder = struct {
    allocator: std.mem.Allocator,
    buffer: std.ArrayListUnmanaged(u8),
    mode: HeaderMode,
    follow: bool,
    finished: bool,

    pub static fn new(allocator: std.mem.Allocator): Builder {
        return Builder {
            allocator: allocator,
            buffer: std.ArrayListUnmanaged(u8).empty,
            mode: .Complete,
            follow: true,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    /// Configures header metadata mode (`Complete` or `Deterministic`).
    pub fn setMode(*_, m: HeaderMode) {
        _.mode = m;
    }

    /// Configures whether symlinks should be followed when adding paths.
    pub fn followSymlinks(*_, follow: bool) {
        _.follow = follow;
    }

    /// Appends a raw 512-byte `Header` and `data` payload, padding to a 512-byte block boundary.
    pub fn append(*_, header: *Header, data: []const u8): !void {
        if (_.finished) return error.AlreadyFinished;
        header.setCksum();
        _.buffer.appendSlice(_.allocator, header.asBytes())?;
        _.buffer.appendSlice(_.allocator, data)?;
        const pad = paddingForSize(@intCast(data.len));
        if (pad > 0) {
            _.buffer.appendSlice(_.allocator, ZERO_BLOCK[0..pad])?;
        }
    }

    /// Appends a GNU LongName (`L`) extension header for paths exceeding 100 bytes.
    pub fn appendGnuLongName(*_, long_path: []const u8): !void {
        if (_.finished) return error.AlreadyFinished;
        let payload = unsafe { _.allocator.alloc(u8, long_path.len + 1) }?;
        defer { unsafe { _.allocator.free(payload); } }
        @memcpy(payload[0..long_path.len], long_path);
        payload[long_path.len] = 0;

        let hdr = Header.newGnu();
        hdr.setPath("././@LongLink")?;
        hdr.setEntryType(.GNULongName);
        hdr.setMode(0)?;
        hdr.setUid(0)?;
        hdr.setGid(0)?;
        hdr.setMtime(0)?;
        hdr.setSize(@intCast(payload.len))?;
        _.append(&hdr, payload)?;
    }

    /// Appends a GNU LongLink (`K`) extension header for link targets exceeding 100 bytes.
    pub fn appendGnuLongLink(*_, long_target: []const u8): !void {
        if (_.finished) return error.AlreadyFinished;
        let payload = unsafe { _.allocator.alloc(u8, long_target.len + 1) }?;
        defer { unsafe { _.allocator.free(payload); } }
        @memcpy(payload[0..long_target.len], long_target);
        payload[long_target.len] = 0;

        let hdr = Header.newGnu();
        hdr.setPath("././@LongLink")?;
        hdr.setEntryType(.GNULongLink);
        hdr.setMode(0)?;
        hdr.setUid(0)?;
        hdr.setGid(0)?;
        hdr.setMtime(0)?;
        hdr.setSize(@intCast(payload.len))?;
        _.append(&hdr, payload)?;
    }

    /// Appends a PAX local (`x`) extended header containing the provided key/value pairs.
    pub fn appendPaxExtensions(*_, keys: []const []const u8, values: []const []const u8): !void {
        if (_.finished) return error.AlreadyFinished;
        if (keys.len != values.len) return error.InvalidPaxExtension;

        let body = std.ArrayListUnmanaged(u8).empty;
        defer body.deinit(_.allocator);
        let i: usize = 0;
        while (i < keys.len) {
            appendPaxRecord(_.allocator, &body, keys[i], values[i])?;
            i += 1;
        }

        let hdr = Header.newUstar();
        hdr.setPath("PaxHeader")?;
        hdr.setEntryType(.XHeader);
        hdr.setMode(0o644)?;
        hdr.setUid(0)?;
        hdr.setGid(0)?;
        hdr.setMtime(0)?;
        hdr.setSize(@intCast(body.items.len))?;
        _.append(&hdr, body.items)?;
    }

    /// Appends a PAX global (`g`) extended header applying default attributes to all subsequent entries.
    pub fn appendPaxGlobalExtensions(*_, keys: []const []const u8, values: []const []const u8): !void {
        if (_.finished) return error.AlreadyFinished;
        if (keys.len != values.len) return error.InvalidPaxExtension;

        let body = std.ArrayListUnmanaged(u8).empty;
        defer body.deinit(_.allocator);
        let i: usize = 0;
        while (i < keys.len) {
            appendPaxRecord(_.allocator, &body, keys[i], values[i])?;
            i += 1;
        }

        let hdr = Header.newUstar();
        hdr.setPath("GlobalPaxHeader")?;
        hdr.setEntryType(.XGlobalHeader);
        hdr.setMode(0o644)?;
        hdr.setUid(0)?;
        hdr.setGid(0)?;
        hdr.setMtime(0)?;
        hdr.setSize(@intCast(body.items.len))?;
        _.append(&hdr, body.items)?;
    }

    /// Appends a regular file entry at `path` with `data`, automatically emitting a PAX or GNU
    /// long-name header when `path` cannot fit directly in the UStar header.
    pub fn appendData(*_, header: *Header, path: []const u8, data: []const u8): !void {
        if (_.finished) return error.AlreadyFinished;
        header.setSize(@intCast(data.len))?;

        const fits_ustar = blk: {
            * = splitUstarPath(path) catch {
                break :blk false;
            };
            break :blk true;
        };

        if (fits_ustar and header.isUstar()) {
            header.setPath(path)?;
        } else if (path.len <= 100) {
            header.setPath(path)?;
        } else {
            const ks: [1][]const u8 = ["path"];
            const vs: [1][]const u8 = [path];
            _.appendPaxExtensions(&ks, &vs)?;
            header.setPath(path[0..@min(path.len, 100)])?;
        }

        _.append(header, data)?;
    }

    /// Convenience helper: appends a regular file with default UStar header metadata.
    pub fn appendFile(*_, path: []const u8, data: []const u8): !void {
        let hdr = Header.prepare(@intCast(data.len), .Regular, _.mode)?;
        _.appendData(&hdr, path, data)?;
    }

    /// Convenience helper: appends a directory entry at `path`.
    pub fn appendDir(*_, path: []const u8): !void {
        let hdr = Header.prepare(0, .Directory, _.mode)?;
        _.appendData(&hdr, path, "")?;
    }

    /// Convenience helper: appends a symbolic link or hard link at `path` pointing to `target`.
    pub fn appendLink(*_, header: *Header, path: []const u8, target: []const u8): !void {
        if (_.finished) return error.AlreadyFinished;
        header.setSize(0)?;
        if (target.len <= 100) {
            header.setLinkName(target)?;
        } else {
            const ks: [1][]const u8 = ["linkpath"];
            const vs: [1][]const u8 = [target];
            _.appendPaxExtensions(&ks, &vs)?;
            header.setLinkName(target[0..100])?;
        }
        _.appendData(header, path, "")?;
    }

    /// Convenience helper: appends a symbolic link with default UStar header metadata.
    pub fn appendSymlink(*_, path: []const u8, target: []const u8): !void {
        let hdr = Header.prepare(0, .Symlink, _.mode)?;
        _.appendLink(&hdr, path, target)?;
    }

    /// Finalizes the TAR archive by writing two 512-byte zero blocks (1024 bytes).
    pub fn finish(*_): !void {
        if (_.finished) return;
        _.buffer.appendSlice(_.allocator, &ZERO_BLOCK)?;
        _.buffer.appendSlice(_.allocator, &ZERO_BLOCK)?;
        _.finished = true;
    }

    /// Finishes the archive (if not already finished) and returns the owned TAR byte slice.
    pub fn intoBytes(*_): ![]u8 {
        if (!_.finished) {
            _.finish()?;
        }
        return _.buffer.toOwnedSlice(_.allocator);
    }

    /// Returns a read-only view of the bytes written so far.
    pub fn asBytes(): []const u8 {
        return _.buffer.items;
    }
};
