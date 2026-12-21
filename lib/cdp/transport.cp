// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/node/NodeWebSocketTransport.ts & _ref/playwright/packages/playwright-core/src/server/chromium/crConnection.ts | Synced: 2026-11-28
// ============================================================================
// lib/cdp/transport.cp — Built-In Native POSIX TCP + RFC 6455 WS Transport
// Enables zero-glue one-line Browser.launch() & connectOverCDP()
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { CdpError, CdpFrameScanner } from "./protocol";
import { CdpEndpoint } from "./session";
import { CdpBrowserLaunchOptions, CdpWsEndpoint, CdpBrowserLauncher } from "./launcher";

const CdpSockAddrIn = extern struct {
    sin_family: u16 = 2,
    sin_port: u16 = 0,
    sin_addr: u32 = 0,
    sin_zero: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],
};

const CdpTimespec = extern struct {
    tv_sec: isize = 0,
    tv_nsec: isize = 0,
};

@c {
    fn execvp(file: [*:0]const u8, argv: [*:null]const ([*:0]const u8)?): i32;
}

fn cdpHtons(port: u16): u16 {
    return ((port & 0x00ff) << 8) | ((port & 0xff00) >> 8);
}

fn cdpHtonl(ip: u32): u32 {
    return ((ip & 0x000000ff) << 24) |
        ((ip & 0x0000ff00) << 8) |
        ((ip & 0x00ff0000) >> 8) |
        ((ip & 0xff000000) >> 24);
}

fn cdpConnectLoopback(port: u16): i32 {
    let fd = std.c.socket(2, 1, 0);
    if (fd < 0) return -1;
    let addr = CdpSockAddrIn{
        sin_family: 2,
        sin_port: cdpHtons(port),
        sin_addr: cdpHtonl(0x7f000001),
    };
    const sa_ptr: *const std.c.sockaddr = unsafe { @ptrCast(&addr) };
    if (std.c.connect(fd, sa_ptr, 16) < 0) {
        * = std.c.close(fd);
        return -1;
    }
    return fd;
}

fn cdpSendAll(fd: i32, data: []const u8): bool {
    let sent: usize = 0;
    while (sent < data.len) {
        let n = std.c.send(fd, data.ptr + sent, data.len - sent, 0);
        if (n <= 0) return false;
        sent += n as usize;
    }
    return true;
}

fn cdpAllocZ(alloc: std.mem.Allocator, s: []const u8): ([:0]u8)!CdpError {
    let raw: []u8 = undefined;
    unsafe {
        raw = alloc.alloc(u8, s.len + 1) catch return CdpError.OutOfMemory;
    }
    if (s.len > 0) @memcpy(raw[0..s.len], s);
    raw[s.len] = 0;
    return raw[0..s.len :0];
}

