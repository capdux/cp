// Copy files/data to and from containers using POSIX ustar tar archives (src/core/copy.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub const TAR_BLOCK_SIZE: usize = 512;

/// Source of data to be copied into a container.
pub enum CopyDataSourceKind: u8 {
    File,
    Data,
}

pub struct CopyDataSource {
    kind: CopyDataSourceKind = .Data,
    file_path: []u8 = [],
    bytes: []u8 = [],

    pub static fn fromFile(alloc: std.mem.Allocator, path: []const u8): CopyDataSource! {
        return CopyDataSource{ kind: .File, file_path: dupeBytes(alloc, path)? };
    }

    pub static fn fromData(alloc: std.mem.Allocator, data: []const u8): CopyDataSource! {
        return CopyDataSource{ kind: .Data, bytes: dupeBytes(alloc, data)? };
    }

    pub fn clone(alloc: std.mem.Allocator): CopyDataSource! {
        return CopyDataSource{
            kind: _.kind,
            file_path: if (_.file_path.len > 0) dupeBytes(alloc, _.file_path)? else [],
            bytes: if (_.bytes.len > 0) dupeBytes(alloc, _.bytes)? else [],
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.file_path.len > 0) { freeBytes(alloc, _.file_path); _.file_path = []; }
        if (_.bytes.len > 0) { freeBytes(alloc, _.bytes); _.bytes = []; }
    }
}

/// Target file path and POSIX permission mode inside the container.
pub struct CopyTargetOptions {
    target_path: []u8 = [],
    mode: u32 = 0o644,

    pub static fn init(alloc: std.mem.Allocator, target_path: []const u8): CopyTargetOptions! {
        return CopyTargetOptions{
            target_path: dupeBytes(alloc, target_path)?,
            mode: 0o644,
        };
    }

    pub fn withMode(*_, mode: u32): *CopyTargetOptions {
        _.mode = mode;
        return _;
    }

    pub fn clone(alloc: std.mem.Allocator): CopyTargetOptions! {
        return CopyTargetOptions{
            target_path: dupeBytes(alloc, _.target_path)?,
            mode: _.mode,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target_path.len > 0) { freeBytes(alloc, _.target_path); _.target_path = []; }
    }
}

/// Single file/data copy specification attached to a `ContainerRequest`.
pub struct CopyToContainer {
    source: CopyDataSource = CopyDataSource{},
    target: CopyTargetOptions = CopyTargetOptions{},

    pub static fn fromData(alloc: std.mem.Allocator, data: []const u8, target_path: []const u8): CopyToContainer! {
        let src = CopyDataSource.fromData(alloc, data)?;
        errdefer src.deinit(alloc);
        return CopyToContainer{
            source: src,
            target: CopyTargetOptions.init(alloc, target_path)?,
        };
    }

    pub static fn fromFile(alloc: std.mem.Allocator, file_path: []const u8, target_path: []const u8): CopyToContainer! {
        let src = CopyDataSource.fromFile(alloc, file_path)?;
        errdefer src.deinit(alloc);
        return CopyToContainer{
            source: src,
            target: CopyTargetOptions.init(alloc, target_path)?,
        };
    }

    pub fn withMode(*_, mode: u32): *CopyToContainer {
        _.target.mode = mode;
        return _;
    }

    pub fn clone(alloc: std.mem.Allocator): CopyToContainer! {
        let src = _.source.clone(alloc)?;
        errdefer src.deinit(alloc);
        return CopyToContainer{
            source: src,
            target: _.target.clone(alloc)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.source.deinit(alloc);
        _.target.deinit(alloc);
    }
}

/// Collection of `CopyToContainer` items that can be tar-archived in one shot.
pub struct CopyToContainerCollection {
    items_list: ManagedVec<CopyToContainer> = ManagedVec<CopyToContainer>.init(std.heap.page_allocator),

    pub static fn init(): CopyToContainerCollection {
        return CopyToContainerCollection{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*item of _.items_list.items) item.deinit(alloc);
        _.items_list.deinit();
    }

    pub fn add(*_, alloc: std.mem.Allocator, item: CopyToContainer): !void {
        if (_.items_list.buf.len == 0) _.items_list.alloc = alloc;
        _.items_list.push(item)?;
    }

    pub fn len(): usize {
        return _.items_list.items.len;
    }

    /// Pack all in-memory data items into a single POSIX ustar tar archive.
    pub fn buildTar(alloc: std.mem.Allocator): ([]u8)! {
        let builder = TarArchiveBuilder.init();
        defer builder.deinit(alloc);
        for (item of _.items_list.items) {
            if (item.source.kind == .Data) {
                builder.addFile(alloc, item.target.target_path, item.source.bytes, item.target.mode)?;
            }
        }
        return builder.finish(alloc);
    }
}

/// Decoded file entry extracted from a POSIX ustar tar archive.
pub struct TarEntry {
    path: []u8 = [],
    mode: u32 = 0o644,
    content: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) { freeBytes(alloc, _.path); _.path = []; }
        if (_.content.len > 0) { freeBytes(alloc, _.content); _.content = []; }
    }
}

