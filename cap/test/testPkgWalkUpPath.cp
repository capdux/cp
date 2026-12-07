// Tests for walk-up-path (npm walk-up-path@4.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import { walkUp } from "../../packages/walk-up-path/src/index.cp";

test("1. walk-up-path — walks absolute POSIX path to root", () => {
    let iter = walkUp("/a/b/c/d");
    expect(std.mem.eql(u8, iter.next() ?? "", "/a/b/c/d")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/a/b/c")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/a/b")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/a")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/")).toBe(true);
    expect(iter.next() == null).toBe(true);
    expect(iter.next() == null).toBe(true);
});

test("2. walk-up-path — root path yields only root", () => {
    let iter = walkUp("/");
    expect(std.mem.eql(u8, iter.next() ?? "", "/")).toBe(true);
    expect(iter.next() == null).toBe(true);
});

test("3. walk-up-path — normalizes dots, double dots, and trailing slashes", () => {
    let iter = walkUp("/home/user/proj/./sub/../pkg/src/");
    expect(std.mem.eql(u8, iter.next() ?? "", "/home/user/proj/pkg/src")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/home/user/proj/pkg")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/home/user/proj")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/home/user")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/home")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/")).toBe(true);
    expect(iter.next() == null).toBe(true);
});

test("4. walk-up-path — Windows drive path walks up to drive root", () => {
    let iter = walkUp("C:\\foo\\bar\\baz");
    expect(std.mem.eql(u8, iter.next() ?? "", "C:\\foo\\bar\\baz")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "C:\\foo\\bar")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "C:\\foo")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "C:\\")).toBe(true);
    expect(iter.next() == null).toBe(true);
});
