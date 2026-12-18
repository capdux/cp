// Source: cp/cap/test/testImageParkableDeep.cp
// Deep verification test suite for cap:image ParkableImage & ParkableImageManager:
//   1. Pure-CP LZ4 block lossless round-trip (empty, small, repetitive/RLE, 64KB, random, malformed)
//   2. Lifecycle state machine (Unparked / Parked / OnDisk) & reference-counted lock/unlock protection
//   3. Snapshot lease & segmented/boundary readRange + minimum size boundary
//   4. Global memory budget & LRU eviction (recency refresh, locked-image skip)
//   5. Disk pool spill/reload (memory pool capacity/retry, zero-rewrite disk backup, real filesystem pool)
//   6. Deadline scheduler (parkingDelayMs, readerReleaseDelayMs, nextParkingDeadlineMs, parkImages vs forceParkImages)
//   7. Multi-image interleaved workload & fine-grained ParkableImageStats telemetry

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import {
    ParkableImageError,
    ParkableImageState,
    ParkableImageStorageState,
    ParkOutcome,
    ParkMode,
    lz4CompressBlock,
    lz4DecompressBlock,
    ParkableDiskPool,
    ParkableImagePolicy,
    ParkableImage,
    ParkableImageManager,
} from "cap:image";

fn fillGradientRgba(buf: []u8, seed: u8) {
    let i: usize = 0;
    while (i < buf.len) {
        const block = (i / 64) & 0xFF;
        const lane = i & 3;
        if (lane == 0) {
            buf[i] = @as(u8, @intCast((block + @as(usize, seed)) & 0xFF));
        } else if (lane == 1) {
            buf[i] = @as(u8, @intCast((block * 3 + @as(usize, seed)) & 0xFF));
        } else if (lane == 2) {
            buf[i] = @as(u8, @intCast((block * 7 + 19) & 0xFF));
        } else {
            buf[i] = 255;
        }
        i += 1;
    }
}

fn fillPseudoRandom(buf: []u8, initialSeed: u32) {
    let state: u32 = if (initialSeed == 0) 0x12345678 else initialSeed;
    let i: usize = 0;
    while (i < buf.len) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        buf[i] = @as(u8, @intCast(state & 0xFF));
        i += 1;
    }
}

fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("lz4 block lossless round-trip across edge cases and large buffers", () => {
    const alloc = std.testing.allocator;

    // 1. Empty buffer
    {
        const comp = lz4CompressBlock(alloc, &.{}) catch unreachable;
        defer alloc.free(comp);
        const decoded = lz4DecompressBlock(alloc, comp, 0) catch unreachable;
        defer alloc.free(decoded);
        expect_eq(decoded.len, 0);
    }

    // 2. Small buffer (< LZ4_MFLIMIT)
    {
        const small = "hello-cp!";
        const comp = lz4CompressBlock(alloc, small) catch unreachable;
        defer alloc.free(comp);
        const decoded = lz4DecompressBlock(alloc, comp, small.len) catch unreachable;
        defer alloc.free(decoded);
        expect_true(bytesEqual(small, decoded));
    }

    // 3. Pure RLE (tests overlapping match copy offset=1)
    {
        let rleBuf = alloc.alloc(u8, 4096) catch unreachable;
        defer alloc.free(rleBuf);
        @memset(rleBuf, 0xAB);

        const comp = lz4CompressBlock(alloc, rleBuf) catch unreachable;
        defer alloc.free(comp);
        // Should compress dramatically (< 5% of original size)
        expect_true(comp.len < 128);

        const decoded = lz4DecompressBlock(alloc, comp, rleBuf.len) catch unreachable;
        defer alloc.free(decoded);
        expect_true(bytesEqual(rleBuf, decoded));
    }

    // 4. 64KB structured RGBA gradient (tests extended literal/match lengths)
    {
        let gradBuf = alloc.alloc(u8, 65536) catch unreachable;
        defer alloc.free(gradBuf);
        fillGradientRgba(gradBuf, 17);

        const comp = lz4CompressBlock(alloc, gradBuf) catch unreachable;
        defer alloc.free(comp);
        expect_true(comp.len < gradBuf.len / 4);

        const decoded = lz4DecompressBlock(alloc, comp, gradBuf.len) catch unreachable;
        defer alloc.free(decoded);
        expect_true(bytesEqual(gradBuf, decoded));
    }

    // 5. High-entropy incompressible data (must still round-trip losslessly)
    {
        let randBuf = alloc.alloc(u8, 4096) catch unreachable;
        defer alloc.free(randBuf);
        fillPseudoRandom(randBuf, 0xCAFEBABE);

        const comp = lz4CompressBlock(alloc, randBuf) catch unreachable;
        defer alloc.free(comp);
        const decoded = lz4DecompressBlock(alloc, comp, randBuf.len) catch unreachable;
        defer alloc.free(decoded);
        expect_true(bytesEqual(randBuf, decoded));
    }

    // 6. Malformed input rejection (zero offset / truncated stream)
    {
        const badZeroOffset: [6]u8 = [0x10, 0x41, 0x00, 0x00, 0x00, 0x00];
        let failed = false;
        const badRes = lz4DecompressBlock(alloc, &badZeroOffset, 16) catch |dErr| blk: {
            if (dErr == ParkableImageError.DecompressionFailed) {
                failed = true;
            }
            break :blk @as([]u8, &.{});
        };
        if (badRes.len > 0) alloc.free(badRes);
        expect_true(failed);
    }
});

