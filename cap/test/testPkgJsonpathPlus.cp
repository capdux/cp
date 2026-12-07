// Tests for jsonpath-plus (npm/jsonpath-plus@11.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    JSONPath,
    JSONPathOptions,
    JSONPathError,
    ResultType,
    toPathString,
    toPointer,
    fromPointer,
} from "jsonpath-plus";

const STORE_JSON =
    "{" ++
    "  \"store\": {" ++
    "    \"book\": [" ++
    "      {\"category\": \"reference\", \"author\": \"Nigel Rees\", \"title\": \"Sayings\", \"price\": 8.95}," ++
    "      {\"category\": \"fiction\", \"author\": \"Evelyn Waugh\", \"title\": \"Sword of Honour\", \"price\": 12.99}," ++
    "      {\"category\": \"fiction\", \"author\": \"Herman Melville\", \"title\": \"Moby Dick\", \"isbn\": \"0-553\", \"price\": 8.99}," ++
    "      {\"category\": \"fiction\", \"author\": \"J. R. R. Tolkien\", \"title\": \"The Lord of the Rings\", \"isbn\": \"0-395\", \"price\": 22.99}" ++
    "    ]," ++
    "    \"bicycle\": {\"color\": \"red\", \"price\": 19.95}" ++
    "  }" ++
    "}";

test("jsonpath-plus: child, wildcard, recursive descent, slice, union", () => {
    const alloc = std.testing.allocator;

    // All authors of all books
    let r1 = try JSONPath.eval(alloc, "$.store.book[*].author", STORE_JSON);
    defer r1.deinit();
    expect(r1.len()).toBe(4);
    expect(std.mem.eql(u8, r1.valueAt(0).string, "Nigel Rees")).toBe(true);
    expect(std.mem.eql(u8, r1.pathAt(0), "$['store']['book'][0]['author']")).toBe(true);
    expect(std.mem.eql(u8, r1.pointerAt(0), "/store/book/0/author")).toBe(true);

    // Recursive descent: all prices
    let r2 = try JSONPath.eval(alloc, "$..price", STORE_JSON);
    defer r2.deinit();
    expect(r2.len()).toBe(5);

    // Slice: first 2 books
    let r3 = try JSONPath.eval(alloc, "$..book[:2].title", STORE_JSON);
    defer r3.deinit();
    expect(r3.len()).toBe(2);
    expect(std.mem.eql(u8, r3.valueAt(1).string, "Sword of Honour")).toBe(true);

    // Union: 0 and 2
    let r4 = try JSONPath.eval(alloc, "$.store.book[0,2].title", STORE_JSON);
    defer r4.deinit();
    expect(r4.len()).toBe(2);
    expect(std.mem.eql(u8, r4.valueAt(1).string, "Moby Dick")).toBe(true);
});

test("jsonpath-plus: filters, safe script index, string methods, and sandbox", () => {
    const alloc = std.testing.allocator;

    // Filter books cheaper than 10
    let r1 = try JSONPath.eval(alloc, "$..book[?(@.price < 10)].title", STORE_JSON);
    defer r1.deinit();
    expect(r1.len()).toBe(2);
    expect(std.mem.eql(u8, r1.valueAt(0).string, "Sayings")).toBe(true);
    expect(std.mem.eql(u8, r1.valueAt(1).string, "Moby Dick")).toBe(true);

    // Filter with string method + logical &&
    let r2 = try JSONPath.eval(alloc, "$..book[?(@.category === 'fiction' && @.title.includes('Lord'))].author", STORE_JSON);
    defer r2.deinit();
    expect(r2.len()).toBe(1);
    expect(std.mem.eql(u8, r2.valueAt(0).string, "J. R. R. Tolkien")).toBe(true);

    // Script expression: last book via (@.length - 1)
    let r3 = try JSONPath.eval(alloc, "$.store.book[(@.length - 1)].title", STORE_JSON);
    defer r3.deinit();
    expect(r3.len()).toBe(1);
    expect(std.mem.eql(u8, r3.valueAt(0).string, "The Lord of the Rings")).toBe(true);

    // Sandbox variable
    let sb: std.StringHashMapUnmanaged(std.json.Value) = .{};
    defer sb.deinit(alloc);
    try sb.put(alloc, "maxPrice", .{ .float = 10.0 });
    let r4 = try JSONPath.queryJsonString(alloc, STORE_JSON, JSONPathOptions {
        path: "$.store.book[?(@.price < maxPrice)].title",
        sandbox: &sb,
    });
    defer r4.deinit();
    expect(r4.len()).toBe(2);
});

test("jsonpath-plus: parent (^), property name (~), type selectors, flatten, and JSON Pointer", () => {
    const alloc = std.testing.allocator;

    // Property names of store (~)
    let r1 = try JSONPath.eval(alloc, "$.store.*~", STORE_JSON);
    defer r1.deinit();
    expect(r1.len()).toBe(2);

    // Parent selector (^): parent of isbn -> book object -> title
    let r2 = try JSONPath.eval(alloc, "$..isbn^.title", STORE_JSON);
    defer r2.deinit();
    expect(r2.len()).toBe(2);
    expect(std.mem.eql(u8, r2.valueAt(0).string, "Moby Dick")).toBe(true);

    // Type selector: @number()
    let r3 = try JSONPath.eval(alloc, "$.store.bicycle.*.@number()", STORE_JSON);
    defer r3.deinit();
    expect(r3.len()).toBe(1);
    expect(r3.valueAt(0).float == 19.95).toBe(true);

    // JSON Pointer roundtrip with ~ and / escaping
    const segs: [4][]const u8 = ["$", "a/b", "c~d", "0"];
    const ptr = try toPointer(alloc, &segs);
    defer alloc.free(ptr);
    expect(std.mem.eql(u8, ptr, "/a~1b/c~0d/0")).toBe(true);

    const back = try fromPointer(alloc, ptr);
    defer {
        for (s of back) alloc.free(s);
        alloc.free(back);
    }
    expect(back.len).toBe(4);
    expect(std.mem.eql(u8, back[1], "a/b")).toBe(true);
    expect(std.mem.eql(u8, back[2], "c~d")).toBe(true);

    // Blocked prototype property in SafeScript
    const blocked = JSONPath.eval(alloc, "$.store.book[?(@.__proto__)]", STORE_JSON);
    expect(blocked == JSONPathError.BlockedProperty).toBe(true);
});
