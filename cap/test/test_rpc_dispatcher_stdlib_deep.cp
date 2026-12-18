// Source: cp/cap/test/test_rpc_dispatcher_stdlib_deep.cp
// Production Deep Verification Suite for lib/rpc/dispatcher.cp (cap:rpc/dispatcher)
// Covers:
//   1. GuidObjectRegistry: registerObject, DuplicateGuid guard, findObject, nextGuid, adopt
//   2. Parent-child cascading release: disposeChildren (keep parent) & disposeObject (post-order cascade)
//   3. ChannelWireCodec: zero-alloc stack-buffer & low-alloc heap encode/parse for
//      Command, Event, Create, Dispose, Response (result & error), BufferTooSmall & ProtocolError
//   4. 16-lane SIMD JSON field extraction & DebugAllocator zero-leak verification

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    DispatcherError,
    ObjectHandleMeta,
    ChannelMessageKind,
    ChannelFrame,
    GuidObjectRegistry,
    ChannelWireCodec,
} from "cap:rpc/dispatcher";
import { GuidObjectRegistry as RpcGuidRegistry } from "cap:rpc";

fn main() {
    test("RpcDispatcherStdlib: GuidObjectRegistry registration, duplicate guard, adopt and cascading dispose", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        const alloc = gpa.allocator();

        {
            let reg = GuidObjectRegistry.init(alloc);
            defer reg.deinit();

            // Register hierarchy: root -> ctx@1 -> page@1 -> frame@1 -> loc@1
            //                          -> ctx@2
            const root_meta = reg.registerObject("root@0", "Root", "") catch unreachable;
            expect_eq(std.mem.eql(u8, root_meta.guid, "root@0"), true);
            expect_eq(std.mem.eql(u8, root_meta.type_name, "Root"), true);
            expect_eq(root_meta.disposed, false);

            // Duplicate GUID must fail with DuplicateGuid
            let dup_caught = false;
            const dup_res = reg.registerObject("root@0", "Root", "") catch |e| blk: {
                dup_caught = (e == DispatcherError.DuplicateGuid);
                break :blk ObjectHandleMeta{};
            };
            * = dup_res;
            expect_eq(dup_caught, true);

            let gbuf: [64]u8 = undefined;
            const g1 = reg.nextGuid("ctx", &gbuf) catch unreachable;
            expect_eq(std.mem.eql(u8, g1, "ctx@1"), true);

            * = reg.registerObject("ctx@1", "BrowserContext", "root@0") catch unreachable;
            * = reg.registerObject("ctx@2", "BrowserContext", "root@0") catch unreachable;
            * = reg.registerObject("page@1", "Page", "ctx@1") catch unreachable;
            * = reg.registerObject("frame@1", "Frame", "page@1") catch unreachable;
            * = reg.registerObject("loc@1", "Locator", "frame@1") catch unreachable;

            expect_eq(reg.activeCount(), 6);
            expect_eq(reg.childCount("root@0"), 2);
            expect_eq(reg.childCount("ctx@1"), 1);

            if (found := reg.findObject("page@1")) {
                expect_eq(std.mem.eql(u8, found.type_name, "Page"), true);
                expect_eq(std.mem.eql(u8, found.parent_guid, "ctx@1"), true);
            } else {
                expect_eq(true, false);
            }

            // Adopt page@1 from ctx@1 into ctx@2
            expect_eq(reg.adopt("ctx@2", "page@1"), true);
            expect_eq(reg.childCount("ctx@1"), 0);
            expect_eq(reg.childCount("ctx@2"), 1);

            // disposeChildren("ctx@2") must release page@1 -> frame@1 -> loc@1 (3 nodes) while keeping ctx@2 alive
            const removed_children = reg.disposeChildren("ctx@2");
            expect_eq(removed_children, 3);
            expect_eq(reg.contains("ctx@2"), true);
            expect_eq(reg.contains("page@1"), false);
            expect_eq(reg.contains("frame@1"), false);
            expect_eq(reg.contains("loc@1"), false);
            expect_eq(reg.childCount("ctx@2"), 0);
            expect_eq(reg.activeCount(), 3);

            // disposeObject("root@0") must cascade to ctx@1, ctx@2, and root@0 (3 nodes)
            const removed_all = reg.disposeObject("root@0");
            expect_eq(removed_all, 3);
            expect_eq(reg.activeCount(), 0);
            expect_eq(reg.disposedCount(), 6);

            // Idempotent re-dispose returns 0
            expect_eq(reg.disposeObject("root@0"), 0);
        }

        expect_eq(gpa.deinit() == .ok, true);
    });

    test("RpcDispatcherStdlib: ChannelWireCodec zero-alloc stack buffer encode and parse", () => {
        let buf: [512]u8 = undefined;

        // 1. Command frame {id, guid, method, params}
        const cmd_wire = ChannelWireCodec.encodeCommandBuf(
            &buf,
            "42",
            "page@1",
            "goto",
            "{\"url\":\"https://example.com\",\"timeout\":5000}",
        ) catch unreachable;
        const cmd = ChannelWireCodec.parseFrame(cmd_wire) catch unreachable;
        expect_eq(cmd.kind == ChannelMessageKind.Command, true);
        expect_eq(std.mem.eql(u8, cmd.id_raw, "42"), true);
        expect_eq(std.mem.eql(u8, cmd.guid, "page@1"), true);
        expect_eq(std.mem.eql(u8, cmd.method, "goto"), true);
        expect_eq(ChannelWireCodec.extractInt(cmd.params_json, "timeout") orelse 0, 5000);

        // 2. Event frame {guid, event, params}
        const ev_wire = ChannelWireCodec.encodeEventBuf(
            &buf,
            "page@1",
            "console",
            "{\"type\":\"log\",\"text\":\"hello\"}",
        ) catch unreachable;
        const ev = ChannelWireCodec.parseFrame(ev_wire) catch unreachable;
        expect_eq(ev.kind == ChannelMessageKind.Event, true);
        expect_eq(std.mem.eql(u8, ev.guid, "page@1"), true);
        expect_eq(std.mem.eql(u8, ev.event, "console"), true);
        const ev_text = ChannelWireCodec.extractField(ev.params_json, "text", true) orelse "";
        expect_eq(std.mem.eql(u8, ev_text, "hello"), true);

        // 3. __create__ & __dispose__ lifecycle frames
        const cr_wire = ChannelWireCodec.encodeCreateBuf(
            &buf,
            "ctx@1",
            "page@2",
            "Page",
            "{\"viewport\":{\"width\":1280}}",
        ) catch unreachable;
        const cr = ChannelWireCodec.parseFrame(cr_wire) catch unreachable;
        expect_eq(cr.kind == ChannelMessageKind.Create, true);
        expect_eq(std.mem.eql(u8, cr.guid, "page@2"), true);
        expect_eq(std.mem.eql(u8, cr.type_name, "Page"), true);

        const dp_wire = ChannelWireCodec.encodeDisposeBuf(&buf, "page@2", "closed") catch unreachable;
        const dp = ChannelWireCodec.parseFrame(dp_wire) catch unreachable;
        expect_eq(dp.kind == ChannelMessageKind.Dispose, true);
        expect_eq(std.mem.eql(u8, dp.guid, "page@2"), true);

        // 4. Success & Error response frames
        const ok_wire = ChannelWireCodec.encodeResponseResultBuf(&buf, "42", "{\"ok\":true}") catch unreachable;
        const ok_resp = ChannelWireCodec.parseFrame(ok_wire) catch unreachable;
        expect_eq(ok_resp.kind == ChannelMessageKind.Response, true);
        expect_eq(std.mem.eql(u8, ok_resp.id_raw, "42"), true);
        expect_eq(ChannelWireCodec.extractBool(ok_resp.result_json, "ok") orelse false, true);

        const err_wire = ChannelWireCodec.encodeResponseErrorBuf(
            &buf,
            "43",
            -32001,
            "TargetClosedError",
            "Object \"page@9\" not found",
        ) catch unreachable;
        const err_resp = ChannelWireCodec.parseFrame(err_wire) catch unreachable;
        expect_eq(err_resp.kind == ChannelMessageKind.Response, true);
        expect_eq(std.mem.eql(u8, err_resp.id_raw, "43"), true);
        expect_eq(ChannelWireCodec.extractInt(err_resp.error_json, "code") orelse 0, -32001);

        // 5. BufferTooSmall & ProtocolError guards
        let tiny: [16]u8 = undefined;
        let too_small = false;
        const tiny_res = ChannelWireCodec.encodeCommandBuf(&tiny, "1", "page@1", "goto", "{}") catch |e| blk: {
            too_small = (e == DispatcherError.BufferTooSmall);
            break :blk "";
        };
        * = tiny_res;
        expect_eq(too_small, true);

        let proto_err = false;
        const bad_res = ChannelWireCodec.parseFrame("{\"foo\":\"bar\"}") catch |e| blk: {
            proto_err = (e == DispatcherError.ProtocolError);
            break :blk ChannelFrame{};
        };
        * = bad_res;
        expect_eq(proto_err, true);
    });

    test("RpcDispatcherStdlib: low-alloc codec and cap:rpc unified export zero-leak", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        const alloc = gpa.allocator();

        {
            // Verify unified export from cap:rpc
            let reg = RpcGuidRegistry.init(alloc);
            defer reg.deinit();
            * = reg.registerObject("agent@1", "Agent", "") catch unreachable;
            expect_eq(reg.activeCount(), 1);

            const cmd = ChannelWireCodec.encodeCommandAlloc(alloc, "7", "agent@1", "run", "{\"step\":1}") catch unreachable;
            defer alloc.free(cmd);
            expect_eq(std.mem.indexOf(u8, cmd, "\"method\":\"run\"") != null, true);

            const ev = ChannelWireCodec.encodeEventAlloc(alloc, "agent@1", "progress", "{\"pct\":50}") catch unreachable;
            defer alloc.free(ev);
            expect_eq(std.mem.indexOf(u8, ev, "\"event\":\"progress\"") != null, true);

            const ok = ChannelWireCodec.encodeResponseResultAlloc(alloc, "7", "{\"done\":true}") catch unreachable;
            defer alloc.free(ok);
            expect_eq(std.mem.indexOf(u8, ok, "\"result\":{\"done\":true}") != null, true);

            const err_f = ChannelWireCodec.encodeResponseErrorAlloc(alloc, "8", -32601, "MethodNotFound", "missing") catch unreachable;
            defer alloc.free(err_f);
            expect_eq(std.mem.indexOf(u8, err_f, "\"code\":-32601") != null, true);

            const spliced = ChannelWireCodec.spliceResponseIdAlloc(alloc, "9", "{\"result\":{\"v\":1}}") catch unreachable;
            defer alloc.free(spliced);
            expect_eq(std.mem.eql(u8, spliced, "{\"id\":9,\"result\":{\"v\":1}}"), true);
        }

        expect_eq(gpa.deinit() == .ok, true);
    });
}
