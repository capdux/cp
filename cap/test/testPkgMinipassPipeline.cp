// Tests for minipass-pipeline (npm/minipass-pipeline@3.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { toUpperByte } from "cap:ascii";
import { Stage, Pipeline } from "minipass-pipeline";

fn toUpperTransform(in_data: []const u8, out: []u8): usize {
    for (i of 0..in_data.len) {
        out[i] = toUpperByte(in_data[i]);
    }
    return in_data.len;
}

fn wrapBracketsTransform(in_data: []const u8, out: []u8): usize {
    out[0] = '[';
    for (i of 0..in_data.len) {
        out[i + 1] = in_data[i];
    }
    out[in_data.len + 1] = ']';
    return in_data.len + 2;
}

test("minipass-pipeline: push/unshift multi-stage transforms", () => {
    const alloc = std.testing.allocator;
    let p = Pipeline.init(alloc);
    defer p.deinit();

    let s_upper = Stage.init(&toUpperTransform);
    let s_wrap = Stage.init(&wrapBracketsTransform);

    try p.push(&s_wrap);
    try p.unshift(&s_upper);
    expect(p.stageCount()).toBe(2);

    expect(p.write("hello")).toBe(true);
    expect(p.end(null)).toBe(true);
    expect(p.isEnded()).toBe(true);

    let out: [32]u8 = undefined;
    const n = p.read(&out);
    expect(out[0..n]).toBe("[HELLO]");
});

test("minipass-pipeline: pause, resumeFlow, and destroy", () => {
    const alloc = std.testing.allocator;
    let p = Pipeline.init(alloc);
    defer p.deinit();

    let s_pass = Stage.init(null);
    try p.push(&s_pass);

    p.pause();
    expect(p.isPaused()).toBe(true);
    expect(p.write("abc")).toBe(true);

    let out: [16]u8 = undefined;
    expect(p.read(&out)).toBe(0);

    p.resumeFlow();
    expect(p.isPaused()).toBe(false);
    const n = p.read(&out);
    expect(out[0..n]).toBe("abc");

    p.destroy();
    expect(p.isDestroyed()).toBe(true);
    expect(p.write("nope")).toBe(false);
});
