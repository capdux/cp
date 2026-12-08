// cap/test/testPkgGixFeatures.cp — Tests for gix-features package
const std = @import("std");
import { expect } from "cap:test";
import {
    CacheEfficiencyTracker,
    ByteCursor,
    leb64FromRead,
    leb64Encode,
    Leb64ErrorKind,
    crc32,
    crc32Update,
    crc32Combine,
    adler32,
    AtomicFlag,
    InterruptIterWithErr,
    IterErrStatus,
    InterruptBufReader,
    BoundedPipe,
    PipeStatus,
    bytes,
    count,
    steps,
    NestedProgress,
    OnceCell,
    OwnShared,
    MutableOnDemand,
    Mutable,
    openOptionsNoFollow,
    WalkDir,
    WalkDirOptions,
    statPath,
    optimizeChunkSizeAndThreadLimit,
    numThreads,
    InOrderReorderer,
    EagerChunkIter,
    IdentityReducer,
    ParallelOptions,
    Stepwise,
    CountingReducer,
    StepAction,
} from "gix-features";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Cache efficiency tracker
    {
        let tr = CacheEfficiencyTracker.new("pack-delta");
        tr.put();
        tr.hit();
        tr.hit();
        tr.hit();
        tr.miss();
        const st = tr.stats();
        expect(st.totalLookups() == 4);
        expect(st.hitRatioPercent() > 74.9 and st.hitRatioPercent() < 75.1);
        const summary = try tr.formatSummary(alloc);
        defer alloc.free(summary);
        expect(std.mem.indexOf(u8, summary, "pack-delta") != null);
    }

    // 2. LEB64 encode & decode roundtrip
    {
        let buf: [10]u8 = undefined;
        const vals: [5]u64 = [0, 127, 128, 16384, 1_000_000];
        for (v of vals) {
            const n = leb64Encode(&buf, v);
            let cur = ByteCursor.new(buf[0..n]);
            const decoded = leb64FromRead(&cur);
            expect(decoded.err == Leb64ErrorKind.None);
            expect(decoded.value == v);
            expect(decoded.bytes_read == n);
        }
    }

    // 3. CRC32 standard test vector ("123456789" -> 0xCBF43926) + incremental + combine + adler32
    {
        expect(crc32("123456789") == 0xCBF4_3926);
        const part1 = crc32("12345");
        const full_inc = crc32Update(part1, "6789");
        expect(full_inc == 0xCBF4_3926);
        const part2 = crc32("6789");
        expect(crc32Combine(part1, part2, 4) == 0xCBF4_3926);
        expect(adler32("Wikipedia") == 0x11E6_0398);
    }

    // 4. Interrupt iterators & buffered reader
    {
        let flag = AtomicFlag.init(false);
        const nums: [4]u32 = [10, 20, 30, 40];
        let it = InterruptIterWithErr<u32>.new(&nums, "stopped", &flag);
        const it0 = it.next();
        expect(it0.status == IterErrStatus.Item and it0.value.? == 10);
        flag.store(true);
        const it1 = it.next();
        expect(it1.status == IterErrStatus.Interrupted);
        const it2 = it.next();
        expect(it2.status == IterErrStatus.Done);

        let rdr = InterruptBufReader.new("hello", &flag);
        let dst: [4]u8 = undefined;
        const rr = rdr.read(&dst);
        expect(rr.interrupted);
    }

    // 5. BoundedPipe & Progress
    {
        let pipe = try BoundedPipe.init(alloc, 8);
        defer pipe.deinit();
        const w1 = pipe.write("abcdef");
        expect(w1.status == PipeStatus.Ok and w1.bytes == 6);
        let out: [4]u8 = undefined;
        const r1 = pipe.read(&out);
        expect(r1.status == PipeStatus.Ok and r1.bytes == 4);
        expect(std.mem.eql(u8, &out, "abcd"));
        pipe.closeWriter();
        const r2 = pipe.read(&out);
        expect(r2.bytes == 2);
        const r3 = pipe.read(&out);
        expect(r3.status == PipeStatus.Closed);

        let prog = NestedProgress.new("clone", 100, bytes());
        prog.incBy(25);
        expect(prog.step() == 25);
        expect(prog.fraction() > 0.24 and prog.fraction() < 0.26);
        * = count("objects");
        * = steps();
    }

    // 6. Threading primitives: OnceCell, OwnShared (CoW makeMut), MutableOnDemand, Mutable
    {
        let cell = OnceCell<u32>.new();
        expect(!cell.isInitialized());
        expect(cell.set(42));
        expect(!cell.set(99));
        expect(cell.get().? == 42);

        let s1 = try OwnShared<u32>.new(alloc, 7);
        let s2 = s1.clone();
        expect(s1.strongCount() == 2);
        let p2 = try s2.makeMut();
        p2.* = 77;
        expect(s1.get().* == 7);
        expect(s2.get().* == 77);
        expect(s1.strongCount() == 1);
        s1.deinit();
        s2.deinit();

        let rw = MutableOnDemand<u32>.new(10);
        let wm = rw.getMut();
        wm.* = 20;
        const rm = rw.downgradeMutToRef();
        expect(rm.* == 20);
        rw.releaseRef();

        let mtx = Mutable<u32>.new(5);
        let mp = mtx.lock();
        mp.* = 15;
        mtx.unlock();
        expect(mtx.intoInner() == 15);
    }

    // 7. Filesystem WalkDir & openOptionsNoFollow
    {
        const oo = openOptionsNoFollow().withRead(true);
        expect(oo.no_follow and oo.read);
        const meta = statPath("/data/dev/cp/packages/gix-features/cap.json", false).?;
        expect(meta.isFile() and meta.size > 20);

        let wd = try WalkDir.withOptions(alloc, "/data/dev/cp/packages/gix-features/src", WalkDirOptions.sorted());
        defer wd.deinit();
        expect(wd.len() >= 10);
    }

    // 8. Parallel: optimizeChunkSizeAndThreadLimit, InOrderReorderer, EagerChunkIter, Stepwise, CountingReducer
    {
        const opt = optimizeChunkSizeAndThreadLimit(100, 1000, null, 4);
        expect(opt.chunk_size == 125);
        expect(opt.threads_to_use == 4);
        expect(numThreads(2, 8) == 2);
        expect(numThreads(0, 8) == 8);

        let reorder = InOrderReorderer<u32>.init(alloc);
        defer reorder.deinit();
        expect((try reorder.push(2, 200)) == null);
        expect((try reorder.push(1, 100)) == null);
        expect((try reorder.push(0, 50)).? == 50);
        expect(reorder.popReady().? == 100);
        expect(reorder.popReady().? == 200);
        expect(reorder.popReady() == null);

        const data: [5]u32 = [1, 2, 3, 4, 5];
        let ec = EagerChunkIter<u32>.new(&data, 2);
        expect(ec.nextChunk().?.len == 2);
        expect(ec.nextChunk().?.len == 2);
        expect(ec.nextChunk().?.len == 1);
        expect(ec.nextChunk() == null);

        let sw = Stepwise<u32>.new(&data, ParallelOptions.defaultOptions().withChunkSize(2));
        let cr = CountingReducer.new();
        while (ch := sw.nextChunk()) {
            for (x of ch) {
                * = cr.feed(@as(u64, x));
            }
        }
        expect(cr.count == 5 and cr.sum == 15);
        expect(sw.finalize().items_processed == 5);
        * = IdentityReducer<u32>.init(alloc);
        * = StepAction.Continue;
    }
}