test("reference-counted locks and snapshot leases block parking until released", () => {
    const alloc = std.testing.allocator;
    let policy = ParkableImagePolicy.immediate();
    policy.minSizeToPark = 1024;
    policy.readerReleaseDelayMs = 500;

    let mgr = ParkableImageManager.init(alloc, policy);
    defer mgr.deinit();

    let payload = alloc.alloc(u8, 4096) catch unreachable;
    defer alloc.free(payload);
    fillGradientRgba(payload, 5);

    const id = mgr.addImage(payload, 32, 32) catch unreachable;
    expect_eq(mgr.imageState(id) catch unreachable, ParkableImageState.Unparked);
    expect_eq(mgr.imageLockCount(id) catch unreachable, 0);

    // Nested locks: lockCount 0 -> 1 -> 2
    const data1 = mgr.lock(id) catch unreachable;
    expect_true(bytesEqual(data1, payload));
    expect_eq(mgr.imageLockCount(id) catch unreachable, 1);

    let snap = mgr.snapshot(id) catch unreachable;
    expect_eq(mgr.imageLockCount(id) catch unreachable, 2);
    expect_eq(snap.len(), 4096);

    // Locked image must veto both normal and forced parking
    expect_eq(mgr.parkImage(id) catch unreachable, ParkOutcome.InUse);
    expect_eq(mgr.forceParkImage(id) catch unreachable, ParkOutcome.InUse);
    const sweep1 = mgr.forceParkImages() catch unreachable;
    expect_eq(sweep1.inUse, 1);
    expect_eq(sweep1.parked, 0);

    // Release one lock -> still locked (count == 1)
    mgr.unlock(id) catch unreachable;
    expect_eq(mgr.imageLockCount(id) catch unreachable, 1);
    expect_eq(mgr.forceParkImage(id) catch unreachable, ParkOutcome.InUse);

    // Release snapshot -> count == 0, grace delay of 500ms armed
    snap.release(*mgr);
    expect_eq(mgr.imageLockCount(id) catch unreachable, 0);
    expect_eq(mgr.parkImage(id) catch unreachable, ParkOutcome.Delayed);

    // Advance time past readerReleaseDelayMs -> now parks cleanly
    mgr.advanceTimeMs(500);
    expect_eq(mgr.parkImage(id) catch unreachable, ParkOutcome.Parked);
    expect_eq(mgr.imageState(id) catch unreachable, ParkableImageState.Parked);

    // Segmented readRange on a parked image automatically unparks and restores exact slice
    const seg = mgr.readRange(id, 100, 64, alloc) catch unreachable;
    defer alloc.free(seg);
    expect_eq(seg.len, 64);
    expect_true(bytesEqual(seg, payload[100..164]));

    // Out-of-bounds offset returns empty slice safely
    const emptySeg = mgr.readRange(id, 99999, 64, alloc) catch unreachable;
    defer alloc.free(emptySeg);
    expect_eq(emptySeg.len, 0);

    // Unbalanced unlock returns UnlockUnderflow
    let underflowed = false;
    mgr.unlock(id) catch |uErr| {
        if (uErr == ParkableImageError.UnlockUnderflow) {
            underflowed = true;
        }
    };
    expect_true(underflowed);
});

