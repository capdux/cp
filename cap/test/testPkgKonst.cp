// cap/test/testPkgKonst.cp — Comprehensive unit tests for konst package
import { test, expect } from "cap:test";
import {
    Ordering,
    cmpI64,
    cmpBytes,
    eqBytes,
    clampI32,
    midpointU32,
    CmpWrapperI64,
    NonZeroU32,
    NonZeroI64,
    Opt,
    optI32MapOr,
    KonstResult,
    resI64Ok,
    resI64Err,
    encodeUtf8,
    decodeUtf8First,
    toDigit,
    fromDigit,
    parseU32,
    parseU32Hex,
    parseI64,
    parseBool,
    Parser,
    parseBracketedListI32,
    parsePairU32,
    strTrim,
    strStripPrefix,
    strSplitOnce,
    StrSplit,
    StrChars,
    concatStrs,
    joinStrs,
    sliceIsSortedI32,
    sliceBinarySearchI32,
    sliceSortCopyI32,
    sliceRotateLeftCopyI32,
    BytesChunksExact,
    BytesWindows,
    CStrView,
    RangeI64,
    RangeInclusiveU32,
    SliceIterI32,
    iterSumI32,
    iterFilterI32,
    iterMapI32,
    iterDedupI32,
    ArrayBuilderU32,
    arr4ReverseI32,
    arr4SumI32,
    ManuallyDrop,
    MaybeUninit,
    DropFlavor,
} from "konst";

fn doubleI32(x: i32): i32 { return x * 2; }
fn isEvenI32(x: i32): bool { return (x % 2) == 0; }

test("konst: ordering, nonzero, option, result, chr", () => {
    expect(cmpI64(10, 20) == Ordering.Less).toBe(true);
    expect(cmpI64(20, 20) == Ordering.Equal).toBe(true);
    expect(cmpI64(30, 20) == Ordering.Greater).toBe(true);
    expect(clampI32(150, 0, 100) == 100).toBe(true);
    expect(midpointU32(10, 20) == 15).toBe(true);
    expect(CmpWrapperI64.new(5).constCmp(3) == Ordering.Greater).toBe(true);

    expect(NonZeroU32.new(0) == null).toBe(true);
    const nz = NonZeroU32.new(8);
    expect(nz != null).toBe(true);
    if (v := nz) {
        expect(v.get() == 8).toBe(true);
        expect(v.isPowerOfTwo()).toBe(true);
    }

    expect(optI32MapOr(21, 0, doubleI32) == 42).toBe(true);
    expect(optI32MapOr(null, 99, doubleI32) == 99).toBe(true);

    const o1 = Opt<i32>.some(7);
    expect(o1.isSome()).toBe(true);
    expect(o1.unwrapOr(0) == 7).toBe(true);

    const r1 = resI64Ok(123);
    expect(r1.isOk()).toBe(true);
    expect(r1.unwrapOr(0) == 123).toBe(true);
    const r2 = resI64Err("boom");
    expect(r2.isErr()).toBe(true);

    const enc = encodeUtf8(0x4E2D);
    expect(enc.byteLen() == 3).toBe(true);
    const dec_opt = decodeUtf8First(enc.asBytes());
    expect(dec_opt != null).toBe(true);
    if (d := dec_opt) {
        expect(d.cp == 0x4E2D).toBe(true);
    }
    expect(toDigit('f', 16) != null).toBe(true);
    expect(fromDigit(15, 16) != null).toBe(true);
});

