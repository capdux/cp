// cap/test/testPkgStreamingIterator.cp — Comprehensive tests for streaming-iterator package
import { test, expect } from "cap:test";
import {
    Ordering,
    SizeHint,
    StreamingOps,
    windowsMut,
    windows,
    convert,
    convertRef,
    convertMut,
    empty,
    once,
    repeat,
    successors,
    chain,
    copied,
    filter,
    filterMap,
    fuse,
    map,
    skip,
    skipWhile,
    take,
    takeWhile,
    rev,
} from "streaming-iterator";

fn isEven(x: i32): bool {
    return @rem(x, 2) == 0;
}

fn doubleIfEven(x: i32): i32? {
    if (@rem(x, 2) == 0) return x * 2;
    return null;
}

fn timesTen(x: i32): i32 {
    return x * 10;
}

fn ltThree(x: i32): bool {
    return x < 3;
}

fn succUpToThree(x: i32): i32? {
    if (x < 3) return x + 1;
    return null;
}

fn addI32(acc: i32, x: i32): i32 {
    return acc + x;
}

test("streaming-iterator: sources (convert, convertMut, empty, once, repeat, successors)", () => {
    const arr: [4]i32 = [1, 2, 3, 4];
    let it = convert(i32, &arr);
    expect(it.sizeHint().eql(SizeHint.exact(4))).toBe(true);
    expect(it.next() == 1).toBe(true);
    expect(it.nextBack() == 4).toBe(true);
    expect(it.next() == 2).toBe(true);
    expect(it.nextBack() == 3).toBe(true);
    expect(it.next() == null).toBe(true);
    expect(it.isDone()).toBe(true);

    let mut_arr: [3]i32 = [10, 20, 30];
    let mit = convertMut(i32, &mut_arr);
    while (p := mit.nextMut()) {
        p.* += 5;
    }
    expect(mut_arr[0] == 15 && mut_arr[1] == 25 && mut_arr[2] == 35).toBe(true);

    let e = empty(i32);
    expect(e.next() == null && e.isDone()).toBe(true);

    let o = once(i32, 42);
    expect(o.next() == 42).toBe(true);
    expect(o.next() == null).toBe(true);

    let r = repeat(i32, 7);
    let rt = take(@TypeOf(r), i32, r, 3);
    expect(rt.next() == 7 && rt.next() == 7 && rt.next() == 7 && rt.next() == null).toBe(true);

    let s = successors(i32, @TypeOf(&succUpToThree), 1, &succUpToThree);
    expect(s.next() == 1 && s.next() == 2 && s.next() == 3 && s.next() == null).toBe(true);
});

test("streaming-iterator: windowsMut and windows overlapping slices", () => {
    let data: [6]i32 = [0, 0, 0, 0, 0, 0];
    let wm = windowsMut(i32, &data, 3);
    expect(wm.count() == 4).toBe(true);

    let step: i32 = 0;
    while (true) {
        const w_opt = wm.nextMut();
        if (w_opt == null) break;
        let win = w_opt.?;
        win[0] = step;
        win[1] = step;
        win[2] = step;
        step += 1;
    }
    // Same assertion as upstream streaming-iterator/src/slice.rs test_windows_mut:
    expect(data[0] == 0 && data[1] == 1 && data[2] == 2 && data[3] == 3 && data[4] == 3 && data[5] == 3).toBe(true);

    const ro: [4]i32 = [1, 2, 3, 4];
    let wr = windows(i32, &ro, 2);
    expect(wr.count() == 3).toBe(true);
    const w0 = wr.next().?;
    expect(w0[0] == 1 && w0[1] == 2).toBe(true);
    const w_last = wr.nextBack().?;
    expect(w_last[0] == 3 && w_last[1] == 4).toBe(true);
});

test("streaming-iterator: adaptors (chain, filter, filterMap, map, skip, take, skipWhile, takeWhile, rev, fuse)", () => {
    const a: [2]i32 = [1, 2];
    const b: [2]i32 = [3, 4];
    let ch = chain(@TypeOf(convert(i32, &a)), @TypeOf(convert(i32, &b)), i32, convert(i32, &a), convert(i32, &b));
    expect(ch.fold(i32, 0, @TypeOf(&addI32), &addI32) == 10).toBe(true);

    const nums: [5]i32 = [1, 2, 3, 4, 5];
    let flt = filter(@TypeOf(convert(i32, &nums)), i32, @TypeOf(&isEven), convert(i32, &nums), &isEven);
    expect(flt.next() == 2 && flt.next() == 4 && flt.next() == null).toBe(true);

    let fm = filterMap(@TypeOf(convert(i32, &nums)), i32, @TypeOf(&doubleIfEven), convert(i32, &nums), &doubleIfEven);
    expect(fm.next() == 4 && fm.next() == 8 && fm.next() == null).toBe(true);

    let mp = map(@TypeOf(convert(i32, &nums)), i32, @TypeOf(&timesTen), convert(i32, &nums), &timesTen);
    expect(mp.next() == 10 && mp.nextBack() == 50).toBe(true);

    let sk = skip(@TypeOf(convert(i32, &nums)), i32, convert(i32, &nums), 3);
    expect(sk.next() == 4 && sk.next() == 5 && sk.next() == null).toBe(true);

    let sw = skipWhile(@TypeOf(convert(i32, &nums)), i32, @TypeOf(&ltThree), convert(i32, &nums), &ltThree);
    expect(sw.next() == 3 && sw.next() == 4).toBe(true);

    let tw = takeWhile(@TypeOf(convert(i32, &nums)), i32, @TypeOf(&ltThree), convert(i32, &nums), &ltThree);
    expect(tw.next() == 1 && tw.next() == 2 && tw.next() == null).toBe(true);

    let rv = rev(@TypeOf(convert(i32, &nums)), i32, convert(i32, &nums));
    expect(rv.next() == 5 && rv.next() == 4 && rv.nextBack() == 1).toBe(true);

    let fs = fuse(@TypeOf(convert(i32, &a)), i32, convert(i32, &a));
    expect(fs.next() == 1 && fs.next() == 2 && fs.next() == null && fs.next() == null).toBe(true);

    // StreamingOps helpers
    let ops_it = convert(i32, &nums);
    const Ops = StreamingOps(@TypeOf(ops_it), i32);
    expect(Ops.nth(&ops_it, 2) == 3).toBe(true);
    expect(Ops.any(&ops_it, @TypeOf(&isEven), &isEven)).toBe(true);
});