test("minimum size boundary and empty image handling", () => {
    const alloc = std.testing.allocator;
    let policy = ParkableImagePolicy.immediate();
    policy.minSizeToPark = 1024;

    let mgr = ParkableImageManager.init(alloc, policy);
    defer mgr.deinit();

    // Empty image: not registered in resident registry, below minimum
    const emptyId = mgr.fromFrozenBytes(&.{}) catch unreachable;
    expect_eq(mgr.residentRegistryCount(), 0);
    expect_eq(mgr.forceParkImage(emptyId) catch unreachable, ParkOutcome.BelowMinimum);

    // 1023 bytes: below minimum
    let smallBuf = alloc.alloc(u8, 1023) catch unreachable;
    defer alloc.free(smallBuf);
    @memset(smallBuf, 0x33);
    const smallId = mgr.fromFrozenBytes(smallBuf) catch unreachable;
    expect_eq(mgr.residentRegistryCount(), 0);
    expect_eq(mgr.forceParkImage(smallId) catch unreachable, ParkOutcome.BelowMinimum);

    // 1024 bytes: inclusive boundary -> registered and parkable
    let exactBuf = alloc.alloc(u8, 1024) catch unreachable;
    defer alloc.free(exactBuf);
    @memset(exactBuf, 0x44);
    const exactId = mgr.fromFrozenBytes(exactBuf) catch unreachable;
    expect_eq(mgr.residentRegistryCount(), 1);
    expect_eq(mgr.parkImage(exactId) catch unreachable, ParkOutcome.Parked);
    expect_eq(mgr.residentRegistryCount(), 0);
    expect_eq(mgr.parkedRegistryCount(), 1);
});

test("LRU memory budget auto-eviction respects recency and skips locked images", () => {
    const alloc = std.testing.allocator;
    let policy = ParkableImagePolicy.immediate();
    policy.minSizeToPark = 1024;
    policy.memoryBudgetBytes = 8192; // Budget holds at most 2 images of 4096 bytes

    let mgr = ParkableImageManager.init(alloc, policy);
    defer mgr.deinit();

    let buf1 = alloc.alloc(u8, 4096) catch unreachable;
    defer alloc.free(buf1);
    let buf2 = alloc.alloc(u8, 4096) catch unreachable;
    defer alloc.free(buf2);
    let buf3 = alloc.alloc(u8, 4096) catch unreachable;
    defer alloc.free(buf3);
    let buf4 = alloc.alloc(u8, 4096) catch unreachable;
    defer alloc.free(buf4);
    fillGradientRgba(buf1, 1);
    fillGradientRgba(buf2, 2);
    fillGradientRgba(buf3, 3);
    fillGradientRgba(buf4, 4);

    const id1 = mgr.addImage(buf1, 32, 32) catch unreachable;
    const id2 = mgr.addImage(buf2, 32, 32) catch unreachable;
    expect_eq(mgr.imageState(id1) catch unreachable, ParkableImageState.Unparked);
    expect_eq(mgr.imageState(id2) catch unreachable, ParkableImageState.Unparked);

    // Touch id1 so id2 becomes the LRU victim
    const d1 = mgr.lock(id1) catch unreachable;
    expect_true(bytesEqual(d1, buf1));
    mgr.unlock(id1) catch unreachable;

    // Adding id3 pushes unparked bytes to 12288 > 8192 -> id2 (LRU) must be evicted!
    const id3 = mgr.addImage(buf3, 32, 32) catch unreachable;
    expect_eq(mgr.imageState(id2) catch unreachable, ParkableImageState.Parked);
    expect_eq(mgr.imageState(id1) catch unreachable, ParkableImageState.Unparked);
    expect_eq(mgr.imageState(id3) catch unreachable, ParkableImageState.Unparked);

    // Lock id1 (oldest remaining resident). Adding id4 must skip locked id1 and evict id3!
    * = mgr.lock(id1) catch unreachable;
    const id4 = mgr.addImage(buf4, 32, 32) catch unreachable;
    expect_eq(mgr.imageState(id1) catch unreachable, ParkableImageState.Unparked);
    expect_eq(mgr.imageState(id3) catch unreachable, ParkableImageState.Parked);
    expect_eq(mgr.imageState(id4) catch unreachable, ParkableImageState.Unparked);

    const st = mgr.stats();
    expect_eq(st.unparkedBytes, 8192);
    expect_eq(st.unparkedCount, 2);
    expect_eq(st.parkedCount, 2);
    expect_eq(st.lockedCount, 1);
    expect_true(st.savedBytes > 4096);
    expect_true(st.compressionRatio < 0.5);

    mgr.unlock(id1) catch unreachable;

    // Verify all 4 images still yield exact original bytes on unpark
    const v2 = mgr.lock(id2) catch unreachable;
    expect_true(bytesEqual(v2, buf2));
    mgr.unlock(id2) catch unreachable;

    const v3 = mgr.lock(id3) catch unreachable;
    expect_true(bytesEqual(v3, buf3));
    mgr.unlock(id3) catch unreachable;
});

