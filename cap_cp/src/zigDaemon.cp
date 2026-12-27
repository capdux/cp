// cap_cp/src/zigDaemon.cp
// Resident Zig 0.17 incremental compilation daemon (`cap __zigd`) using
// `zig build-exe --listen=- -fincremental -fno-llvm -fno-lld -fstrip`.
// Keeps the 900+ module ZCU resident in memory for ~220ms in-place binary patching.
// Strict-RAII compliant (zero raw manual heap allocations).

import std from "std";
import { OwnedBytes } from "cap:col";
import { exists } from "cap:fs";
import { createUdsListener, connectUdsClient } from "cap:net";
import { ensureDir, readFileOwned } from "./fastfs.cp";

const linux = std.os.linux;

@c {
    "unistd.h",
    "fcntl.h",
    "poll.h",
    "sys/stat.h",
    fn pipe(fds: *i32): c_int;
    fn fork(): c_int;
    fn setsid(): c_int;
    fn dup2(oldfd: c_int, newfd: c_int): c_int;
    fn close(fd: c_int): c_int;
    fn read(fd: c_int, buf: *void, count: usize): isize;
    fn write(fd: c_int, buf: *const void, count: usize): isize;
    fn execv(path: [*c]const u8, argv: *const usize): c_int;
    fn _exit(status: c_int);
    fn unlink(path: [*c]const u8): c_int;
    fn rename(oldpath: [*c]const u8, newpath: [*c]const u8): c_int;
    fn chmod(path: [*c]const u8, mode: u32): c_int;
    fn getuid(): u32;
    fn getpid(): c_int;
    fn getcwd(buf: *u8, size: usize): [*c]u8;
    fn readlink(path: [*c]const u8, buf: *u8, bufsiz: usize): isize;
    fn usleep(usec: u32): c_int;
    fn open(path: [*c]const u8, flags: c_int, mode: u32): c_int;
}

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= @as(u64, data[i]);
        h *%= 1099511628211;
    }
    return h;
}

fn readExactFd(fd: i32, out: *[]u8): bool {
    let got: usize = 0;
    while (got < out.len) {
        const n = unsafe { read(fd, @ptrCast(&out[got]), out.len - got) };
        if (n <= 0) return false;
        got += @as(usize, @intCast(n));
    }
    return true;
}

fn discardExactFd(fd: i32, total: usize): bool {
    let rem = total;
    let scratch: [4096]u8 = [0; 4096];
    while (rem > 0) {
        const want: usize = if (rem > scratch.len) scratch.len else rem;
        const n = unsafe { read(fd, @ptrCast(&scratch[0]), want) };
        if (n <= 0) return false;
        rem -= @as(usize, @intCast(n));
    }
    return true;
}

fn writeAllFd(fd: i32, data: []const u8): bool {
    let sent: usize = 0;
    while (sent < data.len) {
        const n = unsafe { write(fd, @ptrCast(&data[sent]), data.len - sent) };
        if (n <= 0) return false;
        sent += @as(usize, @intCast(n));
    }
    return true;
}

fn readU32Le(b: []const u8): u32 {
    return @as(u32, b[0])
        | (@as(u32, b[1]) << 8)
        | (@as(u32, b[2]) << 16)
        | (@as(u32, b[3]) << 24);
}

fn writeU32Le(out: *[]u8, offset: usize, val: u32) {
    out[offset] = @as(u8, @truncate(val));
    out[offset + 1] = @as(u8, @truncate(val >> 8));
    out[offset + 2] = @as(u8, @truncate(val >> 16));
    out[offset + 3] = @as(u8, @truncate(val >> 24));
}

fn hexByteHi(b: u8): u8 {
    const d = b >> 4;
    return if (d < 10) ('0' + d) else ('a' + (d - 10));
}

fn hexByteLo(b: u8): u8 {
    const d = b & 0x0f;
    return if (d < 10) ('0' + d) else ('a' + (d - 10));
}

