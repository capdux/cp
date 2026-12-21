// High-level capability I/O utilities: BufferedCapReader, BufferedCapWriter, CopyOptions/CopyStats,
// AtomicFileWriter, GlobMatcher, and DirTreeSnapshot (mirrors copy_impl, dir_utils, file_path).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { CapIoError } from "./errors.cp";
import { FileType, FollowSymlinks, Metadata, OpenOptions, Permissions } from "./fs_types.cp";
import {
    CapDirHandle,
    CapFileHandle,
    copyBeneath,
    openBeneath,
    readDirBeneath,
    removeFileBeneath,
    renameBeneath,
    setPermissionsBeneath,
    statBeneath,
} from "./posix_backend.cp";

/// Buffered reader wrapping a `CapFileHandle`.
pub struct BufferedCapReader {
    allocator: std.mem.Allocator;
    file: CapFileHandle;
    buf: []u8;
    pos: usize;
    filled: usize;
    eof: bool;

    pub static fn init(allocator: std.mem.Allocator, file: CapFileHandle, capacity: usize): BufferedCapReader! {
        const cap = if (capacity == 0) 8192 else capacity;
        const buf = try unsafe { allocator.alloc(u8, cap) };
        return .{
            .allocator = allocator,
            .file = file,
            .buf = buf,
            .pos = 0,
            .filled = 0,
            .eof = false,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buf); }
        _.file.close();
    }

    pub fn fillBuf(*_): ([]const u8)! {
        if (_.pos >= _.filled && !_.eof) {
            _.pos = 0;
            _.filled = try _.file.read(_.buf);
            if (_.filled == 0) {
                _.eof = true;
            }
        }
        return _.buf[_.pos.._.filled];
    }

    pub fn consume(*_, amt: usize) {
        _.pos = @min(_.pos + amt, _.filled);
    }

    pub fn readByte(*_): u8?! {
        const avail = try _.fillBuf();
        if (avail.len == 0) {
            return null;
        }
        const b = avail[0];
        _.consume(1);
        return b;
    }

    /// Read until `'\n'` (stripping optional `'\r'`) or EOF; returns null at clean EOF.
    pub fn readLineAlloc(*_, allocator: std.mem.Allocator, max_line: usize): ([]u8)?! {
        let out = OwnedBytes.init(allocator);

        let saw_any = false;
        while (true) {
            const avail = try _.fillBuf();
            if (avail.len == 0) {
                if (!saw_any) {
                    out.deinit();
                    return null;
                }
                const slice = try out.toOwnedSlice();
                return slice;
            }
            saw_any = true;
            if (nl := std.mem.indexOfScalar(u8, avail, '\n')) {
                if (out.items.len + nl > max_line) {
                    return CapIoError.InvalidData;
                }
                try out.appendSlice(avail[0..nl]);
                _.consume(nl + 1);
                if (out.items.len > 0 && out.items[out.items.len - 1] == '\r') {
                    out.items.len -= 1;
                }
                const slice = try out.toOwnedSlice();
                return slice;
            }
            if (out.items.len + avail.len > max_line) {
                return CapIoError.InvalidData;
            }
            try out.appendSlice(avail);
            _.consume(avail.len);
        }
    }
}

/// Buffered writer wrapping a `CapFileHandle`.
pub struct BufferedCapWriter {
    allocator: std.mem.Allocator;
    file: CapFileHandle;
    buf: []u8;
    len: usize;

    pub static fn init(allocator: std.mem.Allocator, file: CapFileHandle, capacity: usize): BufferedCapWriter! {
        const cap = if (capacity == 0) 8192 else capacity;
        const buf = try unsafe { allocator.alloc(u8, cap) };
        return .{
            .allocator = allocator,
            .file = file,
            .buf = buf,
            .len = 0,
        };
    }

    pub fn deinit(*_) {
        _.flush() catch {};
        unsafe { _.allocator.free(_.buf); }
        _.file.close();
    }

    pub fn writeAll(*_, data: []const u8): void! {
        if (_.len + data.len <= _.buf.len) {
            @memcpy(_.buf[_.len.._.len + data.len], data);
            _.len += data.len;
            return;
        }
        try _.flush();
        if (data.len >= _.buf.len) {
            try _.file.writeAll(data);
        } else {
            @memcpy(_.buf[0..data.len], data);
            _.len = data.len;
        }
    }

    pub fn writeLine(*_, line: []const u8): void! {
        try _.writeAll(line);
        try _.writeAll("\n");
    }

    pub fn flush(*_): void! {
        if (_.len > 0) {
            try _.file.writeAll(_.buf[0.._.len]);
            _.len = 0;
        }
    }

    pub fn bufferedLen(): usize {
        return _.len;
    }
}

/// Options controlling capability-confined file copy (`copyWithOptions`).
pub struct CopyOptions {
    overwrite: bool = true;
    preserve_permissions: bool = true;
    chunk_size: usize = 16384;
    max_bytes: u64 = 0; // 0 = unlimited

    pub static fn defaultOptions(): CopyOptions {
        return .{};
    }

    pub static fn noOverwrite(): CopyOptions {
        return .{ .overwrite = false };
    }
}

/// Result metrics returned by `copyWithOptions`.
pub struct CopyStats {
    bytes_copied: u64 = 0;
    chunks: u64 = 0;
    preserved_mode: u32? = null;
}

