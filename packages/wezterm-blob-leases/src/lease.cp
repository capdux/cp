// packages/wezterm-blob-leases/src/lease.cp
import { ContentId } from "./content_id.cp";
import { LeaseId } from "./lease_id.cp";
import { BlobLeaseError } from "./error.cp";
import { BlobReader, getStorage } from "./storage.cp";
const std = @import("std");

/// A lease represents a handle to data in the store.
pub struct BlobLease {
    content_id_val: ContentId,
    lease_id_val: LeaseId,
    active: bool,

    static fn makeLease(content_id: ContentId, lease_id: LeaseId): BlobLease {
        return BlobLease { content_id_val: content_id, lease_id_val: lease_id, active: true };
    }

    fn getData(alloc: std.mem.Allocator): ([]u8) ! BlobLeaseError {
        if (!_.active) return error.LeaseExpired;
        const storage = try getStorage();
        return storage.getData(alloc, _.content_id_val, _.lease_id_val);
    }

    fn getReader(alloc: std.mem.Allocator): BlobReader ! BlobLeaseError {
        if (!_.active) return error.LeaseExpired;
        const storage = try getStorage();
        return storage.getReader(alloc, _.content_id_val, _.lease_id_val);
    }

    fn contentId(): ContentId {
        return _.content_id_val;
    }

    fn leaseId(): LeaseId {
        return _.lease_id_val;
    }

    fn eql(other: BlobLease): bool {
        return _.content_id_val.eql(other.content_id_val) && _.lease_id_val.eql(other.lease_id_val);
    }

    fn deinit(*_) {
        if (_.active) {
            _.active = false;
            if (storage := getStorage() catch null) {
                storage.adviseLeaseDropped(_.lease_id_val, _.content_id_val) catch {};
            }
        }
    }
}

pub fn serializeLeaseBytes(alloc: std.mem.Allocator, lease: *const BlobLease): ([]u8) ! BlobLeaseError {
    return lease.getData(alloc);
}

pub fn deserializeLeaseBytes(data: []const u8): BlobLease ! BlobLeaseError {
    const storage = try getStorage();
    const lease_id = LeaseId.init();
    const content_id = ContentId.forBytes(data);
    try storage.store(content_id, data, lease_id);
    return BlobLease.makeLease(content_id, lease_id);
}

pub fn serializeLeaseContentId(lease: *const BlobLease): [32]u8 {
    return lease.contentId().asHashBytes();
}

pub fn deserializeLeaseContentId(hash_bytes: [32]u8): BlobLease ! BlobLeaseError {
    const storage = try getStorage();
    const cid = ContentId.fromHashBytes(hash_bytes);
    const lid = LeaseId.init();
    try storage.leaseByContent(cid, lid);
    return BlobLease.makeLease(cid, lid);
}