fn readLineFd(alloc: std.mem.Allocator, fd: i32): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let ch: [1]u8 = [0];
    while (out.asSlice().len < 4096) {
        const n = unsafe { read(fd, @ptrCast(&ch[0]), 1) };
        if (n <= 0) break;
        if (ch[0] == '\n') break;
        if (ch[0] != '\r') {
            out.appendByte(ch[0]) catch break;
        }
    }
    return out;
}

fn sendZigTag(fd: i32, tag: u32): bool {
    let hdr: [8]u8 = [0; 8];
    let hslice: []u8 = hdr[0..8];
    writeU32Le(hslice, 0, tag);
    writeU32Le(hslice, 4, 0);
    return writeAllFd(fd, hdr[0..8]);
}

/// Runs the resident Zig incremental server (`cap __zigd <sock> <cache_dir> <idle_secs> <zig_cmd>`).
pub fn runZigDaemonServer(
    alloc: std.mem.Allocator,
    sock_path: []const u8,
    cache_dir: []const u8,
    idle_secs: u64,
    zig_shell_cmd: []const u8,
) {
    ensureDir(alloc, cache_dir) catch return;

    // Create stdin/stdout pipes for `zig build-exe --listen=-`
    let in_fds: [2]i32 = [ -1, -1 ];
    let out_fds: [2]i32 = [ -1, -1 ];
    if (unsafe { pipe(&in_fds[0]) } != 0) return;
    if (unsafe { pipe(&out_fds[0]) } != 0) {
        * = unsafe { close(in_fds[0]) };
        * = unsafe { close(in_fds[1]) };
        return;
    }

    let exec_cmd = OwnedBytes.init(alloc);
    exec_cmd.appendFmt("exec {s}", .{zig_shell_cmd}) catch return;
    exec_cmd.appendByte(0) catch return;

    let stderr_path = OwnedBytes.init(alloc);
    stderr_path.appendFmt("{s}/zigd.stderr", .{cache_dir}) catch return;
    stderr_path.appendByte(0) catch return;

    const pid = unsafe { fork() };
    if (pid < 0) return;
    if (pid == 0) {
        * = unsafe { dup2(in_fds[0], 0) };
        * = unsafe { dup2(out_fds[1], 1) };
        const err_fd = unsafe { open(@ptrCast(stderr_path.asSlice().ptr), 0x241, 0o644) };
        if (err_fd >= 0) {
            * = unsafe { dup2(err_fd, 2) };
            * = unsafe { close(err_fd) };
        }
        * = unsafe { close(in_fds[0]) };
        * = unsafe { close(in_fds[1]) };
        * = unsafe { close(out_fds[0]) };
        * = unsafe { close(out_fds[1]) };

        const sh_path = "/bin/sh\x00";
        const arg0 = "sh\x00";
        const arg1 = "-c\x00";
        unsafe {
            let argv: [4]usize = [
                @intFromPtr(arg0.ptr),
                @intFromPtr(arg1.ptr),
                @intFromPtr(exec_cmd.asSlice().ptr),
                0,
            ];
            * = execv(@ptrCast(sh_path.ptr), &argv[0]);
            _exit(127);
        }
    }

    * = unsafe { close(in_fds[0]) };
    * = unsafe { close(out_fds[1]) };
    const zig_in = in_fds[1];
    const zig_out = out_fds[0];
    defer {
        * = sendZigTag(zig_in, 0);
        * = unsafe { close(zig_in) };
        * = unsafe { close(zig_out) };
    }

    // Initial handshake: expect Server.Tag.zig_version (tag == 0)
    let hs_hdr: [8]u8 = [0; 8];
    let hs_slice: []u8 = hs_hdr[0..8];
    if (!readExactFd(zig_out, hs_slice)) return;
    const hs_tag = readU32Le(hs_hdr[0..4]);
    const hs_len = readU32Le(hs_hdr[4..8]);
    if (hs_tag != 0) return;
    if (hs_len > 0 && !discardExactFd(zig_out, @as(usize, hs_len))) return;

    let listener = createUdsListener(sock_path, 16) catch return;
    let sock_z = OwnedBytes.init(alloc);
    sock_z.appendSlice(sock_path) catch {};
    sock_z.appendByte(0) catch {};
    defer {
        listener.close();
        if (sock_z.asSlice().len > 1) {
            * = unsafe { unlink(@ptrCast(sock_z.asSlice().ptr)) };
        }
    }

    let last_bin_path = OwnedBytes.init(alloc);
    const timeout_ms: i32 = if (idle_secs > 86400) 86400000 else @as(i32, @intCast(idle_secs * 1000));

    while (true) {
        const PollFd = std.c.pollfd;
        let pfd = PollFd{
            fd: listener.fd,
            events: std.c.POLL.IN,
            revents: 0,
        };
        const prc = unsafe { std.c.poll(@ptrCast(&pfd), 1, timeout_ms) };
        if (prc <= 0) break; // idle timeout or error -> clean shutdown

        const cfd_raw = unsafe { linux.accept4(listener.fd, null, null, linux.SOCK.CLOEXEC) };
        const cfd_signed: isize = @bitCast(cfd_raw);
        if (cfd_signed < 0) continue;
        const cfd: i32 = @as(i32, @intCast(cfd_signed));
        defer {
            * = unsafe { close(cfd) };
        }

        const req = readLineFd(alloc, cfd);
        const cmd = req.asSlice();
        if (std.mem.eql(u8, cmd, "STOP")) {
            * = writeAllFd(cfd, "OK stopped\n");
            break;
        }
        if (!std.mem.eql(u8, cmd, "UPDATE")) {
            * = writeAllFd(cfd, "ERR unknown_cmd\n");
            continue;
        }

        // Send Client.Tag.update (1) to resident Zig compiler
        if (!sendZigTag(zig_in, 1)) {
            * = writeAllFd(cfd, "ERR zig_write_failed\n");
            break;
        }

        let ok = false;
        let broken = false;
        while (true) {
            let mhdr: [8]u8 = [0; 8];
            let mslice: []u8 = mhdr[0..8];
            if (!readExactFd(zig_out, mslice)) {
                broken = true;
                break;
            }
            const mtag = readU32Le(mhdr[0..4]);
            const mlen = @as(usize, readU32Le(mhdr[4..8]));

            if (mtag == 2) {
                // Server.Tag.emit_digest: 1 byte flags + 16 bytes cache digest
                if (mlen >= 17) {
                    let dbuf: [17]u8 = [0; 17];
                    let dslice: []u8 = dbuf[0..17];
                    if (!readExactFd(zig_out, dslice)) {
                        broken = true;
                        break;
                    }
                    if (mlen > 17 && !discardExactFd(zig_out, mlen - 17)) {
                        broken = true;
                        break;
                    }
                    let hex: [32]u8 = [0; 32];
                    let di: usize = 0;
                    while (di < 16) : (di += 1) {
                        hex[di * 2] = hexByteHi(dbuf[1 + di]);
                        hex[di * 2 + 1] = hexByteLo(dbuf[1 + di]);
                    }
                    last_bin_path.clear();
                    last_bin_path.appendFmt("{s}/o/{s}/__cp_entry", .{ cache_dir, hex[0..32] }) catch {};
                } else if (mlen > 0) {
                    if (!discardExactFd(zig_out, mlen)) {
                        broken = true;
                        break;
                    }
                }
            } else if (mtag == 1) {
                // Server.Tag.error_bundle (final message of update cycle)
                let err_total: u32 = 1;
                if (mlen >= 8) {
                    let ebuf: [8]u8 = [0; 8];
                    let eslice: []u8 = ebuf[0..8];
                    if (!readExactFd(zig_out, eslice)) {
                        broken = true;
                        break;
                    }
                    const e_len = readU32Le(ebuf[0..4]);
                    const s_len = readU32Le(ebuf[4..8]);
                    err_total = e_len + s_len;
                    if (mlen > 8 && !discardExactFd(zig_out, mlen - 8)) {
                        broken = true;
                        break;
                    }
                } else if (mlen > 0) {
                    if (!discardExactFd(zig_out, mlen)) {
                        broken = true;
                        break;
                    }
                }
                ok = (err_total == 0 && last_bin_path.asSlice().len > 0 && exists(last_bin_path.asSlice()));
                break;
            } else {
                if (mlen > 0 && !discardExactFd(zig_out, mlen)) {
                    broken = true;
                    break;
                }
            }
        }

        if (broken) {
            * = writeAllFd(cfd, "ERR zig_eof\n");
            break;
        }
        if (ok) {
            let resp = OwnedBytes.init(alloc);
            resp.appendFmt("OK {s}\n", .{last_bin_path.asSlice()}) catch {};
            * = writeAllFd(cfd, resp.asSlice());
        } else {
            * = writeAllFd(cfd, "ERR compile_failed\n");
        }
    }
}

