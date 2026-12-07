// Tests for load-json-file (npm/load-json-file@7.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { writeFileSync, remove } from "cap:fs";
import { LoadJsonOptions, loadJsonFileSync, loadJsonFile, parseJsonBuffer } from "load-json-file";

fn trimLeadingComment(src: []const u8): []const u8 {
    if (std.mem.startsWith(u8, src, "/*hdr*/")) {
        return src[7..];
    }
    return src;
}

test("load-json-file: reads plain JSON and strips UTF-8 BOM", () => {
    const alloc = std.testing.allocator;
    const path = "/tmp/cp_test_load_json_file_bom.json";
    writeFileSync(path, "\xEF\xBB\xBF{\"foo\":true,\"n\":42}");
    defer remove(path);

    let val = try loadJsonFileSync(alloc, path, LoadJsonOptions{});
    defer val.deinit(alloc);
    expect(val.tag == .Object).toBe(true);
    expect(val.get("foo").?.asBool().? == true).toBe(true);
    expect(val.get("n").?.asFloat().? == 42.0).toBe(true);
});

test("load-json-file: beforeParse hook & loadJsonFile alias & missing file", () => {
    const alloc = std.testing.allocator;
    const path = "/tmp/cp_test_load_json_file_hook.json";
    writeFileSync(path, "/*hdr*/{\"ok\":\"yes\"}");
    defer remove(path);

    let val = try loadJsonFile(alloc, path, LoadJsonOptions{ beforeParse: &trimLeadingComment });
    defer val.deinit(alloc);
    expect(std.mem.eql(u8, val.get("ok").?.asString().?, "yes")).toBe(true);

    let bufVal = try parseJsonBuffer(alloc, "\xEF\xBB\xBF[1,2,3]", LoadJsonOptions{});
    defer bufVal.deinit(alloc);
    expect(bufVal.tag == .Array).toBe(true);
    expect(bufVal.items().len == 3).toBe(true);

    const missing = loadJsonFileSync(alloc, "/tmp/cp_nonexistent_load_json_99999.json", LoadJsonOptions{});
    expect(std.meta.isError(missing)).toBe(true);
});
