// Extended POSIX ustar tar path normalization, directory/symlink entries, and checksum validation (src/core/copy.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { TAR_BLOCK_SIZE, TarEntry } from "./copy.cp";

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub enum TarEntryKind: u8 {
    RegularFile = '0',
    Symlink = '2',
    Directory = '5',

    pub static fn fromTypeFlag(b: u8): TarEntryKind {
        return switch (b) {
            '2' => .Symlink,
            '5' => .Directory,
            else => .RegularFile,
        };
    }
}

/// Extended tar member metadata including entry kind and symlink target.
pub struct ExtendedTarMember {
    path: []u8 = [],
    kind: TarEntryKind = .RegularFile,
    mode: u32 = 0o644,
    link_target: []u8 = [],
    content: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) { freeBytes(alloc, _.path); _.path = []; }
        if (_.link_target.len > 0) { freeBytes(alloc, _.link_target); _.link_target = []; }
        if (_.content.len > 0) { freeBytes(alloc, _.content); _.content = []; }
    }
}

/// Normalize a container target path, rejecting path traversal segments (`..`)
/// and stripping leading/redundant slashes for safe tar archive embedding.
pub fn sanitizeContainerPath(alloc: std.mem.Allocator, raw_path: []const u8): ([]u8)! {
    if (raw_path.len == 0) return TcErr.CopyFailed;
    let parts = ManagedVec<[]const u8>.init(alloc);
    defer parts.deinit();

    let pos: usize = 0;
    while (pos < raw_path.len) {
        while (pos < raw_path.len && raw_path[pos] == '/') : (pos += 1) {}
        if (pos >= raw_path.len) break;
        const start = pos;
        while (pos < raw_path.len && raw_path[pos] != '/') : (pos += 1) {}
        const seg = raw_path[start..pos];
        if (strEq(seg, ".")) continue;
        if (strEq(seg, "..")) return TcErr.CopyFailed;
        parts.push(seg)?;
    }
    if (parts.items.len == 0) return TcErr.CopyFailed;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    for (i of 0..parts.items.len) {
        if (i > 0) out.appendByte('/')?;
        out.appendSlice(parts.items[i])?;
    }
    return out.toOwnedSlice();
}

/// Validate a 512-byte POSIX ustar tar header block checksum.
pub fn verifyTarHeaderChecksum(hdr: []const u8): bool {
    if (hdr.len < TAR_BLOCK_SIZE) return false;
    let stored: u64 = 0;
    for (i of 148..156) {
        const c = hdr[i];
        if (c >= '0' && c <= '7') {
            stored = (stored << 3) | @as(u64, c - '0');
        }
    }
    let computed: u64 = 0;
    for (i of 0..TAR_BLOCK_SIZE) {
        const b: u8 = if (i >= 148 && i < 156) ' ' else hdr[i];
        computed += @as(u64, b);
    }
    return stored == computed;
}

/// Extended tar writer supporting regular files, directories, symlinks, and
/// ustar prefix splitting for paths up to 255 bytes.
pub struct ExtendedTarArchive {
    buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    member_count: usize = 0,

    pub static fn init(): ExtendedTarArchive {
        return ExtendedTarArchive{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    pub fn addDirectory(*_, alloc: std.mem.Allocator, raw_path: []const u8, mode: u32): !void {
        const clean = sanitizeContainerPath(alloc, raw_path)?;
        defer freeBytes(alloc, clean);
        _.writeHeader(alloc, clean, .Directory, mode, 0, "")?;
        _.member_count += 1;
    }

    pub fn addSymlink(*_, alloc: std.mem.Allocator, raw_path: []const u8, target: []const u8): !void {
        const clean = sanitizeContainerPath(alloc, raw_path)?;
        defer freeBytes(alloc, clean);
        if (target.len == 0 || target.len > 100) return TcErr.CopyFailed;
        _.writeHeader(alloc, clean, .Symlink, 0o777, 0, target)?;
        _.member_count += 1;
    }

    pub fn addRegularFile(*_, alloc: std.mem.Allocator, raw_path: []const u8, content: []const u8, mode: u32): !void {
        const clean = sanitizeContainerPath(alloc, raw_path)?;
        defer freeBytes(alloc, clean);
        _.writeHeader(alloc, clean, .RegularFile, mode, content.len, "")?;
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        _.buf.appendSlice(content)?;
        const rem = content.len % TAR_BLOCK_SIZE;
        if (rem != 0) {
            const zeros: [TAR_BLOCK_SIZE]u8 = std.mem.zeroes([TAR_BLOCK_SIZE]u8);
            _.buf.appendSlice(zeros[0 .. TAR_BLOCK_SIZE - rem])?;
        }
        _.member_count += 1;
    }

    fn writeHeader(*_, alloc: std.mem.Allocator, path: []const u8, kind: TarEntryKind, mode: u32, size: usize, link_target: []const u8): !void {
        let hdr: [TAR_BLOCK_SIZE]u8 = std.mem.zeroes([TAR_BLOCK_SIZE]u8);

        // Split into ustar prefix (up to 155 bytes) + name (up to 100 bytes) if needed
        if (path.len <= 100) {
            for (i of 0..path.len) hdr[i] = path[i];
        } else if (path.len <= 255) {
            const split_idx = std.mem.lastIndexOfScalar(u8, path[0..155], '/') orelse return TcErr.CopyFailed;
            const prefix = path[0..split_idx];
            const name = path[split_idx + 1 ..];
            if (name.len > 100) return TcErr.CopyFailed;
            for (i of 0..name.len) hdr[i] = name[i];
            for (i of 0..prefix.len) hdr[345 + i] = prefix[i];
        } else {
            return TcErr.CopyFailed;
        }

        writeOctalField(hdr[100..108], mode);
        writeOctalField(hdr[108..116], 0);
        writeOctalField(hdr[116..124], 0);
        writeOctalField(hdr[124..136], size);
        writeOctalField(hdr[136..148], 0);
        for (i of 148..156) hdr[i] = ' ';
        hdr[156] = @intFromEnum(kind);
        for (i of 0..link_target.len) hdr[157 + i] = link_target[i];
        const magic = "ustar";
        for (i of 0..5) hdr[257 + i] = magic[i];
        hdr[263] = '0';
        hdr[264] = '0';

        let sum: u64 = 0;
        for (b of hdr) sum += @as(u64, b);
        writeOctalField(hdr[148..155], sum);
        hdr[155] = ' ';
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        _.buf.appendSlice(&hdr)?;
    }

    pub fn finish(*_, alloc: std.mem.Allocator): ([]u8)! {
        const zeros: [TAR_BLOCK_SIZE]u8 = std.mem.zeroes([TAR_BLOCK_SIZE]u8);
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        _.buf.appendSlice(&zeros)?;
        _.buf.appendSlice(&zeros)?;
        return _.buf.toOwnedSlice();
    }
}

fn writeOctalField(dst: []u8, value: u64) {
    if (dst.len == 0) return;
    let v = value;
    dst[dst.len - 1] = 0;
    let idx = dst.len - 1;
    while (idx > 0) {
        idx -= 1;
        dst[idx] = @intCast('0' + (v & 7));
        v >>= 3;
    }
}