fn copyBinaryAtomic(alloc: std.mem.Allocator, src_path: []const u8, dst_path: []const u8): bool {
    const bytes = readFileOwned(alloc, src_path) catch return false;
    let tmp_path = OwnedBytes.init(alloc);
    tmp_path.appendFmt("{s}.zigd.{d}.tmp", .{ dst_path, unsafe { getpid() } }) catch return false;
    tmp_path.appendByte(0) catch return false;

    let dst_z = OwnedBytes.init(alloc);
    dst_z.appendSlice(dst_path) catch return false;
    dst_z.appendByte(0) catch return false;

    const fd = unsafe { open(@ptrCast(tmp_path.asSlice().ptr), 0x241, 0o755) };
    if (fd < 0) return false;
    const wrote = writeAllFd(fd, bytes.asSlice());
    * = unsafe { close(fd) };
    if (!wrote) {
        * = unsafe { unlink(@ptrCast(tmp_path.asSlice().ptr)) };
        return false;
    }
    * = unsafe { chmod(@ptrCast(tmp_path.asSlice().ptr), 0o755) };
    if (unsafe { rename(@ptrCast(tmp_path.asSlice().ptr), @ptrCast(dst_z.asSlice().ptr)) } != 0) {
        * = unsafe { unlink(@ptrCast(tmp_path.asSlice().ptr)) };
        return false;
    }
    return true;
}

