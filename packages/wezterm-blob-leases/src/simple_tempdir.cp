// packages/wezterm-blob-leases/src/simple_tempdir.cp
import { ContentId } from "./content_id.cp";
import { LeaseId } from "./lease_id.cp";
import { BlobLeaseError } from "./error.cp";
import { BlobReader, BlobStorageHandle, BlobStorageVTable } from "./storage.cp";
import { mkdir, exists, remove, rmdir, rename, writeFileSync, readFileSync } from "cap:fs";
import { fillRandom } from "cap:crypto";
const std = @import("std");

fn fillHexRandom(out: []u8) {
    let raw: [16]u8 = undefined;
    const n = @min(out.len, 16);
    fillRandom(raw[0..n]);
    const hex = "0123456789abcdef";
    for (i of 0..n) {
        out[i] = hex[raw[i] & 0x0f];
    }
}

struct RefEntry {
    content_id: ContentId,
    count: usize,
}

/// Simple temporary-directory backed blob storage with atomic writes and refcounting.
pub struct SimpleTempDir {
    alloc: std.mem.Allocator,
    root_path: []u8,
    refs: std.ArrayListUnmanaged(RefEntry),

    static fn init(alloc: std.mem.Allocator): SimpleTempDir ! BlobLeaseError {
        return SimpleTempDir.initIn(alloc, "/tmp");
    }

    static fn initIn(alloc: std.mem.Allocator, base_dir: string): SimpleTempDir ! BlobLeaseError {
        let rand_buf: [16]u8 = undefined;
        fillHexRandom(&rand_buf);
        const root_path = std.fmt.allocPrint(alloc, "{s}/wezterm-blob-lease-{s}", .{base_dir, rand_buf[0..16]}) catch return error.OutOfMemory;
        mkdir(base_dir);
        mkdir(root_path);
        return SimpleTempDir { alloc: alloc, root_path: root_path, refs: std.ArrayListUnmanaged(RefEntry).empty };
    }

    fn rootPath(): string { return _.root_path; }
    fn refCount(content_id: ContentId): usize {
        for (entry of _.refs.items) { if (entry.content_id.eql(content_id)) return entry.count; }
        return 0;
    }
    fn pathForContent(alloc: std.mem.Allocator, content_id: ContentId): ([]u8) ! BlobLeaseError {
        let cid_buf: [80]u8 = undefined;
        return std.fmt.allocPrint(alloc, "{s}/{s}", .{_.root_path, content_id.format(&cid_buf)}) catch return error.OutOfMemory;
    }

    fn addRef(*_, content_id: ContentId): void ! BlobLeaseError {
        for (i of 0.._.refs.items.len) {
            if (_.refs.items[i].content_id.eql(content_id)) {
                _.refs.items[i].count += 1;
                return;
            }
        }
        _.refs.append(_.alloc, RefEntry { content_id: content_id, count: 1 }) catch return error.OutOfMemory;
    }

    fn delRef(*_, content_id: ContentId) {
        for (i of 0.._.refs.items.len) {
            if (_.refs.items[i].content_id.eql(content_id)) {
                if (_.refs.items[i].count == 1) {
                    if (path := _.pathForContent(_.alloc, content_id) catch null) {
                        defer { unsafe { _.alloc.free(path); } }
                        if (exists(path)) remove(path);
                    }
                    _.refs.items[i].count = 0;
                } else if (_.refs.items[i].count > 1) {
                    _.refs.items[i].count -= 1;
                }
                return;
            }
        }
    }

    fn storeBlob(*_, content_id: ContentId, data: []const u8, _lease_id: LeaseId): void ! BlobLeaseError {
        * = _lease_id;
        const dest_path = try _.pathForContent(_.alloc, content_id);
        defer { unsafe { _.alloc.free(dest_path); } }
        let rand_buf: [10]u8 = undefined;
        fillHexRandom(&rand_buf);
        const tmp_path = std.fmt.allocPrint(_.alloc, "{s}/new-{s}", .{_.root_path, rand_buf[0..10]}) catch return error.OutOfMemory;
        defer { unsafe { _.alloc.free(tmp_path); } }
        writeFileSync(tmp_path, data);
        rename(tmp_path, dest_path);
        try _.addRef(content_id);
    }