/// Native POSIX TCP + RFC 6455 WebSocket Transport owning optional browser child PID.
pub struct CdpNativeWsTransport {
    alloc: std.mem.Allocator,
    fd: i32 = -1,
    child_pid: i32 = -1,
    endpoint: *CdpEndpoint = undefined,
    has_endpoint: bool = false,
    ws_url_buf: [512]u8 = undefined,
    ws_url_len: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): CdpNativeWsTransport {
        return CdpNativeWsTransport{
            alloc: alloc,
            fd: -1,
            child_pid: -1,
            has_endpoint: false,
            ws_url_len: 0,
        };
    }

    pub fn wsUrl(): []const u8 {
        return _.ws_url_buf[0.._.ws_url_len];
    }

    pub fn isConnected(): bool {
        return _.fd >= 0;
    }

    pub fn attachEndpoint(*_, ep: *CdpEndpoint) {
        _.endpoint = ep;
        _.has_endpoint = true;
        ep.setTransport(CdpNativeWsTransport.transportSendCb, unsafe { @intFromPtr(_) });
        ep.markConnected();
    }

    /// HTTP GET /json/version on loopback port to discover live WebSocket debugger URL.
    pub static fn fetchWsUrlFromPort(alloc: std.mem.Allocator, port: u16): ([]u8)? {
        let fd = cdpConnectLoopback(port);
        if (fd < 0) return null;
        defer { * = std.c.close(fd); }

        let req = OwnedBytes.init(alloc);
        defer req.deinit();
        req.appendFmt(
            "GET /json/version HTTP/1.1\r\nHost: 127.0.0.1:{d}\r\nConnection: close\r\n\r\n",
            .{port},
        ) catch return null;
        if (!cdpSendAll(fd, req.asSlice())) return null;

        let buf = OwnedBytes.init(alloc);
        defer buf.deinit();
        let tmp: [4096]u8 = undefined;
        let tmp_ptr: [*]u8 = unsafe { @ptrCast(&tmp[0]) };
        while (true) {
            let n = std.c.recv(fd, tmp_ptr, tmp.len, 0);
            if (n <= 0) break;
            buf.appendSlice(tmp[0..(n as usize)]) catch return null;
            const buf_slice = buf.asSlice();
            if (hdr_end := std.mem.indexOf(u8, buf_slice, "\r\n\r\n")) {
                let body = buf_slice[hdr_end + 4 ..];
                let trimmed = std.mem.trimEnd(u8, body, " \t\r\n");
                if (trimmed.len > 0 && (trimmed[trimmed.len - 1] == '}' || trimmed[trimmed.len - 1] == ']')) {
                    if (ws := CdpFrameScanner.extractTopLevelField(body, "webSocketDebuggerUrl", true)) {
                        unsafe {
                            return alloc.dupe(u8, ws) catch null;
                        }
                    }
                    return null;
                }
            }
        }
        return null;
    }

    /// Connect RFC 6455 WebSocket to an existing `ws://host:port/path` endpoint.
    pub fn connectWs(*_, ws_url: []const u8): void!CdpError {
        const parsed = CdpBrowserLauncher.parseWsUrl(ws_url) orelse return CdpError.InvalidFrame;
        let fd = cdpConnectLoopback(parsed.port);
        if (fd < 0) return CdpError.NotConnected;

        let hs = OwnedBytes.init(_.alloc);
        defer hs.deinit();
        hs.appendFmt(
            "GET {s} HTTP/1.1\r\nHost: {s}:{d}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n",
            .{ parsed.path, parsed.host, parsed.port },
        ) catch {
            * = std.c.close(fd);
            return CdpError.OutOfMemory;
        };

        if (!cdpSendAll(fd, hs.asSlice())) {
            * = std.c.close(fd);
            return CdpError.ConnectionClosed;
        }

        let resp_buf: [2048]u8 = undefined;
        let resp_ptr: [*]u8 = unsafe { @ptrCast(&resp_buf[0]) };
        let total: usize = 0;
        while (total < resp_buf.len) {
            let n = std.c.recv(fd, resp_ptr + total, resp_buf.len - total, 0);
            if (n <= 0) break;
            total += n as usize;
            if (std.mem.indexOf(u8, resp_buf[0..total], "\r\n\r\n") != null) break;
        }
        if (std.mem.indexOf(u8, resp_buf[0..total], " 101 ") == null) {
            * = std.c.close(fd);
            return CdpError.NotConnected;
        }

        _.fd = fd;
        const wn = @min(ws_url.len, _.ws_url_buf.len);
        if (wn > 0) @memcpy(_.ws_url_buf[0..wn], ws_url[0..wn]);
        _.ws_url_len = wn;
    }

    /// Spawn Chromium/Chrome binary with CDP debugging port and connect WebSocket automatically.
    pub fn launchAndConnect(*_, opts: CdpBrowserLaunchOptions): void!CdpError {
        const exe = CdpBrowserLauncher.probeBrowserExecutable(_.alloc, opts.executable_path) orelse
            return CdpError.ProtocolError;
        defer unsafe { _.alloc.free(exe); }

        const port = if (opts.remote_debugging_port == 0) 9229 else opts.remote_debugging_port;
        const launch_opts = CdpBrowserLaunchOptions{
            headless: opts.headless,
            executable_path: opts.executable_path,
            user_data_dir: opts.user_data_dir,
            args: opts.args,
            viewport_width: opts.viewport_width,
            viewport_height: opts.viewport_height,
            timeout_ms: opts.timeout_ms,
            remote_debugging_port: port,
            ignore_https_errors: opts.ignore_https_errors,
        };
        const args = CdpBrowserLauncher.buildLaunchArgs(_.alloc, launch_opts)?;
        defer CdpBrowserLauncher.freeLaunchArgs(_.alloc, args);

        // Build null-terminated argv for execvp: [exe, args..., "--remote-allow-origins=*", null]
        let c_strs = ManagedVec<([*:0]const u8)?>.init(_.alloc);
        defer c_strs.deinit();
        let owned_z = ManagedVec<[:0]u8>.init(_.alloc);
        defer {
            for (z of owned_z.asSlice()) { unsafe { _.alloc.free(z); } }
            owned_z.deinit();
        }

        const exe_z = cdpAllocZ(_.alloc, exe)?;
        owned_z.push(exe_z) catch return CdpError.OutOfMemory;
        c_strs.push(exe_z.ptr) catch return CdpError.OutOfMemory;

        for (a of args) {
            const az = cdpAllocZ(_.alloc, a)?;
            owned_z.push(az) catch return CdpError.OutOfMemory;
            c_strs.push(az.ptr) catch return CdpError.OutOfMemory;
        }
        const allow_z = cdpAllocZ(_.alloc, "--remote-allow-origins=*")?;
        owned_z.push(allow_z) catch return CdpError.OutOfMemory;
        c_strs.push(allow_z.ptr) catch return CdpError.OutOfMemory;
        if (std.c.geteuid() == 0) {
            const ns_z = cdpAllocZ(_.alloc, "--no-sandbox")?;
            owned_z.push(ns_z) catch return CdpError.OutOfMemory;
            c_strs.push(ns_z.ptr) catch return CdpError.OutOfMemory;
            const shm_z = cdpAllocZ(_.alloc, "--disable-dev-shm-usage")?;
            owned_z.push(shm_z) catch return CdpError.OutOfMemory;
            c_strs.push(shm_z.ptr) catch return CdpError.OutOfMemory;
        }
        c_strs.push(null) catch return CdpError.OutOfMemory;

        const pid = std.c.fork();
        if (pid < 0) return CdpError.ConnectionClosed;
        if (pid == 0) {
            const argv_ptr: [*:null]const ([*:0]const u8)? = unsafe { @ptrCast(c_strs.asSlice().ptr) };
            * = unsafe { execvp(exe_z.ptr, argv_ptr) };
            std.c._exit(127);
        }
        _.child_pid = pid;

        // Poll /json/version up to 5 seconds (100 * 50ms)
        let tries: usize = 0;
        let discovered_ws: ([]u8)? = null;
        while (tries < 100) : (tries += 1) {
            if (ws := CdpNativeWsTransport.fetchWsUrlFromPort(_.alloc, port)) {
                discovered_ws = ws;
                break;
            }
            const ts = CdpTimespec{ tv_sec: 0, tv_nsec: 50_000_000 };
            const ts_ptr: *const std.c.timespec = unsafe { @ptrCast(&ts) };
            * = std.c.nanosleep(ts_ptr, null);
        }
        const ws_str = discovered_ws orelse {
            _.close();
            return CdpError.Timeout;
        };
        defer unsafe { _.alloc.free(ws_str); }

        _.connectWs(ws_str)?;
    }

    pub fn sendTextFrame(payload: []const u8): bool {
        if (_.fd < 0) return false;
        let header: [14]u8 = undefined;
        let hlen: usize = 0;
        header[0] = 0x81;
        if (payload.len <= 125) {
            header[1] = 0x80 | (payload.len as u8);
            hlen = 2;
        } else if (payload.len <= 65535) {
            header[1] = 0x80 | 126;
            header[2] = ((payload.len >> 8) & 0xff) as u8;
            header[3] = (payload.len & 0xff) as u8;
            hlen = 4;
        } else {
            return false;
        }
        let mask: [4]u8 = [0x12, 0x34, 0x56, 0x78];
        @memcpy(header[hlen .. hlen + 4], &mask);
        hlen += 4;

        let frame: []u8 = undefined;
        unsafe {
            frame = _.alloc.alloc(u8, hlen + payload.len) catch return false;
        }
        defer unsafe { _.alloc.free(frame); }
        @memcpy(frame[0..hlen], header[0..hlen]);
        let i: usize = 0;
        while (i < payload.len) : (i += 1) {
            frame[hlen + i] = payload[i] ^ mask[i & 3];
        }
        return cdpSendAll(_.fd, frame);
    }

    fn waitReadable(timeout_ms: u32): bool {
        if (_.fd < 0) return false;
        const eff_ms: i32 = if (timeout_ms == 0) 30000 else if (timeout_ms > 600000) 600000 else @intCast(timeout_ms);
        let pfd: [1]std.c.pollfd = .{.{
            .fd = _.fd,
            .events = std.c.POLL.IN,
            .revents = 0,
        }};
        const rc = std.c.poll(&pfd, 1, eff_ms);
        return rc > 0 && (pfd[0].revents & std.c.POLL.IN) != 0;
    }

    fn recvExactWithTimeout(dst: []u8, timeout_ms: u32, timed_out: *bool): bool {
        let got: usize = 0;
        while (got < dst.len) {
            if (!_.waitReadable(timeout_ms)) {
                timed_out.* = true;
                return false;
            }
            let n = std.c.recv(_.fd, dst.ptr + got, dst.len - got, 0);
            if (n <= 0) return false;
            got += n as usize;
        }
        return true;
    }

    pub fn recvTextFrameWithTimeout(timeout_ms: u32, timed_out: *bool): ([]u8)? {
        if (_.fd < 0) return null;
        while (true) {
            let b: [2]u8 = undefined;
            if (!_.recvExactWithTimeout(&b, timeout_ms, timed_out)) return null;
            let opcode = b[0] & 0x0f;
            let masked = (b[1] & 0x80) != 0;
            let plen: usize = (b[1] & 0x7f) as usize;
            if (plen == 126) {
                let ext: [2]u8 = undefined;
                if (!_.recvExactWithTimeout(&ext, timeout_ms, timed_out)) return null;
                plen = ((ext[0] as usize) << 8) | (ext[1] as usize);
            } else if (plen == 127) {
                let ext8: [8]u8 = undefined;
                if (!_.recvExactWithTimeout(&ext8, timeout_ms, timed_out)) return null;
                plen = ((ext8[4] as usize) << 24) | ((ext8[5] as usize) << 16) | ((ext8[6] as usize) << 8) | (ext8[7] as usize);
            }
            let mask: [4]u8 = [0, 0, 0, 0];
            if (masked && !_.recvExactWithTimeout(&mask, timeout_ms, timed_out)) return null;
            let data: []u8 = undefined;
            unsafe {
                data = _.alloc.alloc(u8, plen) catch return null;
            }
            if (!_.recvExactWithTimeout(data, timeout_ms, timed_out)) {
                unsafe { _.alloc.free(data); }
                return null;
            }
            if (masked) {
                let i: usize = 0;
                while (i < plen) : (i += 1) data[i] ^= mask[i & 3];
            }
            if (opcode == 0x8) {
                unsafe { _.alloc.free(data); }
                return null;
            }
            if (opcode == 0x9) {
                unsafe { _.alloc.free(data); }
                continue;
            }
            return data;
        }
    }

    pub fn recvTextFrame(): ([]u8)? {
        let dummy_to: bool = false;
        return _.recvTextFrameWithTimeout(30000, &dummy_to);
    }

    pub static fn transportSendCb(ctx_ptr: usize, payload: []const u8): bool {
        let self_ptr: *CdpNativeWsTransport = unsafe { @ptrFromInt(ctx_ptr) };
        if (!self_ptr.sendTextFrame(payload)) return false;
        if (!self_ptr.has_endpoint) return true;

        let id_str = CdpFrameScanner.extractTopLevelField(payload, "id", true) orelse return true;
        let msg_id = CdpFrameScanner.parseFastI64(id_str) orelse return true;
        const t_ms: u32 = if (self_ptr.endpoint.command_timeout_ms > 0) self_ptr.endpoint.command_timeout_ms else 30000;
        let tries: usize = 0;
        while (tries < 256) : (tries += 1) {
            if (self_ptr.endpoint.hasResponse(msg_id)) return true;
            let timed_out: bool = false;
            let frame_opt = self_ptr.recvTextFrameWithTimeout(t_ms, &timed_out);
            if (frame_opt == null) {
                if (timed_out) {
                    self_ptr.endpoint.last_timed_out = true;
                    return true;
                }
                return false;
            }
            let frame = frame_opt.?;
            defer unsafe { self_ptr.alloc.free(frame); }
            self_ptr.endpoint.handleIncomingFrame(frame) catch {};
            if (self_ptr.endpoint.hasResponse(msg_id)) return true;
            if (rid_str := CdpFrameScanner.extractTopLevelField(frame, "id", true)) {
                if (rid := CdpFrameScanner.parseFastI64(rid_str)) {
                    if (rid == msg_id) return true;
                }
            }
        }
        return true;
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = -1;
        }
        if (_.child_pid > 0) {
            * = std.c.kill(_.child_pid, std.c.SIG.KILL);
            let st: i32 = 0;
            * = std.c.waitpid(_.child_pid, &st, 0);
            _.child_pid = -1;
        }
    }

    pub fn deinit(*_) {
        _.close();
    }
}