test("konst: primitive parsing, Parser state machine, and string operations", () => {
    expect(parseU32("12345").value == 12345).toBe(true);
    expect(parseU32Hex("ff").value == 255).toBe(true);
    expect(parseI64("-9876543210").value == -9876543210).toBe(true);
    expect(parseBool("true").value).toBe(true);
    expect(parseBool("nope").isErr()).toBe(true);

    let p = Parser.new("  key = 42, true  ");
    * = p.trim();
    const k = p.parseIdent();
    expect(k.ok && eqBytes(k.value, "key")).toBe(true);
    * = p.trimStart();
    expect(p.stripPrefix("=").ok).toBe(true);
    * = p.trimStart();
    const num = p.parseU32();
    expect(num.ok && num.value == 42).toBe(true);
    expect(p.stripPrefix(",").ok).toBe(true);
    * = p.trimStart();
    const flag = p.parseBool();
    expect(flag.ok && flag.value).toBe(true);

    const list_res = parseBracketedListI32("[10, -20, 30]");
    expect(list_res.ok && list_res.value.len == 3).toBe(true);
    expect(list_res.value.get(1) == -20).toBe(true);

    const pair_res = parsePairU32("100:200", ":");
    expect(pair_res.ok && pair_res.value[0] == 100 && pair_res.value[1] == 200).toBe(true);

    expect(eqBytes(strTrim("  hi  "), "hi")).toBe(true);
    if (rest := strStripPrefix("hello_world", "hello_")) {
        expect(eqBytes(rest, "world")).toBe(true);
    }
    let sp = StrSplit.new("a,b,c", ",");
    expect(eqBytes(sp.next() ?? "", "a")).toBe(true);
    expect(eqBytes(sp.next() ?? "", "b")).toBe(true);
    expect(eqBytes(sp.next() ?? "", "c")).toBe(true);
    expect(sp.next() == null).toBe(true);

    let parts: [3][]const u8 = ["foo", "bar", "baz"];
    expect(eqBytes(joinStrs("-", parts[0 .. 3]).asSlice(), "foo-bar-baz")).toBe(true);
});

test("konst: slices, ranges, iterators, arrays, CStr, ManuallyDrop, MaybeUninit", () => {
    let nums: [6]i32 = [1, 2, 2, 3, 4, 5];
    expect(sliceIsSortedI32(nums[0 .. 6])).toBe(true);
    expect(sliceBinarySearchI32(nums[0 .. 6], 4) != null).toBe(true);
    expect(iterSumI32(nums[0 .. 6]) == 17).toBe(true);

    const evens = iterFilterI32(nums[0 .. 6], isEvenI32);
    expect(evens.len == 3).toBe(true);
    const doubled = iterMapI32(nums[0 .. 6], doubleI32);
    expect(doubled.get(5) == 10).toBe(true);
    const deduped = iterDedupI32(nums[0 .. 6]);
    expect(deduped.len == 5).toBe(true);

    let uns: [4]i32 = [4, 1, 3, 2];
    const sorted = sliceSortCopyI32(uns[0 .. 4]);
    expect(sorted.get(0) == 1 && sorted.get(3) == 4).toBe(true);
    const rot = sliceRotateLeftCopyI32(sorted.asSlice(), 1);
    expect(rot.get(0) == 2 && rot.get(3) == 1).toBe(true);

    let rng = RangeI64.new(1, 6);
    expect(rng.sum() == 15).toBe(true);
    let r_inc = RangeInclusiveU32.new(1, 3);
    expect(r_inc.len() == 3).toBe(true);

    let ab = ArrayBuilderU32.new(3);
    expect(ab.push(10)).toBe(true);
    expect(ab.push(20)).toBe(true);
    expect(ab.push(30)).toBe(true);
    expect(ab.isFull()).toBe(true);

    let a4: [4]i32 = [1, 2, 3, 4];
    const rev4 = arr4ReverseI32(a4);
    expect(rev4[0] == 4 && rev4[3] == 1).toBe(true);
    expect(arr4SumI32(a4) == 10).toBe(true);

    const cs = CStrView.fromBytesWithNul("hello\0");
    expect(cs != null).toBe(true);
    if (c := cs) {
        expect(c.len() == 5).toBe(true);
        expect(eqBytes(c.toBytes(), "hello")).toBe(true);
    }

    let mu = MaybeUninit<i32>.uninit();
    expect(!mu.isInit()).toBe(true);
    * = mu.write(77);
    expect(mu.isInit() && mu.assumeInit() == 77).toBe(true);
    const md = ManuallyDrop<i32>.new(99);
    expect(md.intoInner() == 99).toBe(true);
    expect(DropFlavor.nonDrop().isNonDrop()).toBe(true);
});
