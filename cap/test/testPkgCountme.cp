// Tests for countme (crates.io/countme@3.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Count,
    Counts,
    AllCounts,
    enable,
    isEnabled,
    get,
    getAll,
    get_all,
    reset,
    resetType,
    clear,
} from "countme";

struct Widget {
    id: u32,
    _c: Count(Widget),

    pub static fn new(id: u32) -> Widget {
        return Widget {
            id: id,
            _c: Count(Widget).new(),
        };
    }

    pub fn deinit(*_) {
        _._c.deinit();
    }
}

struct Gadget {
    _c: Count(Gadget),

    pub static fn default() -> Gadget {
        return Gadget {
            _c: Count(Gadget).default(),
        };
    }

    pub fn clone() -> Gadget {
        return Gadget {
            _c: _._c.clone(),
        };
    }

    pub fn deinit(*_) {
        _._c.deinit();
    }
}

test("countme: disabled by default and no-op when disabled", () => {
    clear();
    enable(false);
    expect(isEnabled()).toBe(false);

    let w = Widget.new(1);
    w.deinit();

    const c = get(Widget);
    expect(c.isZero()).toBe(true);
});

test("countme: live, max_live, total tracking and clone", () => {
    clear();
    enable(true);
    expect(isEnabled()).toBe(true);

    let w1 = Widget.new(1);
    let w2 = Widget.new(2);
    let w3 = Widget.new(3);
    w1.deinit();

    const c1 = get(Widget);
    expect(c1.live).toBe(2);
    expect(c1.max_live).toBe(3);
    expect(c1.total).toBe(3);

    let w4 = Widget.new(4);
    let w5 = Widget.new(5);
    const c2 = get(Widget);
    expect(c2.live).toBe(4);
    expect(c2.max_live).toBe(4);
    expect(c2.total).toBe(5);

    w2.deinit();
    w3.deinit();
    w4.deinit();
    w5.deinit();

    const c3 = get(Widget);
    expect(c3.live).toBe(0);
    expect(c3.max_live).toBe(4);
    expect(c3.total).toBe(5);

    let g1 = Gadget.default();
    let g2 = g1.clone();
    expect(get(Gadget).live).toBe(2);
    g1.deinit();
    g2.deinit();
    expect(get(Gadget).live).toBe(0);
    expect(get(Gadget).total).toBe(2);
});

test("countme: get_all formatting and reset", () => {
    const alloc = std.testing.allocator;
    clear();
    enable(true);

    let empty = try get_all(alloc);
    defer empty.deinit();
    const empty_txt = try empty.toString(alloc);
    defer alloc.free(empty_txt);
    expect(std.mem.eql(u8, empty_txt, "all counts are zero\n")).toBe(true);

    let w = Widget.new(10);
    let g = Gadget.default();
    w.deinit();

    let all = try getAll(alloc);
    defer all.deinit();
    expect(all.len()).toBe(2);

    const rendered = try all.toString(alloc);
    defer alloc.free(rendered);
    expect(std.mem.indexOf(u8, rendered, "Widget") != null).toBe(true);
    expect(std.mem.indexOf(u8, rendered, "Gadget") != null).toBe(true);
    expect(std.mem.indexOf(u8, rendered, "max_live") != null).toBe(true);

    resetType(Widget);
    expect(get(Widget).isZero()).toBe(true);
    expect(get(Gadget).live).toBe(1);

    reset();
    expect(get(Gadget).isZero()).toBe(true);
    g.deinit();
    expect(get(Gadget).live).toBe(0);
});
