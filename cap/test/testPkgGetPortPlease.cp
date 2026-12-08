// Tests for get-port-please (npm/get-port-please@3.2.0)
const std = @import("std");
import {
    UNSAFE_PORTS,
    isUnsafePort,
    isSafePort,
    GetPortError,
    GetPortOptions,
    WaitForPortOptions,
    SocketAddressOptions,
    generateRange,
    isValidHostname,
    validateHostname,
    fmtOnHost,
    tryPort,
    checkPort,
    getRandomPort,
    getPort,
    waitForPort,
    getSocketAddress,
    cleanSocket,
    isSocketSupported,
} from "get-port-please";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Unsafe & safe ports table
    try std.testing.expectEqual(80 as usize, UNSAFE_PORTS.len);
    try std.testing.expect(isUnsafePort(22));
    try std.testing.expect(isUnsafePort(6000));
    try std.testing.expect(isUnsafePort(10080));
    try std.testing.expect(!isUnsafePort(3000));
    try std.testing.expect(isSafePort(8080));
    try std.testing.expect(!isSafePort(6667));

    // 2. Hostname validation & formatting
    try std.testing.expect(isValidHostname("localhost"));
    try std.testing.expect(isValidHostname("127.0.0.1"));
    try std.testing.expect(isValidHostname("::1"));
    try std.testing.expect(!isValidHostname("-badhost"));
    try std.testing.expect(!isValidHostname("bad host!"));
    try std.testing.expectEqualStrings("127.0.0.1", validateHostname("bad host!", false, false).?);
    try std.testing.expectEqualStrings("0.0.0.0", validateHostname("bad host!", true, false).?);

    const h1 = try fmtOnHost(alloc, "127.0.0.1");
    defer alloc.free(h1);
    try std.testing.expectEqualStrings("on host \"127.0.0.1\"", h1);
    const h2 = try fmtOnHost(alloc, null);
    defer alloc.free(h2);
    try std.testing.expectEqualStrings("on any host", h2);

    // 3. Range generator
    const r = try generateRange(alloc, 3000, 3003);
    defer alloc.free(r);
    try std.testing.expectEqual(4 as usize, r.len);
    try std.testing.expectEqual(3000 as u16, r[0]);
    try std.testing.expectEqual(3003 as u16, r[3]);
    const empty_r = try generateRange(alloc, 3005, 3000);
    defer alloc.free(empty_r);
    try std.testing.expectEqual(0 as usize, empty_r.len);

    // 4. Real TCP port probing, random port & getPort
    const rnd_port = try getRandomPort("127.0.0.1");
    try std.testing.expect(rnd_port > 0);
    try std.testing.expect(isSafePort(rnd_port));

    const checked = checkPort(rnd_port, "127.0.0.1", false);
    try std.testing.expect(checked != null);
    try std.testing.expectEqual(rnd_port, checked.?);

    const chosen = try getPort(alloc, GetPortOptions{
        port: rnd_port,
        host: "127.0.0.1",
    });
    try std.testing.expectEqual(rnd_port, chosen);

    // Unsafe port ignored -> falls back to safe port
    const safe_fallback = try getPort(alloc, GetPortOptions{
        port: 6000,
        ports: &.{ 6667, rnd_port },
        host: "127.0.0.1",
    });
    try std.testing.expectEqual(rnd_port, safe_fallback);

    // Occupied port -> waitForPort succeeds immediately, tryPort returns null
    const busy_fd = std.c.socket(std.c.AF.INET, std.c.SOCK.STREAM | std.c.SOCK.CLOEXEC, std.c.IPPROTO.TCP);
    try std.testing.expect(busy_fd >= 0);
    defer { * = std.c.close(busy_fd); }
    let sa = std.mem.zeroes(std.posix.sockaddr.in);
    sa.family = std.c.AF.INET;
    sa.port = std.mem.nativeToBig(u16, 0);
    sa.addr = (127 as u32) | ((1 as u32) << 24);
    try std.testing.expectEqual(0 as c_int, std.c.bind(busy_fd, unsafe { @ptrCast(&sa) }, @sizeOf(std.posix.sockaddr.in)));
    try std.testing.expectEqual(0 as c_int, std.c.listen(busy_fd, 1));
    let bound_len: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.in);
    try std.testing.expectEqual(0 as c_int, std.c.getsockname(busy_fd, unsafe { @ptrCast(&sa) }, &bound_len));
    const busy_port = std.mem.bigToNative(u16, sa.port);

    try std.testing.expect(tryPort(busy_port, "127.0.0.1") == null);
    try waitForPort(busy_port, WaitForPortOptions{ host: "127.0.0.1", delay_ms: 10, retries: 2 });

    // 5. Unix socket address & support
    const sock_addr = try getSocketAddress(alloc, SocketAddressOptions{ name: "cp-test", pid: true, random: true });
    defer alloc.free(sock_addr);
    try std.testing.expect(std.mem.endsWith(u8, sock_addr, ".sock"));
    try std.testing.expect(isSocketSupported(alloc));
    cleanSocket(sock_addr);
}