test("disk pool spill/reload, zero-rewrite re-park backup, and capacity reclamation", () => {
    const alloc = std.testing.allocator;
    let policy = ParkableImagePolicy.immediate();
    policy.minSizeToPark = 1024;
    policy.defaultParkMode = ParkMode.DiskPool;

    // Capacity fits exactly one 4096-byte image
    const pool = ParkableDiskPool.initMemory(alloc, 4096);
    let mgr = ParkableImageManager.initWithDiskPool(alloc, policy, pool);
    defer mgr.deinit();

    let bufA = alloc.alloc(u8, 4096) catch unreachable;
    defer alloc.free(bufA);
    let bufB = alloc.alloc(u8, 4096) catch unreachable;
    defer alloc.free(bufB);
    fillGradientRgba(bufA, 10);
    fillGradientRgba(bufB, 20);

    const idA = mgr.addImage(bufA, 32, 32) catch unreachable;
    const idB = mgr.addImage(bufB, 32, 32) catch unreachable;

    // First sweep: idA spills to disk (4096/4096), idB reports Unavailable
    const r1 = mgr.parkImages() catch unreachable;
    expect_eq(r1.parked, 1);
    expect_eq(r1.unavailable, 1);
    expect_eq(mgr.imageState(idA) catch unreachable, ParkableImageState.OnDisk);
    expect_eq(mgr.imageState(idB) catch unreachable, ParkableImageState.Unparked);

    // While waiting_for_change is armed, nextParkingDeadlineMs is suppressed
    expect_true(mgr.nextParkingDeadlineMs() == null);

    // Unpark idA -> restores exact bytes and retains disk backup (ResidentWithDiskBackup)
    const restoredA = mgr.lock(idA) catch unreachable;
    expect_true(bytesEqual(restoredA, bufA));
    const diagA = mgr.imageDiagnostics(idA) catch unreachable;
    expect_eq(diagA.storage, ParkableImageStorageState.ResidentWithDiskBackup);
    expect_eq(diagA.retainedMemoryBytes, 4096);
    expect_eq(diagA.retainedDiskBytes, 4096);
    mgr.unlock(idA) catch unreachable;

    // Re-parking idA reuses retained disk extent without writing again!
    const writesBefore = mgr.diskPoolRef().?.writeCount;
    expect_eq(mgr.parkImage(idA) catch unreachable, ParkOutcome.Parked);
    const writesAfter = mgr.diskPoolRef().?.writeCount;
    expect_eq(writesBefore, writesAfter);
    expect_eq(mgr.imageState(idA) catch unreachable, ParkableImageState.OnDisk);

    // Removing idA frees its disk extent and wakes scheduler so idB can now spill!
    expect_true(mgr.removeImage(idA));
    expect_eq(mgr.diskPoolRef().?.used(), 0);
    expect_true(mgr.nextParkingDeadlineMs() != null);

    const r2 = mgr.parkImages() catch unreachable;
    expect_eq(r2.parked, 1);
    expect_eq(mgr.imageState(idB) catch unreachable, ParkableImageState.OnDisk);

    const restoredB = mgr.lock(idB) catch unreachable;
    expect_true(bytesEqual(restoredB, bufB));
    mgr.unlock(idB) catch unreachable;
});

