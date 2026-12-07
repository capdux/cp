// Tests for auto-bind (npm/auto-bind@5.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { Pattern, Options, PropertyDesc, shouldBind, autoBind, autoBindReact } from "auto-bind";

test("auto-bind: default binding excludes constructor and non-functions", () => {
    const alloc = std.testing.allocator;
    const props: [5]PropertyDesc = [
        PropertyDesc { name: "constructor", is_function: true },
        PropertyDesc { name: "onClick", is_function: true },
        PropertyDesc { name: "state", is_function: false },
        PropertyDesc { name: "handleSubmit", is_function: true },
        PropertyDesc { name: "onClick", is_function: true },
    ];
    const bound = try autoBind(alloc, &props, Options {});
    defer alloc.free(bound);
    expect(bound.len).toBe(2);
    expect(std.mem.eql(u8, bound[0], "onClick")).toBe(true);
    expect(std.mem.eql(u8, bound[1], "handleSubmit")).toBe(true);
});

test("auto-bind: include and exclude pattern filtering", () => {
    const alloc = std.testing.allocator;
    const props: [4]PropertyDesc = [
        PropertyDesc { name: "onClick" },
        PropertyDesc { name: "onHover" },
        PropertyDesc { name: "render" },
        PropertyDesc { name: "_internal" },
    ];
    const inc: [1]Pattern = [Pattern.prefix("on")];
    const bound_inc = try autoBind(alloc, &props, Options { include: &inc });
    defer alloc.free(bound_inc);
    expect(bound_inc.len).toBe(2);
    expect(std.mem.eql(u8, bound_inc[0], "onClick")).toBe(true);
    expect(std.mem.eql(u8, bound_inc[1], "onHover")).toBe(true);

    const exc: [2]Pattern = [Pattern.prefix("_"), Pattern.exact("render")];
    const bound_exc = try autoBind(alloc, &props, Options { exclude: &exc });
    defer alloc.free(bound_exc);
    expect(bound_exc.len).toBe(2);
    expect(shouldBind("constructor", Options {})).toBe(false);
});

test("auto-bind: autoBindReact excludes React lifecycle methods", () => {
    const alloc = std.testing.allocator;
    const props: [6]PropertyDesc = [
        PropertyDesc { name: "constructor" },
        PropertyDesc { name: "componentDidMount" },
        PropertyDesc { name: "render" },
        PropertyDesc { name: "setState" },
        PropertyDesc { name: "handleClick" },
        PropertyDesc { name: "customSkip" },
    ];
    const exc: [1]Pattern = [Pattern.exact("customSkip")];
    const bound = try autoBindReact(alloc, &props, Options { exclude: &exc });
    defer alloc.free(bound);
    expect(bound.len).toBe(1);
    expect(std.mem.eql(u8, bound[0], "handleClick")).toBe(true);
});
