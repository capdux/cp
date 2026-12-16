import { test, expect } from "cap:test";

pub const WriteFn = *const fn (usize, []const u8) bool;
const WriteFn2 = WriteFn;

fn sampleWrite(ctx: usize, data: []const u8): bool {
    return ctx > 0 && data.len > 0;
}

pub fn invokeParam(cb: WriteFn, ctx: usize, data: []const u8): bool {
    return cb(ctx, data);
}

pub fn invokeChained(cb: WriteFn2, ctx: usize, data: []const u8): bool {
    return cb(ctx, data);
}

class Writer {
    cb: WriteFn;
    ctx: usize;

    pub fn write(data: []const u8): bool {
        return _.cb(_.ctx, data);
    }
}

fn doubleVal(x: i32): i32 {
    return x * 2;
}

test("fnptr alias call: param, field, chained, local", () => {
    let payload: []const u8 = "hello";
    let empty: []const u8 = "";

    expect(invokeParam(&sampleWrite, 1, payload)).toBe(true);
    expect(invokeParam(&sampleWrite, 0, payload)).toBe(false);
    expect(invokeParam(&sampleWrite, 1, empty)).toBe(false);

    expect(invokeChained(&sampleWrite, 42, payload)).toBe(true);

    let w = Writer { cb: &sampleWrite, ctx: 7 };
    expect(w.write(payload)).toBe(true);
    expect(w.cb(w.ctx, payload)).toBe(true);
    expect(w.cb(0, payload)).toBe(false);

    const LocalFn = *const fn (i32) i32;
    let f: LocalFn = &doubleVal;
    expect(f(21)).toBe(42);
});
