// packages/wezterm-blob-leases/src/storage.cp
import { ContentId } from "./content_id.cp";
import { LeaseId } from "./lease_id.cp";
import { BlobLeaseError } from "./error.cp";
const std = @import("std");

pub enum SeekFrom {
    Start: u64,
    End: i64,
    Current: i64,
}

/// Seekable buffered reader over leased blob data.
pub struct BlobReader {
    data: []u8,
    pos: usize,
    alloc: std.mem.Allocator,
    content_id: ContentId,
    lease_id: LeaseId,
    notify_on_drop: bool,

    static fn init(alloc: std.mem.Allocator, data: []u8, content_id: ContentId, lease_id: LeaseId, notify_on_drop: bool): BlobReader {
        return BlobReader { data: data, pos: 0, alloc: alloc, content_id: content_id, lease_id: lease_id, notify_on_drop: notify_on_drop };
    }

    fn fillBuf(*_): []const u8 {
        if (_.pos >= _.data.len) return "";
        return _.data[_.pos..];
    }

    fn consume(*_, amount: usize) {
        _.pos = @min(_.pos + amount, _.data.len);
    }

    fn read(*_, buf: []u8): usize {
        const avail = _.fillBuf();
        const n = @min(avail.len, buf.len);
        if (n > 0) {
            @memcpy(buf[0..n], avail[0..n]);
            _.pos += n;
        }
        return n;
    }

    fn seek(*_, whence: SeekFrom): u64 ! BlobLeaseError {
        let next_pos: i64 = 0;
        switch (whence) {
            SeekFrom.Start => |off| { next_pos = @intCast(off); },
            SeekFrom.End => |off| { next_pos = @as(i64, @intCast(_.data.len)) + off; },
            SeekFrom.Current => |off| { next_pos = @as(i64, @intCast(_.pos)) + off; },
        }
        if (next_pos < 0) return error.IoError;
        _.pos = @intCast(next_pos);
        return @intCast(_.pos);
    }

    fn deinit(*_) {
        unsafe { _.alloc.free(_.data); }
        _.data = _.data[0..0];
        if (_.notify_on_drop) {
            if (storage := getStorage() catch null) {
                storage.adviseLeaseDropped(_.lease_id, _.content_id) catch {};
            }
        }
    }
}

pub struct BlobStorageVTable {
    storeFn: *const fn (*anyopaque, ContentId, []const u8, LeaseId): void ! BlobLeaseError,
    leaseByContentFn: *const fn (*anyopaque, ContentId, LeaseId): void ! BlobLeaseError,
    getDataFn: *const fn (*anyopaque, std.mem.Allocator, ContentId, LeaseId): ([]u8) ! BlobLeaseError,
    getReaderFn: *const fn (*anyopaque, std.mem.Allocator, ContentId, LeaseId): BlobReader ! BlobLeaseError,
    adviseLeaseDroppedFn: *const fn (*anyopaque, LeaseId, ContentId): void ! BlobLeaseError,
    adviseOfPidFn: *const fn (*anyopaque, u32): void ! BlobLeaseError,
    advisePidTerminatedFn: *const fn (*anyopaque, u32): void ! BlobLeaseError,
}

pub struct BlobStorageHandle {
    ptr: *anyopaque,
    vtable: *const BlobStorageVTable,

    fn store(content_id: ContentId, data: []const u8, lease_id: LeaseId): void ! BlobLeaseError {
        return _.vtable.storeFn(_.ptr, content_id, data, lease_id);
    }
    fn leaseByContent(content_id: ContentId, lease_id: LeaseId): void ! BlobLeaseError {
        return _.vtable.leaseByContentFn(_.ptr, content_id, lease_id);
    }
    fn getData(alloc: std.mem.Allocator, content_id: ContentId, lease_id: LeaseId): ([]u8) ! BlobLeaseError {
        return _.vtable.getDataFn(_.ptr, alloc, content_id, lease_id);
    }
    fn getReader(alloc: std.mem.Allocator, content_id: ContentId, lease_id: LeaseId): BlobReader ! BlobLeaseError {
        return _.vtable.getReaderFn(_.ptr, alloc, content_id, lease_id);
    }
    fn adviseLeaseDropped(lease_id: LeaseId, content_id: ContentId): void ! BlobLeaseError {
        return _.vtable.adviseLeaseDroppedFn(_.ptr, lease_id, content_id);
    }
    fn adviseOfPid(pid_val: u32): void ! BlobLeaseError {
        return _.vtable.adviseOfPidFn(_.ptr, pid_val);
    }
    fn advisePidTerminated(pid_val: u32): void ! BlobLeaseError {
        return _.vtable.advisePidTerminatedFn(_.ptr, pid_val);
    }
}

let g_storage: BlobStorageHandle? = null;

pub fn registerStorage(storage: BlobStorageHandle): void ! BlobLeaseError {
    g_storage = storage;
}

pub fn getStorage(): BlobStorageHandle ! BlobLeaseError {
    if (s := g_storage) return s;
    return error.StorageNotInit;
}

pub fn clearStorage() {
    g_storage = null;
}
