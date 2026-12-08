// Comprehensive tests for packages/hyperlocal (crates.io/hyperlocal@0.9.1)
const std = @import("std");
import { unlink } from "cap:sys";
import {
    HyperlocalError,
    HyperUri,
    Uri,
    Connected,
    UnixStream,
    parseSocketPath,
    UnixConnector,
    UnixClient,
    UnixClientExt,
    UnixHttpRequest,
    ServerResponse,
    UnixListener,
    UnixListenerExt,
} from "../../packages/hyperlocal/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testUriConstruction(alloc: std.mem.Allocator): !void {
    let u = try Uri.new(alloc, "foo.sock", "/");
    defer u.deinit(alloc);
    let expected = try HyperUri.parse(alloc, "unix://666f6f2e736f636b:0/");
    defer expected.deinit(alloc);
    try assertTrue(u.asHyperUri().eql(expected));
    try assertEqStr(u.asHyperUri().schemeStr().?, "unix");
    try assertEqStr(u.asHyperUri().host().?, "666f6f2e736f636b");
    try assertEqStr(u.asHyperUri().pathAndQuery(), "/");

    const decoded = try parseSocketPath(alloc, u.asHyperUri());
    defer alloc.free(decoded);
    try assertEqStr(decoded, "foo.sock");
}

fn checkParseErr(alloc: std.mem.Allocator, uri: HyperUri, expected_name: []const u8): bool {
    const p = parseSocketPath(alloc, uri) catch |e| {
        return std.mem.eql(u8, @errorName(e), expected_name);
    };
    alloc.free(p);
    return false;
}

fn testParseSocketPathErrors(alloc: std.mem.Allocator): !void {
    let http_uri = try HyperUri.parse(alloc, "http://localhost:8080/test");
    defer http_uri.deinit(alloc);
    try assertTrue(checkParseErr(alloc, http_uri, "InvalidScheme"));

    let bad_hex_uri = try HyperUri.parse(alloc, "unix://zzzz:0/");
    defer bad_hex_uri.deinit(alloc);
    try assertTrue(checkParseErr(alloc, bad_hex_uri, "InvalidHexHost"));
}

fn handlePing(req: UnixHttpRequest): ServerResponse {
    if (std.mem.eql(u8, req.path, "/ping")) {
        return ServerResponse.ok("pong");
    }
    return ServerResponse.statusText(404, "Not Found", "missing");
}

fn serverThreadMain(listener: UnixListener) {
    const alloc = std.heap.page_allocator;
    UnixListenerExt.serveOnce(listener, alloc, handlePing) catch {};
}

fn testUnixClientServerRoundtrip(alloc: std.mem.Allocator): !void {
    const sock_path = "/tmp/cp_hyperlocal_test.sock";
    defer unlink(sock_path) catch {};

    let listener = try UnixListener.bind(sock_path);
    defer listener.close();

    const thr = try std.Thread.spawn(.{}, serverThreadMain, .{listener});

    let u = try Uri.new(alloc, sock_path, "/ping");
    defer u.deinit(alloc);
    const client = UnixClientExt.unix();
    try assertTrue(client.connector.pollReady());

    let resp = try client.get(alloc, u.asHyperUri());
    defer resp.deinit(alloc);
    try assertTrue(resp.status == 200);
    try assertEqStr(resp.body, "pong");

    thr.join();

    const conn_meta = Connected.new();
    try assertTrue(!conn_meta.isProxied());
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    try testUriConstruction(alloc);
    try testParseSocketPathErrors(alloc);
    try testUnixClientServerRoundtrip(alloc);
    std.debug.print("PASS testPkgHyperlocal\n", .{});
}
