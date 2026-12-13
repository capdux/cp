// Unit tests for packages/portable-pty (crates.io/portable-pty@0.9.0)
const std = @import("std");
import {
    CommandBuilder,
    ConPtySystem,
    DataBits,
    FlowControl,
    Parity,
    ProcThreadAttributeList,
    PtyError,
    PtySize,
    SerialTty,
    UnixPtySystem,
    isStandardBaudRate,
    masterRead,
    masterWrite,
    slaveRead,
    slaveWrite,
} from "../../packages/portable-pty/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. PtySize validation & metrics
    const sz = try PtySize.withPixels(40, 120, 960, 640);
    try std.testing.expectEqual(@as(u32, 4800), sz.cellCount());
    try std.testing.expectEqual(@as(u16, 8), sz.cellWidthPx());
    try std.testing.expectEqual(@as(u16, 16), sz.cellHeightPx());
    try std.testing.expectError(PtyError.InvalidSize, PtySize.init(0, 80));

    // 2. CommandBuilder: args, env, envRemove, cwd, Windows & POSIX quoting
    let cmd = try CommandBuilder.new(allocator, "echo");
    defer cmd.deinit(allocator);
    try cmd.arg(allocator, "hello world");
    try cmd.arg(allocator, "a\"b");
    try cmd.env(allocator, "TERM", "xterm-256color");
    try cmd.envRemove(allocator, "NO_COLOR");
    try cmd.cwd(allocator, "/tmp");
    try std.testing.expectEqualStrings("xterm-256color", cmd.getEnv("TERM").?);
    try std.testing.expect(cmd.isEnvRemoved("NO_COLOR"));

    const win_line = try cmd.buildWindowsCommandLine(allocator);
    defer allocator.free(win_line);
    try std.testing.expectEqualStrings("echo \"hello world\" \"a\\\"b\"", win_line);

    const posix_line = try cmd.buildPosixShellLine(allocator);
    defer allocator.free(posix_line);
    try std.testing.expectEqualStrings("echo 'hello world' 'a\"b'", posix_line);

    // 3. UnixPtySystem: openPty, resize, spawnChild, master/slave I/O with ONLCR
    let unix_sys = UnixPtySystem.init();
    let pty = try unix_sys.openPty(allocator, sz);
    defer pty.deinit(allocator);
    try std.testing.expectEqualStrings("/dev/pts/0", pty.pts_name);

    let child = try unix_sys.spawnChild(allocator, &cmd, &pty);
    defer child.deinit(allocator);
    try std.testing.expect(child.isRunning());

    * = try masterWrite(allocator, &pty, "ls -la\n");
    let sbuf: [32]u8 = std.mem.zeroes([32]u8);
    const sn = try slaveRead(&pty, &sbuf);
    try std.testing.expectEqualStrings("ls -la\n", sbuf[0..sn]);

    * = try slaveWrite(allocator, &pty, "ok\n");
    let mbuf: [32]u8 = std.mem.zeroes([32]u8);
    const mn = try masterRead(&pty, &mbuf);
    try std.testing.expectEqualStrings("ok\r\n", mbuf[0..mn]);

    try pty.resize(try PtySize.init(50, 160));
    const resized = try pty.getSize();
    try std.testing.expectEqual(@as(u16, 160), resized.cols);
    child.completeWithCode(0);
    try std.testing.expect(child.tryWait().?.success());

    // 4. ConPtySystem + ProcThreadAttributeList + WinChild
    let con_sys = ConPtySystem.init();
    let con = try con_sys.openConPty(sz, true);
    defer con.close(allocator);
    let attr_list = try ProcThreadAttributeList.withCapacity(1);
    defer attr_list.deinit();
    try attr_list.setPseudoConsole(con.handle_id);
    try std.testing.expect(attr_list.hasPseudoConsole());

    let wchild = try con_sys.spawnChild(allocator, &cmd, &con);
    defer wchild.deinit(allocator);
    * = try con.injectOutput(allocator, "conpty ready");
    let cbuf: [32]u8 = std.mem.zeroes([32]u8);
    const cn = try con.readOutput(&cbuf);
    try std.testing.expectEqualStrings("conpty ready", cbuf[0..cn]);
    wchild.terminate(0);
    try std.testing.expect(wchild.tryWait().?.success());

    // 5. SerialTty loopback
    try std.testing.expect(isStandardBaudRate(115200));
    let serial = try SerialTty.new(allocator, "/dev/ttyUSB0");
    defer serial.close(allocator);
    try serial.setBaudRate(115200);
    serial.setDataBits(DataBits.Eight);
    serial.setParity(Parity.None);
    serial.setFlowControl(FlowControl.Hardware);
    try serial.open(PtySize.defaultSize());
    * = try serial.write(allocator, "AT\r\n");
    * = try serial.loopbackFlush(allocator);
    let ser_buf: [16]u8 = std.mem.zeroes([16]u8);
    const ser_n = try serial.read(&ser_buf);
    try std.testing.expectEqualStrings("AT\r\n", ser_buf[0..ser_n]);

    std.debug.print("testPkgPortablePty: PASS\n", .{});
}
