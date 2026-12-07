// Tests for minipass-flush (npm/minipass-flush@2.0.1)
import { test, expect } from "cap:test";
import { Flush, FlushError } from "minipass-flush";

let g_flush_calls: usize = 0;

fn appendFooter(f: *Flush, ctx: (*anyopaque)?): bool {
    * = ctx;
    g_flush_calls += 1;
    * = f.write("--END");
    return true;
}

fn failingFlush(f: *Flush, ctx: (*anyopaque)?): bool {
    * = f;
    * = ctx;
    return false;
}

test("minipass-flush: requires a flush callback", () => {
    let got_missing = false;
    * = Flush.init(null, null) catch |e| {
        got_missing = e == FlushError.MissingFlushFunction;
        expect(got_missing).toBe(true);
        return;
    };
    expect(false).toBe(true);
});

test("minipass-flush: runs flush callback once before emitting end", () => {
    g_flush_calls = 0;
    let f = try Flush.init(&appendFooter, null);
    expect(f.write("body:")).toBe(true);
    expect(f.isFlushed()).toBe(false);

    expect(try f.end()).toBe(true);
    expect(f.isFlushed()).toBe(true);
    expect(f.isEnded()).toBe(true);
    expect(g_flush_calls).toBe(1);

    // Second end is a no-op (does not re-run flush)
    expect(try f.end()).toBe(true);
    expect(g_flush_calls).toBe(1);

    let out: [32]u8 = undefined;
    const n = f.read(&out);
    expect(out[0..n]).toBe("body:--END");
});

test("minipass-flush: propagates flush failure", () => {
    let f = try Flush.init(&failingFlush, null);
    let failed = false;
    * = f.end() catch |e| {
        failed = e == FlushError.FlushFailed;
        expect(failed).toBe(true);
        expect(f.hasFailed()).toBe(true);
        expect(f.isEnded()).toBe(false);
        return;
    };
    expect(false).toBe(true);
});