fn spawnDetachedZigDaemon(
    alloc: std.mem.Allocator,
    sock_path: []const u8,
    cache_dir: []const u8,
    zig_shell_cmd: []const u8,
): bool {
    let self_buf: [512]u8 = [0; 512];
    const proc_exe = "/proc/self/exe\x00";
    const rl = unsafe { readlink(@ptrCast(proc_exe.ptr), &self_buf[0], self_buf.len - 1) };
    let cap_bin = OwnedBytes.init(alloc);
    if (rl > 0) {
        cap_bin.appendSlice(self_buf[0..@as(usize, @intCast(rl))]) catch return false;
    } else {
        cap_bin.appendSlice("/root/.cap/bin/cap") catch return false;
    }
    cap_bin.appendByte(0) catch return false;

    let sock_z = OwnedBytes.init(alloc);
    sock_z.appendSlice(sock_path) catch return false;
    sock_z.appendByte(0) catch return false;

    let cache_z = OwnedBytes.init(alloc);
    cache_z.appendSlice(cache_dir) catch return false;
    cache_z.appendByte(0) catch return false;

    let cmd_z = OwnedBytes.init(alloc);
    cmd_z.appendSlice(zig_shell_cmd) catch return false;
    cmd_z.appendByte(0) catch return false;

    const pid = unsafe { fork() };
    if (pid < 0) return false;
    if (pid == 0) {
        * = unsafe { setsid() };
        const devnull = "/dev/null\x00";
        const dn_fd = unsafe { open(@ptrCast(devnull.ptr), 2, 0) };
        if (dn_fd >= 0) {
            * = unsafe { dup2(dn_fd, 0) };
            * = unsafe { dup2(dn_fd, 1) };
            * = unsafe { dup2(dn_fd, 2) };
            if (dn_fd > 2) * = unsafe { close(dn_fd) };
        }
        const subcmd = "__zigd\x00";
        const idle_s = "1800\x00";
        unsafe {
            let argv: [7]usize = [
                @intFromPtr(cap_bin.asSlice().ptr),
                @intFromPtr(subcmd.ptr),
                @intFromPtr(sock_z.asSlice().ptr),
                @intFromPtr(cache_z.asSlice().ptr),
                @intFromPtr(idle_s.ptr),
                @intFromPtr(cmd_z.asSlice().ptr),
                0,
            ];
            * = execv(@ptrCast(cap_bin.asSlice().ptr), &argv[0]);
            _exit(127);
        }
    }
    return true;
}