/// Copy a file between capability directories with overwrite, permission preservation, and size cap controls.
pub fn copyWithOptions(
    allocator: std.mem.Allocator,
    src_dir: CapDirHandle,
    src_path: []const u8,
    dst_dir: CapDirHandle,
    dst_path: []const u8,
    opts: CopyOptions,
): CopyStats! {
    let src_file = try openBeneath(allocator, src_dir, src_path, OpenOptions.readOnly());
    defer src_file.close();

    const src_meta = try src_file.metadata();
    if (opts.max_bytes > 0 && src_meta.size() > opts.max_bytes) {
        return CapIoError.InvalidData;
    }

    let dst_opts = OpenOptions.init();
    if (opts.overwrite) {
        * = dst_opts.setWrite(true).setCreate(true).setTruncate(true);
    } else {
        * = dst_opts.setWrite(true).setCreateNew(true);
    }

    let dst_file = try openBeneath(allocator, dst_dir, dst_path, dst_opts);
    defer dst_file.close();

    const buf_size = if (opts.chunk_size == 0) 8192 else opts.chunk_size;
    let buf = try unsafe { allocator.alloc(u8, buf_size) };
    defer { unsafe { allocator.free(buf); } }

    let stats: CopyStats = .{};
    while (true) {
        const n = try src_file.read(buf);
        if (n == 0) break;
        if (opts.max_bytes > 0 && stats.bytes_copied + @as(u64, n) > opts.max_bytes) {
            return CapIoError.InvalidData;
        }
        try dst_file.writeAll(buf[0..n]);
        stats.bytes_copied += @as(u64, n);
        stats.chunks += 1;
    }

    if (opts.preserve_permissions) {
        try dst_file.setPermissions(src_meta.perms());
        stats.preserved_mode = src_meta.perms().unixMode();
    }

    return stats;
}

/// Atomic file writer that writes to a sibling temporary file inside the same capability directory
/// and renames it into place on `commit()`.
pub struct AtomicFileWriter {
    allocator: std.mem.Allocator;
    dir: CapDirHandle;
    target_path: []u8;
    temp_path: []u8;
    file: CapFileHandle?;
    committed: bool;

    pub static fn begin(
        allocator: std.mem.Allocator,
        dir: CapDirHandle,
        target_path: []const u8,
        suffix: []const u8,
    ): AtomicFileWriter! {
        const target_dup = try unsafe { allocator.dupe(u8, target_path) };
        errdefer { unsafe { allocator.free(target_dup); } }

        const tmp = try std.fmt.allocPrint(allocator, "{s}.{s}.tmp", .{ target_path, suffix });
        errdefer { unsafe { allocator.free(tmp); } }

        let opts = OpenOptions.init();
        * = opts.setWrite(true).setCreate(true).setTruncate(true);
        const f = try openBeneath(allocator, dir, tmp, opts);

        return .{
            .allocator = allocator,
            .dir = dir,
            .target_path = target_dup,
            .temp_path = tmp,
            .file = f,
            .committed = false,
        };
    }

    pub fn writeAll(*_, data: []const u8): void! {
        if (f_val := _.file) {
            let f = f_val;
            try f.writeAll(data);
        } else {
            return CapIoError.InvalidInput;
        }
    }

    pub fn commit(*_): void! {
        if (f_val := _.file) {
            let f = f_val;
            try f.syncAll();
            f.close();
            _.file = null;
        }
        try renameBeneath(_.allocator, _.dir, _.temp_path, _.dir, _.target_path);
        _.committed = true;
    }

    pub fn abort(*_) {
        if (f_val := _.file) {
            let f = f_val;
            f.close();
            _.file = null;
        }
        if (!_.committed) {
            removeFileBeneath(_.allocator, _.dir, _.temp_path) catch {};
        }
    }

    pub fn deinit(*_) {
        if (!_.committed) {
            _.abort();
        }
        unsafe { _.allocator.free(_.target_path); }
        unsafe { _.allocator.free(_.temp_path); }
    }
}

/// Simple wildcard matcher (`*` and `?`) for filtering capability directory entries.
pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    let p: usize = 0;
    let t: usize = 0;
    let star_p: usize? = null;
    let star_t: usize = 0;

    while (t < text.len) {
        if (p < pattern.len && (pattern[p] == '?' || pattern[p] == text[t])) {
            p += 1;
            t += 1;
        } else if (p < pattern.len && pattern[p] == '*') {
            star_p = p;
            star_t = t;
            p += 1;
        } else if (sp := star_p) {
            p = sp + 1;
            star_t += 1;
            t = star_t;
        } else {
            return false;
        }
    }

    while (p < pattern.len && pattern[p] == '*') {
        p += 1;
    }
    return p == pattern.len;
}

/// Filter entries of a capability directory matching a glob pattern (e.g. `"*.txt"`).
pub fn listMatchingEntries(
    allocator: std.mem.Allocator,
    dir: CapDirHandle,
    rel_path: []const u8,
    pattern: []const u8,
): std.ArrayListUnmanaged([]u8)! {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) {
            unsafe { allocator.free(out.items[i]); }
            i += 1;
        }
        out.deinit(allocator);
    }

    let rd = try readDirBeneath(allocator, dir, rel_path);
    defer rd.deinit();

    while (ent := rd.next()) {
        if (globMatch(pattern, ent.fileName())) {
            const dup = try unsafe { allocator.dupe(u8, ent.fileName()) };
            try out.append(allocator, dup);
        }
    }
    return out;
}
