// Source: cp/cap/test/test_har_aria_stdlib_deep.cp
// Deep Production Test Suite for Shared Stdlib: cap:http/har & cap:cdp/aria

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { HarRecordOptions, HarEntry, HarRecorder } from "cap:http/har";
import { AriaRoleNode, AriaSnapshot } from "cap:cdp/aria";

fn testHarRecorderDeep()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();
    {
        let rec = HarRecorder.init(alloc, HarRecordOptions{
            url_glob: "https://api.example.com/*",
            creator_name: "Cap-Stdlib-Test",
            creator_version: "1.2",
        });
        const ok1 = rec.recordEntry(HarEntry{
            method: "GET",
            url: "https://api.example.com/v1/users",
            status: 200,
            status_text: "OK",
            mime_type: "application/json",
            response_body: "{\"ok\":true}",
            body_size: 11,
            time_ms: 12.5,
        })?;
        expect_eq(ok1, true);

        const skipped = rec.recordEntry(HarEntry{
            method: "GET",
            url: "https://cdn.other.org/logo.png",
            status: 200,
        })?;
        expect_eq(skipped, false);
        expect_eq(rec.entryCount(), 1 as usize);

        const json_bytes = rec.toJson(alloc)?;
        expect_eq(std.mem.indexOf(u8, json_bytes, "\"version\":\"1.2\"") != null, true);
        expect_eq(std.mem.indexOf(u8, json_bytes, "\"Cap-Stdlib-Test\"") != null, true);
        expect_eq(std.mem.indexOf(u8, json_bytes, "https://api.example.com/v1/users") != null, true);
        alloc.free(json_bytes);
        rec.deinit();
    }
    expect_eq(gpa.deinit() == .ok, true);
}

fn testAriaSnapshotDeep()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();
    {
        let snap = AriaSnapshot.init(alloc);
        snap.addFromCdpAxNodeJson("{\"nodeId\":\"1\",\"ignored\":false,\"backendDOMNodeId\":42,\"role\":{\"value\":\"heading\"},\"name\":{\"value\":\"Dashboard\"}}")?;
        snap.addFromCdpAxNodeJson("{\"nodeId\":\"2\",\"ignored\":true,\"role\":{\"value\":\"none\"}}")?;
        snap.addNode(AriaRoleNode{
            role: "button",
            name: "Deploy",
            level: 1,
            backend_dom_node_id: 43,
        })?;
        expect_eq(snap.count(), 2 as usize);

        const found = snap.findByRoleAndName("heading", "Dashboard");
        expect_eq(found != null, true);
        expect_eq(found.?.backend_dom_node_id, 42 as i64);

        const yaml = snap.toYamlString(alloc)?;
        expect_eq(std.mem.indexOf(u8, yaml, "- heading \"Dashboard\"") != null, true);
        expect_eq(std.mem.indexOf(u8, yaml, "  - button \"Deploy\"") != null, true);
        alloc.free(yaml);
        snap.deinit();
    }
    expect_eq(gpa.deinit() == .ok, true);
}

fn main() {
    test("1. Shared cap:http/har W3C HAR 1.2 Recorder & Glob Filter", () => {
        testHarRecorderDeep() catch |e| {
            std.debug.print("HAR test failed: {any}\n", .{e});
            expect_eq(false, true);
        };
    });
    test("2. Shared cap:cdp/aria AXNode Parsing & YAML Snapshot", () => {
        testAriaSnapshotDeep() catch |e| {
            std.debug.print("ARIA test failed: {any}\n", .{e});
            expect_eq(false, true);
        };
    });
}
