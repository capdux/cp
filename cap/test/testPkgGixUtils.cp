// cap/test/testPkgGixUtils.cp — Tests for gix-utils package
import { test, expect } from "cap:test";
import { CpVec } from "cap:col";
import {
    gitIsSpace,
    FastRng,
    usizeRange,
    DurationMs,
    Quadratic,
    Buffers,
    ParseIntegerErrorKind,
    toUnsigned,
    toUnsignedWithRadix,
    toSigned,
    toSignedWithRadix,
    toU8,
    toI32,
    asBStr,
    asBStrOpt,
    CacheDebug,
    leb64FromSlice,
    Leb64ErrorKind,
    AtomicFlag,
    InterruptSliceIter,
    InterruptReader,
    InterruptWriter,
    PipeChannel,
    unidirectionalPipe,
    Chunks,
    ProgressCounter,
    ProgressReader,
    bytesUnit,
    precompose,
    decompose,
    precomposePath,
} from "gix-utils";

const std = @import("std");

test("gix-utils: gitIsSpace, backoff Quadratic, and rng", () => {
    expect(gitIsSpace(' ')).toBe(true);
    expect(gitIsSpace('\t')).toBe(true);
    expect(gitIsSpace('\n')).toBe(true);
    expect(gitIsSpace('\r')).toBe(true);
    expect(gitIsSpace(0x0b)).toBe(false); // vertical tab excluded
    expect(gitIsSpace('a')).toBe(false);

    let q = Quadratic.default();
    expect(q.next().asMillis() == 1).toBe(true);
    expect(q.next().asMillis() == 4).toBe(true);
    expect(q.next().asMillis() == 9).toBe(true);
    expect(q.next().asMillis() == 16).toBe(true);

    let q2 = Quadratic.default();
    let bounded = q2.untilNoRemaining(DurationMs.fromMillis(10));
    let count: usize = 0;
    while (_ := bounded.next()) {
        count += 1;
    }
    expect(count == 3).toBe(true); // 1 + 4 + 9 = 14 > 10

    let rng = FastRng.withSeed(42);
    const v1 = rng.usizeRange(0, 1000);
    const v2 = rng.usizeRange(0, 1000);
    expect(v1 < 1000 and v2 < 1000).toBe(true);
    expect(v1 != v2).toBe(true);
    expect(usizeRange(10, 20) >= 10 and usizeRange(10, 20) < 20).toBe(true);
});

test("gix-utils: btoi, decode leb64, buffers, and bstr", () => {
    const u = toUnsigned(u64, "12345");
    expect(u.isOk() and u.value == 12345).toBe(true);
    const hex = toUnsignedWithRadix(u64, "ff", 16);
    expect(hex.isOk() and hex.value == 255).toBe(true);
    const ov = toU8("256");
    expect(ov.isErr() and ov.err.kind == ParseIntegerErrorKind.Overflow).toBe(true);
    const neg = toI32("-42");
    expect(neg.isOk() and neg.value == -42).toBe(true);
    const bin = toSignedWithRadix(i32, "-101010", 2);
    expect(bin.isOk() and bin.value == -42).toBe(true);
    const empty = toSigned(i32, "");
    expect(empty.isErr() and empty.err.kind == ParseIntegerErrorKind.Empty).toBe(true);

    // Git offset LEB64: single byte 0x7f -> 127; two bytes [0x80, 0x00] -> (0+1)<<7 + 0 = 128
    const b1: [1]u8 = [0x7f];
    const l1 = leb64FromSlice(&b1);
    expect(l1.isOk() and l1.value == 127 and l1.bytes_read == 1).toBe(true);
    const b2: [2]u8 = [0x80, 0x00];
    const l2 = leb64FromSlice(&b2);
    expect(l2.isOk() and l2.value == 128 and l2.bytes_read == 2).toBe(true);
    const empty_b: [0]u8 = [];
    expect(leb64FromSlice(&empty_b).err == Leb64ErrorKind.UnexpectedEof).toBe(true);

    // Buffers + WithForeignSource
    let bufs = Buffers.init();
    defer bufs.deinit();
    let wfs = bufs.useForeignSrc("hello");
    const sd1 = wfs.srcAndDest();
    expect(std.mem.eql(u8, sd1.src, "hello")).toBe(true);
    sd1.dest.push('!');
    wfs.swap();
    const sd2 = wfs.srcAndDest();
    expect(std.mem.eql(u8, sd2.src, "!")).toBe(true);

    expect(asBStr("abc").eql("abc")).toBe(true);
    expect(asBStrOpt(null) == null).toBe(true);
});

test("gix-utils: interrupt, pipe, chunks, progress, cache, and str precompose", () => {
    const alloc = std.heap.page_allocator;

    // Interruptible iterator & reader/writer
    let flag = AtomicFlag.init(false);
    const nums: [4]i32 = [1, 2, 3, 4];
    let it = InterruptSliceIter<i32>.new(&nums, &flag);
    expect(it.next().? == 1).toBe(true);
    flag.trigger();
    expect(it.next() == null).toBe(true);

    let rdr = InterruptReader.new("hello", &flag);
    let tmp: [4]u8 = undefined;
    expect(rdr.read(&tmp).interrupted).toBe(true);
    flag.reset();
    const rres = rdr.read(&tmp);
    expect(rres.isOk() and rres.count == 4).toBe(true);

    let out_vec: CpVec<u8> = CpVec<u8>.new();
    defer out_vec.deinit();
    let wr = InterruptWriter.new(&out_vec, &flag);
    expect(wr.write("ok").count == 2).toBe(true);

    // Pipe
    let ch = PipeChannel.init(alloc, 4);
    defer ch.deinit();
    let ends = unidirectionalPipe(&ch);
    expect(ends.writer.write("pipe-data").? == 9).toBe(true);
    let pbuf: [9]u8 = undefined;
    expect(ends.reader.read(&pbuf) == 9).toBe(true);
    expect(std.mem.eql(u8, &pbuf, "pipe-data")).toBe(true);

    // Chunks
    let chunks = Chunks<i32>.new(&nums, 3);
    expect(chunks.next().?.len == 3).toBe(true);
    expect(chunks.next().?.len == 1).toBe(true);
    expect(chunks.next() == null).toBe(true);

    // Progress & CacheDebug
    let prog = ProgressCounter.new("read");
    prog.init(5, bytesUnit());
    let pr = ProgressReader.new("12345", &prog);
    let ptmp: [3]u8 = undefined;
    expect(pr.read(&ptmp) == 3).toBe(true);
    expect(prog.step == 3).toBe(true);

    let cd = CacheDebug.new("odb");
    cd.put();
    cd.hit();
    cd.hit();
    cd.miss();
    expect(cd.hits == 2 and cd.misses == 1).toBe(true);

    // Unicode precompose / decompose
    const nfd = "a\u{0308}"; // a + combining diaeresis
    let nfc = precompose(alloc, nfd);
    defer nfc.deinit();
    expect(nfc.owned).toBe(true);
    expect(std.mem.eql(u8, nfc.text, "\u{00e4}")).toBe(true);

    let back = decompose(alloc, "\u{00e4}");
    defer back.deinit();
    expect(std.mem.eql(u8, back.text, nfd)).toBe(true);

    let ppath = precomposePath(alloc, "dir/a\u{0308}/file");
    defer ppath.deinit();
    expect(std.mem.eql(u8, ppath.text, "dir/\u{00e4}/file")).toBe(true);
});