/// Pure-CP POSIX ustar tar archive builder & reader used for `docker cp` and
/// Docker build contexts.
pub struct TarArchiveBuilder {
    buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    file_count: usize = 0,

    pub static fn init(): TarArchiveBuilder {
        return TarArchiveBuilder{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    pub fn fileCount(): usize {
        return _.file_count;
    }

    /// Append a regular file entry with POSIX ustar 512-byte header and checksum.
    pub fn addFile(*_, alloc: std.mem.Allocator, raw_path: []const u8, content: []const u8, mode: u32): !void {
        // Strip leading '/' for relative tar member path
        let path = raw_path;
        while (path.len > 0 && path[0] == '/') path = path[1..];
        if (path.len == 0 || path.len > 100) return TcErr.CopyFailed;

        let hdr: [TAR_BLOCK_SIZE]u8 = std.mem.zeroes([TAR_BLOCK_SIZE]u8);
        for (i of 0..path.len) hdr[i] = path[i];
        writeOctal(hdr[100..108], mode);
        writeOctal(hdr[108..116], 0);
        writeOctal(hdr[116..124], 0);
        writeOctal(hdr[124..136], content.len);
        writeOctal(hdr[136..148], 0);
        // Checksum field filled with spaces during checksum computation
        for (i of 148..156) hdr[i] = ' ';
        hdr[156] = '0'; // regular file
        const magic = "ustar";
        for (i of 0..5) hdr[257 + i] = magic[i];
        hdr[263] = '0';
        hdr[264] = '0';

        let sum: u64 = 0;
        for (b of hdr) sum += @as(u64, b);
        writeOctal(hdr[148..155], sum);
        hdr[155] = ' ';

        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        _.buf.appendSlice(&hdr)?;
        _.buf.appendSlice(content)?;
        const rem = content.len % TAR_BLOCK_SIZE;
        if (rem != 0) {
            const pad_len = TAR_BLOCK_SIZE - rem;
            const zeros: [TAR_BLOCK_SIZE]u8 = std.mem.zeroes([TAR_BLOCK_SIZE]u8);
            _.buf.appendSlice(zeros[0..pad_len])?;
        }
        _.file_count += 1;
    }

    /// Append the two 512-byte zero terminator blocks and return owned tar bytes.
    pub fn finish(*_, alloc: std.mem.Allocator): ([]u8)! {
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        const zeros: [TAR_BLOCK_SIZE]u8 = std.mem.zeroes([TAR_BLOCK_SIZE]u8);
        _.buf.appendSlice(&zeros)?;
        _.buf.appendSlice(&zeros)?;
        return _.buf.toOwnedSlice();
    }

    /// Parse a POSIX ustar tar archive back into `TarEntry` records.
    pub static fn extractAll(alloc: std.mem.Allocator, tar_bytes: []const u8): ManagedVec<TarEntry>! {
        let entries = ManagedVec<TarEntry>.init(alloc);
        errdefer {
            for (*e of entries.items) e.deinit(alloc);
            entries.deinit();
        }
        let pos: usize = 0;
        while (pos + TAR_BLOCK_SIZE <= tar_bytes.len) {
            const hdr = tar_bytes[pos .. pos + TAR_BLOCK_SIZE];
            if (isAllZero(hdr)) break;
            pos += TAR_BLOCK_SIZE;

            let name_len: usize = 0;
            while (name_len < 100 && hdr[name_len] != 0) : (name_len += 1) {}
            const mode: u32 = @truncate(parseOctal(hdr[100..108]));
            const size: usize = @intCast(parseOctal(hdr[124..136]));
            if (pos + size > tar_bytes.len) return TcErr.CopyFailed;

            const path_dup = dupeBytes(alloc, hdr[0..name_len])?;
            errdefer freeBytes(alloc, path_dup);
            const data_dup = dupeBytes(alloc, tar_bytes[pos .. pos + size])?;
            entries.push(TarEntry{
                path: path_dup,
                mode: mode,
                content: data_dup,
            })?;

            const padded = ((size + TAR_BLOCK_SIZE - 1) / TAR_BLOCK_SIZE) * TAR_BLOCK_SIZE;
            pos += padded;
        }
        return entries;
    }
}

fn writeOctal(dst: []u8, value: u64) {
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

fn parseOctal(src: []const u8): u64 {
    let acc: u64 = 0;
    for (c of src) {
        if (c == 0 || c == ' ') {
            if (acc > 0) break;
            continue;
        }
        if (c >= '0' && c <= '7') {
            acc = (acc << 3) | @as(u64, c - '0');
        }
    }
    return acc;
}

fn isAllZero(block: []const u8): bool {
    for (b of block) {
        if (b != 0) return false;
    }
    return true;
}