/// Requests an incremental Debug Exe build via the resident Zig 0.17 daemon.
/// Returns `true` when the new binary was atomically written to `out_bin`, or `false` to trigger
/// transparent fallback to standard one-shot `zig build-exe`.
pub fn requestZigDaemonBuild(
    alloc: std.mem.Allocator,
    compile_zig: []const u8,
    link_libs: []const u8,
    extra_ldflags: []const u8,
    out_bin: []const u8,
): bool {
    // Allow opt-out via CAP_NO_INC=1
    if (v := std.c.getenv("CAP_NO_INC")) {
        const s = std.mem.span(v);
        if (std.mem.eql(u8, s, "1") || std.mem.eql(u8, s, "true")) return false;
    }

    let cwd_buf: [512]u8 = [0; 512];
    const cwd_ptr = unsafe { getcwd(&cwd_buf[0], cwd_buf.len) };
    const cwd_slice: []const u8 = if (cwd_ptr != null) std.mem.span(cwd_ptr) else ".";

    let key_buf = OwnedBytes.init(alloc);
    key_buf.appendFmt("{s}|{s}|{s}|{s}", .{ cwd_slice, compile_zig, link_libs, extra_ldflags }) catch return false;
    const key_hash = fnv1a64(key_buf.asSlice());
    const uid = unsafe { getuid() };

    let sock_path = OwnedBytes.init(alloc);
    sock_path.appendFmt("/tmp/cap-zigd-{d}-{x:0>16}.sock", .{ uid, key_hash }) catch return false;

    let cache_dir = OwnedBytes.init(alloc);
    cache_dir.appendFmt("/dev/shm/cap-zigd-{d}-{x:0>16}", .{ uid, key_hash }) catch return false;

    let zig_cmd = OwnedBytes.init(alloc);
    zig_cmd.appendFmt(
        "zig build-exe '{s}' --listen=- -fincremental -fno-llvm -fno-lld -fstrip --cache-dir '{s}' -O Debug -lc {s}",
        .{ compile_zig, cache_dir.asSlice(), link_libs },
    ) catch return false;
    if (extra_ldflags.len > 0) {
        zig_cmd.appendFmt(" {s}", .{extra_ldflags}) catch return false;
    }

    // Try connecting to an existing resident daemon; lazily spawn one if not running.
    let cfd: i32 = connectUdsClient(sock_path.asSlice(), false) catch -1;
    if (cfd < 0) {
        if (!spawnDetachedZigDaemon(alloc, sock_path.asSlice(), cache_dir.asSlice(), zig_cmd.asSlice())) {
            return false;
        }
        let tries: usize = 0;
        while (tries < 120) : (tries += 1) {
            * = unsafe { usleep(25000) };
            cfd = connectUdsClient(sock_path.asSlice(), false) catch -1;
            if (cfd >= 0) break;
        }
        if (cfd < 0) return false;
    }
    defer {
        * = unsafe { close(cfd) };
    }

    if (!writeAllFd(cfd, "UPDATE\n")) return false;
    const resp = readLineFd(alloc, cfd);
    const rs = resp.asSlice();
    if (!std.mem.startsWith(u8, rs, "OK ")) return false;
    const emitted_path = rs[3..];
    if (emitted_path.len == 0 || !exists(emitted_path)) return false;

    return copyBinaryAtomic(alloc, emitted_path, out_bin);
}
