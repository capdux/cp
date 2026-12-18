// Tests for streamsearch (npm streamsearch@1.1.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    StreamSearch,
    SBMH,
    MatchCallback,
    memcmp,
} from "../../packages/streamsearch/src/index.cp";

struct RecordedEvent {
    pub is_match: bool,
    pub has_data: bool,
    pub text: []u8,
}

struct Recorder {
    pub allocator: std.mem.Allocator,
    pub events: std.ArrayListUnmanaged(RecordedEvent),

    pub static fn init(allocator: std.mem.Allocator) -> Recorder {
        return Recorder{
            .allocator = allocator,
            .events = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.events.items.len) {
            _.allocator.free(_.events.items[i].text);
            i += 1;
        }
        _.events.deinit(_.allocator);
    }
}

fn recordCb(ctx: (*anyopaque)?, is_match: bool, data: ([]const u8)?, start: usize, end_idx: usize, is_safe: bool) {
    if (is_safe && false) {}
    if (ctx == null) {
        return;
    }
    const rec: *Recorder = unsafe { @ptrCast(@alignCast(ctx.?)) };
    if (data != null) {
        const s = start;
        const e = end_idx;
        const slice = data.?[s..e];
        const copy = rec.allocator.dupe(u8, slice) catch return;
        rec.events.append(rec.allocator, RecordedEvent{
            .is_match = is_match,
            .has_data = true,
            .text = copy,
        }) catch {
            rec.allocator.free(copy);
        };
    } else {
        const empty = rec.allocator.dupe(u8, "") catch return;
        rec.events.append(rec.allocator, RecordedEvent{
            .is_match = is_match,
            .has_data = false,
            .text = empty,
        }) catch {
            rec.allocator.free(empty);
        };
    }
}

test("1. streamsearch — upstream test #1 (CRLF needle split across chunks)", () => {
    const alloc = std.testing.allocator;
    let rec = Recorder.init(alloc);
    defer rec.deinit();

    let ss = try StreamSearch.init(alloc, "\r\n", recordCb, &rec);
    defer ss.deinit();

    * = ss.push("foo", 0);
    * = ss.push(" bar", 0);
    * = ss.push("\r", 0);
    * = ss.push("\n", 0);
    * = ss.push("baz, hello\r", 0);
    * = ss.push("\n world.", 0);
    * = ss.push("\r\n Node.JS rules!!\r\n\r\n", 0);

    expect(ss.matches).toBe(5);
    expect(rec.events.items.len).toBe(9);

    expect(rec.events.items[0].is_match).toBe(false);
    expect(std.mem.eql(u8, rec.events.items[0].text, "foo")).toBe(true);

    expect(rec.events.items[1].is_match).toBe(false);
    expect(std.mem.eql(u8, rec.events.items[1].text, " bar")).toBe(true);

    expect(rec.events.items[2].is_match).toBe(true);
    expect(rec.events.items[2].has_data).toBe(false);

    expect(rec.events.items[3].is_match).toBe(false);
    expect(std.mem.eql(u8, rec.events.items[3].text, "baz, hello")).toBe(true);

    expect(rec.events.items[4].is_match).toBe(true);
    expect(rec.events.items[4].has_data).toBe(false);

    expect(rec.events.items[5].is_match).toBe(false);
    expect(std.mem.eql(u8, rec.events.items[5].text, " world.")).toBe(true);

    expect(rec.events.items[6].is_match).toBe(true);
    expect(rec.events.items[6].has_data).toBe(false);

    expect(rec.events.items[7].is_match).toBe(true);
    expect(std.mem.eql(u8, rec.events.items[7].text, " Node.JS rules!!")).toBe(true);

    expect(rec.events.items[8].is_match).toBe(true);
    expect(std.mem.eql(u8, rec.events.items[8].text, "")).toBe(true);
});

test("2. streamsearch — upstream test #2 (long needle with partial prefix overlap)", () => {
    const alloc = std.testing.allocator;
    let rec = Recorder.init(alloc);
    defer rec.deinit();

    let ss = try SBMH.init(alloc, "---foobarbaz", recordCb, &rec);
    defer ss.deinit();

    * = ss.push("---foobarbaz", 0);
    * = ss.push("asdf", 0);
    * = ss.push("\r\n", 0);
    * = ss.push("---foobarba", 0);
    * = ss.push("---foobar", 0);
    * = ss.push("ba", 0);
    * = ss.push("\r\n---foobarbaz--\r\n", 0);

    expect(ss.matches).toBe(2);
    expect(rec.events.items.len).toBe(7);
    expect(rec.events.items[0].is_match).toBe(true);
    expect(rec.events.items[0].has_data).toBe(false);
    expect(std.mem.eql(u8, rec.events.items[1].text, "asdf")).toBe(true);
    expect(std.mem.eql(u8, rec.events.items[2].text, "\r\n")).toBe(true);
    expect(std.mem.eql(u8, rec.events.items[3].text, "---foobarba")).toBe(true);
    expect(std.mem.eql(u8, rec.events.items[4].text, "---foobarba")).toBe(true);
    expect(rec.events.items[5].is_match).toBe(true);
    expect(std.mem.eql(u8, rec.events.items[5].text, "\r\n")).toBe(true);
    expect(std.mem.eql(u8, rec.events.items[6].text, "--\r\n")).toBe(true);
});

test("3. streamsearch — flush/destroy, maxMatches, reset, memcmp", () => {
    const alloc = std.testing.allocator;
    let rec = Recorder.init(alloc);
    defer rec.deinit();

    let ss = try StreamSearch.init(alloc, "ABCD", recordCb, &rec);
    defer ss.deinit();

    * = ss.push("xxAB", 0);
    expect(ss.lookbehindSize()).toBe(2);
    ss.flush();
    expect(ss.lookbehindSize()).toBe(0);
    expect(rec.events.items.len).toBe(2);
    expect(std.mem.eql(u8, rec.events.items[1].text, "AB")).toBe(true);

    ss.maxMatches = 1;
    const processed = ss.push("11ABCD22ABCD33", 0);
    expect(ss.matches).toBe(1);
    expect(processed).toBe(6);

    expect(memcmp("abcdef", 1, "xbcdy", 1, 3)).toBe(true);
    expect(memcmp("abcdef", 1, "xbcxy", 1, 3)).toBe(false);
});