    fn leaseByContentBlob(*_, content_id: ContentId, _lease_id: LeaseId): void ! BlobLeaseError {
        * = _lease_id;
        const path = try _.pathForContent(_.alloc, content_id);
        defer { unsafe { _.alloc.free(path); } }
        if (exists(path)) {
            try _.addRef(content_id);
            return;
        }
        return error.ContentNotFound;
    }

    fn getDataBlob(alloc: std.mem.Allocator, content_id: ContentId, _lease_id: LeaseId): ([]u8) ! BlobLeaseError {
        * = _lease_id;
        const path = try _.pathForContent(_.alloc, content_id);
        defer { unsafe { _.alloc.free(path); } }
        if (!exists(path)) return error.ContentNotFound;
        const raw = readFileSync(path);
        const copy = unsafe { alloc.alloc(u8, raw.len) } catch return error.OutOfMemory;
        if (raw.len > 0) @memcpy(copy, raw);
        return copy;
    }

    fn getReaderBlob(*_, alloc: std.mem.Allocator, content_id: ContentId, lease_id: LeaseId): BlobReader ! BlobLeaseError {
        const data = try _.getDataBlob(alloc, content_id, lease_id);
        try _.addRef(content_id);
        return BlobReader.init(alloc, data, content_id, lease_id, true);
    }

    fn adviseLeaseDroppedBlob(*_, _lease_id: LeaseId, content_id: ContentId): void ! BlobLeaseError {
        * = _lease_id;
        _.delRef(content_id);
    }
    fn asStorage(*_): BlobStorageHandle {
        return unsafe { BlobStorageHandle { ptr: @ptrCast(_), vtable: &VTABLE } };
    }

    fn deinit(*_) {
        for (entry of _.refs.items) {
            if (path := _.pathForContent(_.alloc, entry.content_id) catch null) {
                defer { unsafe { _.alloc.free(path); } }
                if (exists(path)) remove(path);
            }
        }
        rmdir(_.root_path);
        _.refs.deinit(_.alloc);
        unsafe { _.alloc.free(_.root_path); }
    }
}

fn vStore(ptr: *anyopaque, cid: ContentId, data: []const u8, lid: LeaseId): void ! BlobLeaseError {
    const s: *SimpleTempDir = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.storeBlob(cid, data, lid);
}
fn vLeaseByContent(ptr: *anyopaque, cid: ContentId, lid: LeaseId): void ! BlobLeaseError {
    const s: *SimpleTempDir = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.leaseByContentBlob(cid, lid);
}
fn vGetData(ptr: *anyopaque, alloc: std.mem.Allocator, cid: ContentId, lid: LeaseId): ([]u8) ! BlobLeaseError {
    const s: *SimpleTempDir = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.getDataBlob(alloc, cid, lid);
}
fn vGetReader(ptr: *anyopaque, alloc: std.mem.Allocator, cid: ContentId, lid: LeaseId): BlobReader ! BlobLeaseError {
    const s: *SimpleTempDir = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.getReaderBlob(alloc, cid, lid);
}
fn vAdviseLeaseDropped(ptr: *anyopaque, lid: LeaseId, cid: ContentId): void ! BlobLeaseError {
    const s: *SimpleTempDir = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.adviseLeaseDroppedBlob(lid, cid);
}
fn vNoopPid(_ptr: *anyopaque, _pid: u32): void ! BlobLeaseError {
    * = _ptr;
    * = _pid;
}

const VTABLE = BlobStorageVTable {
    storeFn: &vStore,
    leaseByContentFn: &vLeaseByContent,
    getDataFn: &vGetData,
    getReaderFn: &vGetReader,
    adviseLeaseDroppedFn: &vAdviseLeaseDropped,
    adviseOfPidFn: &vNoopPid,
    advisePidTerminatedFn: &vNoopPid,
};
