// Unit tests for packages/hast-util-parse-selector (1:1 port of npm hast-util-parse-selector@4.0.0)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    parseSelector,
    parseSelectorDefault,
} from "../../packages/hast-util-parse-selector/src/index.cp";

test("1. hast-util-parse-selector — default tagName, empty & null selectors", () => {
    const alloc = std.heap.page_allocator;

    let e1 = parseSelector(alloc, null, null)?;
    defer e1.deinit();
    expect(std.mem.eql(u8, e1.type_name, "element")).toBe(true);
    expect(std.mem.eql(u8, e1.tag_name, "div")).toBe(true);
    expect(e1.properties.id == null).toBe(true);
    expect(e1.properties.classCount()).toEqual(0);
    expect(e1.children.len).toEqual(0);

    let e2 = parseSelector(alloc, "", "g")?;
    defer e2.deinit();
    expect(std.mem.eql(u8, e2.tag_name, "g")).toBe(true);

    let e3 = parseSelector(alloc, ".foo", "span")?;
    defer e3.deinit();
    expect(std.mem.eql(u8, e3.tag_name, "span")).toBe(true);
    expect(e3.properties.classCount()).toEqual(1);
    expect(e3.properties.hasClass("foo")).toBe(true);
});

test("2. hast-util-parse-selector — tag, id, multiple classes & interleaved order", () => {
    const alloc = std.heap.page_allocator;

    let e1 = parseSelectorDefault(alloc, "section#main.card.card-lg.active")?;
    defer e1.deinit();
    expect(std.mem.eql(u8, e1.tag_name, "section")).toBe(true);
    expect(std.mem.eql(u8, e1.properties.id ?? "", "main")).toBe(true);
    expect(e1.properties.classCount()).toEqual(3);
    expect(std.mem.eql(u8, e1.properties.class_name[0], "card")).toBe(true);
    expect(std.mem.eql(u8, e1.properties.class_name[1], "card-lg")).toBe(true);
    expect(std.mem.eql(u8, e1.properties.class_name[2], "active")).toBe(true);

    // Multiple IDs: upstream uses the LAST ID found
    let e2 = parseSelectorDefault(alloc, "foo#bar.baz#qux.quux")?;
    defer e2.deinit();
    expect(std.mem.eql(u8, e2.tag_name, "foo")).toBe(true);
    expect(std.mem.eql(u8, e2.properties.id ?? "", "qux")).toBe(true);
    expect(e2.properties.classCount()).toEqual(2);
    expect(std.mem.eql(u8, e2.properties.class_name[0], "baz")).toBe(true);
    expect(std.mem.eql(u8, e2.properties.class_name[1], "quux")).toBe(true);
});

test("3. hast-util-parse-selector — edge cases: leading/trailing/repeated delimiters & tag-only", () => {
    const alloc = std.heap.page_allocator;

    let e1 = parseSelector(alloc, "article", "section")?;
    defer e1.deinit();
    expect(std.mem.eql(u8, e1.tag_name, "article")).toBe(true);
    expect(e1.properties.id == null).toBe(true);
    expect(e1.properties.classCount()).toEqual(0);

    let e2 = parseSelectorDefault(alloc, "#only-id")?;
    defer e2.deinit();
    expect(std.mem.eql(u8, e2.tag_name, "div")).toBe(true);
    expect(std.mem.eql(u8, e2.properties.id ?? "", "only-id")).toBe(true);

    let e3 = parseSelectorDefault(alloc, "..alpha##beta#gamma.")?;
    defer e3.deinit();
    expect(std.mem.eql(u8, e3.tag_name, "div")).toBe(true);
    expect(std.mem.eql(u8, e3.properties.id ?? "", "gamma")).toBe(true);
    expect(e3.properties.classCount()).toEqual(1);
    expect(e3.properties.hasClass("alpha")).toBe(true);
});
