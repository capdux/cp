import { SocketState, Listeners, deferToConnect, isTLSSocket } from "../../packages/defer-to-connect/src/index.cp";
const std = @import("std");

let g_connect: usize = 0;
let g_secure: usize = 0;
let g_close: usize = 0;
let g_close_err: bool = false;

fn onConnect() { g_connect += 1; }
fn onSecure() { g_secure += 1; }
fn onClose(had_err: bool) { g_close += 1; g_close_err = had_err; }

fn main(): !void {
    // Already connected TLS socket
    let s1 = SocketState{ writable: true, encrypted: true, authorized: true };
    try std.testing.expect(isTLSSocket(s1));
    deferToConnect(&s1, Listeners{ connect: onConnect, secure_connect: onSecure, close: onClose });
    try std.testing.expectEqual(@as(usize, 1), g_connect);
    try std.testing.expectEqual(@as(usize, 1), g_secure);
    s1.emitClose(false);
    try std.testing.expectEqual(@as(usize, 1), g_close);
    try std.testing.expect(!g_close_err);

    // Connecting socket defers callbacks
    let s2 = SocketState{ connecting: true, encrypted: true };
    deferToConnect(&s2, Listeners{ connect: onConnect, secure_connect: onSecure, close: onClose });
    try std.testing.expectEqual(@as(usize, 1), g_connect);
    s2.emitConnect();
    s2.emitSecureConnect();
    try std.testing.expectEqual(@as(usize, 2), g_connect);
    try std.testing.expectEqual(@as(usize, 2), g_secure);

    // Destroyed socket invokes close immediately
    let s3 = SocketState{ destroyed: true, had_error: true };
    deferToConnect(&s3, Listeners{ close: onClose });
    try std.testing.expectEqual(@as(usize, 2), g_close);
    try std.testing.expect(g_close_err);
}
