// cap/test/testPkgWeztermBlobLeases.cp — Tests for wezterm-blob-leases package
import {
    ContentId,
    LeaseId,
    BlobLease,
    BlobManager,
    SimpleTempDir,
    SeekFrom,
    ErrorDetail,
    registerStorage,
    getStorage,
    clearStorage,
    serializeLeaseBytes,
    deserializeLeaseBytes,
    serializeLeaseContentId,
    deserializeLeaseContentId,
} from "wezterm-blob-leases";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. StorageNotInit before registration
    clearStorage();
    const uninit_res = getStorage();
    assertTrue(std.meta.isError(uninit_res));

    // 2. ContentId deterministic SHA-256 & formatting
    const cid1 = ContentId.forBytes("hello wezterm");
    const cid2 = ContentId.forBytes("hello wezterm");
    const cid3 = ContentId.forBytes("different");
    assertTrue(cid1.eql(cid2));
    assertTrue(!cid1.eql(cid3));
    let cid_buf: [80]u8 = undefined;
    const cid_str = cid1.format(&cid_buf);
    assertTrue(std.mem.startsWith(u8, cid_str, "sha256-"));

    // 3. LeaseId uniqueness & formatting
    const lid1 = LeaseId.init();
    const lid2 = LeaseId.init();
    assertTrue(lid1.pid() > 0);
    assertTrue(!lid1.eql(lid2));
    let lid_buf: [80]u8 = undefined;
    const lid_str = lid1.format(&lid_buf);
    assertTrue(std.mem.startsWith(u8, lid_str, "lease:pid="));

    // 4. ErrorDetail formatting
    let err_buf: [128]u8 = undefined;
    const ed = ErrorDetail.contentNotFound(cid1);
    const ed_str = ed.format(&err_buf);
    assertTrue(std.mem.indexOf(u8, ed_str, "sha256-") != null);

    // 5. SimpleTempDir + BlobManager store / dedup / getByContentId / refcount
    let store = try SimpleTempDir.init(alloc);
    defer {
        clearStorage();
        store.deinit();
    }
    try registerStorage(store.asStorage());

    const payload = "blob lease payload data 1234567890";
    let lease1 = try BlobManager.store(payload);
    assertTrue(lease1.contentId().eql(ContentId.forBytes(payload)));
    assertTrue(store.refCount(lease1.contentId()) == 1);

    // Deduplicated store increments refCount
    let lease2 = try BlobManager.getByContentId(lease1.contentId());
    assertTrue(store.refCount(lease1.contentId()) == 2);

    // Read data via getData
    const data1 = try lease1.getData(alloc);
    defer alloc.free(data1);
    assertTrue(std.mem.eql(u8, data1, payload));

    // Stream & seek via BlobReader
    {
        let reader = try lease1.getReader(alloc);
        assertTrue(store.refCount(lease1.contentId()) == 3);
        let chunk: [4]u8 = undefined;
        const n1 = reader.read(&chunk);
        assertTrue(n1 == 4);
        assertTrue(std.mem.eql(u8, &chunk, "blob"));
        const pos = try reader.seek(SeekFrom { Start: 5 });
        assertTrue(pos == 5);
        let chunk2: [5]u8 = undefined;
        const n2 = reader.read(&chunk2);
        assertTrue(n2 == 5);
        assertTrue(std.mem.eql(u8, &chunk2, "lease"));
        reader.deinit();
        assertTrue(store.refCount(lease1.contentId()) == 2);
    }

    // Serialize/deserialize helpers
    {
        const raw = try serializeLeaseBytes(alloc, &lease1);
        defer alloc.free(raw);
        assertTrue(std.mem.eql(u8, raw, payload));
        let lease3 = try deserializeLeaseBytes(raw);
        assertTrue(store.refCount(lease1.contentId()) == 3);
        lease3.deinit();
        assertTrue(store.refCount(lease1.contentId()) == 2);

        const h = serializeLeaseContentId(&lease1);
        let lease4 = try deserializeLeaseContentId(h);
        assertTrue(store.refCount(lease1.contentId()) == 3);
        lease4.deinit();
        assertTrue(store.refCount(lease1.contentId()) == 2);
    }

    // Dropping leases drops refcount to 0 and evicts file
    lease1.deinit();
    assertTrue(store.refCount(lease2.contentId()) == 1);
    lease2.deinit();
    assertTrue(store.refCount(lease2.contentId()) == 0);

    // After eviction, getByContentId returns ContentNotFound
    const missing = BlobManager.getByContentId(lease2.contentId());
    assertTrue(std.meta.isError(missing));

    std.debug.print("PASS testPkgWeztermBlobLeases\n", .{});
}