test("filesystem-backed disk pool real spill and reload round-trip", () => {
    const alloc = std.testing.allocator;
    const spillDir = "/tmp/cp_test_parkable_fs_pool";
    let policy = ParkableImagePolicy.immediate();
    policy.minSizeToPark = 1024;
    policy.defaultParkMode = ParkMode.DiskPool;

    const pool = ParkableDiskPool.initFilesystem(alloc, spillDir, 1024 * 1024) catch unreachable;
    let mgr = ParkableImageManager.initWithDiskPool(alloc, policy, pool);
    defer mgr.deinit();

    let payload = alloc.alloc(u8, 8192) catch unreachable;
    defer alloc.free(payload);
    fillPseudoRandom(payload, 0x99887766);

    const id = mgr.addImage(payload, 64, 32) catch unreachable;
    expect_eq(mgr.parkImageToDisk(id, true) catch unreachable, ParkOutcome.Parked);
    expect_eq(mgr.imageState(id) catch unreachable, ParkableImageState.OnDisk);

    const stOnDisk = mgr.stats();
    expect_eq(stOnDisk.unparkedBytes, 0);
    expect_eq(stOnDisk.onDiskBytes, 8192);
    expect_eq(stOnDisk.savedBytes, 8192);
    expect_eq(stOnDisk.diskSpillCount, 1);

    const reloaded = mgr.lock(id) catch unreachable;
    expect_true(bytesEqual(reloaded, payload));
    mgr.unlock(id) catch unreachable;

    const stAfter = mgr.stats();
    expect_eq(stAfter.diskReloadCount, 1);
    expect_eq(stAfter.unparkCount, 1);
});

test("deadline scheduling and multi-image interleaved workload telemetry", () => {
    const alloc = std.testing.allocator;
    let policy = ParkableImagePolicy.default();
    policy.minSizeToPark = 1024;
    policy.parkingDelayMs = 10000;
    policy.readerReleaseDelayMs = 2000;
    policy.memoryBudgetBytes = 16384; // 4 images of 4096 bytes max resident

    let mgr = ParkableImageManager.init(alloc, policy);
    defer mgr.deinit();

    // Verify deadline before expiry
    let refData: [10][4096]u8 = undefined;
    let ids: [10]u64 = undefined;

    let i: usize = 0;
    while (i < 10) {
        if ((i & 1) == 0) {
            fillGradientRgba(&refData[i], @as(u8, @intCast(i * 11 + 3)));
        } else {
            fillPseudoRandom(&refData[i], @as(u32, @intCast(1000 + i * 77)));
        }
        ids[i] = mgr.addImage(&refData[i], 32, 32) catch unreachable;
        i += 1;
    }

    // With budget 16384, at most 4 images remain Unparked, 6 are Parked
    const st1 = mgr.stats();
    expect_eq(st1.totalImages, 10);
    expect_eq(st1.unparkedCount, 4);
    expect_eq(st1.parkedCount, 6);
    expect_eq(st1.unparkedBytes, 16384);
    expect_eq(st1.totalRawBytes, 40960);
    expect_true(st1.savedBytes > 0);

    // Before 10000ms deadline, scheduled parkImages parks 0
    mgr.advanceTimeMs(5000);
    const earlySweep = mgr.parkImages() catch unreachable;
    expect_eq(earlySweep.parked, 0);
    expect_eq(mgr.nextParkingDeadlineMs() orelse 0, 10000);

    // Interleaved access across all 10 images verifying bit-exact lossless fidelity
    let round: usize = 0;
    while (round < 20) {
        const idx = (round * 3) % 10;
        const slice = mgr.lock(ids[idx]) catch unreachable;
        expect_true(bytesEqual(slice, &refData[idx]));
        mgr.unlock(ids[idx]) catch unreachable;
        round += 1;
    }

    // Advance past both parkingDelayMs and readerReleaseDelayMs -> scheduled sweep parks remaining
    mgr.advanceTimeMs(15000);
    const dueSweep = mgr.parkImages() catch unreachable;
    expect_true(dueSweep.parked > 0);

    const stFinal = mgr.stats();
    expect_eq(stFinal.unparkedCount, 0);
    expect_eq(stFinal.parkedCount, 10);
    expect_eq(stFinal.unparkedBytes, 0);
    expect_true(stFinal.parkCount >= 10);
    expect_true(stFinal.unparkCount > 0);
    expect_true(stFinal.savedBytes > 10000);

    const mgrDiag = mgr.diagnostics();
    expect_eq(mgrDiag.imageCount, 10);
    expect_eq(mgrDiag.parkedCount, 10);
    expect_eq(mgrDiag.residentCount, 0);
});
