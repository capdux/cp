// lib/crypto/tlsDyn.cp — Zero-Link Runtime-dlopen TLS 1.2/1.3 Client (cap:crypto/tlsDyn)
// Dynamically loads system libssl (libssl.so.3 / libssl.3.dylib / libssl-3-x64.dll) on demand
// with zero static BoringSSL binary overhead.
// Default: strict peer certificate & SAN/CN hostname verification enabled
// (SSL_CTX_set_default_verify_paths + SSL_CTX_set_verify(PEER) + SSL_set1_host + SNI).

import std from "std";

pub error TlsDynError {
    LibraryNotFound,
    SymbolNotFound,
    ContextInitFailed,
    SessionInitFailed,
    HandshakeFailed,
    WriteFailed,
    ReadFailed,
    InvalidHost,
    OutOfMemory,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TlsDynOptions {
    /// Enforce peer certificate chain verification against system root CAs (default: true).
    pub verify_peer: bool = true,
    /// Enforce SAN/CN hostname verification via SSL_set1_host (default: true).
    pub verify_hostname: bool = true,
}

zig {
    const __tlsdyn_builtin = @import("builtin");

    const __SSL_VERIFY_NONE: c_int = 0;
    const __SSL_VERIFY_PEER: c_int = 1;
    const __SSL_CTRL_SET_TLSEXT_HOSTNAME: c_int = 55;
    const __TLSEXT_NAMETYPE_HOST_NAME: c_long = 0;

    const __FnTlsMethod = *const fn () callconv(.c) ?*anyopaque;
    const __FnSslCtxNew = *const fn (?*anyopaque) callconv(.c) ?*anyopaque;
    const __FnSslCtxDefaultVerify = *const fn (?*anyopaque) callconv(.c) c_int;
    const __FnSslCtxSetVerify = *const fn (?*anyopaque, c_int, ?*anyopaque) callconv(.c) void;
    const __FnSslNew = *const fn (?*anyopaque) callconv(.c) ?*anyopaque;
    const __FnSslSetFd = *const fn (?*anyopaque, c_int) callconv(.c) c_int;
    const __FnSslCtrl = *const fn (?*anyopaque, c_int, c_long, ?*anyopaque) callconv(.c) c_long;
    const __FnSslSetVerify = *const fn (?*anyopaque, c_int, ?*anyopaque) callconv(.c) void;
    const __FnSslSet1Host = *const fn (?*anyopaque, [*:0]const u8) callconv(.c) c_int;
    const __FnSslConnect = *const fn (?*anyopaque) callconv(.c) c_int;
    const __FnSslWrite = *const fn (?*anyopaque, ?*const anyopaque, c_int) callconv(.c) c_int;
    const __FnSslRead = *const fn (?*anyopaque, ?*anyopaque, c_int) callconv(.c) c_int;
    const __FnSslShutdown = *const fn (?*anyopaque) callconv(.c) c_int;
    const __FnSslFree = *const fn (?*anyopaque) callconv(.c) void;

    // State: 0 = uninit, 1 = initializing, 2 = ready, 3 = failed
    var __tlsdyn_state: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);
    var __tlsdyn_ctx: ?*anyopaque = null;
    var __tlsdyn_ssl_new: ?__FnSslNew = null;
    var __tlsdyn_ssl_set_fd: ?__FnSslSetFd = null;
    var __tlsdyn_ssl_ctrl: ?__FnSslCtrl = null;
    var __tlsdyn_ssl_set_verify: ?__FnSslSetVerify = null;
    var __tlsdyn_ssl_set1_host: ?__FnSslSet1Host = null;
    var __tlsdyn_ssl_connect: ?__FnSslConnect = null;
    var __tlsdyn_ssl_write: ?__FnSslWrite = null;
    var __tlsdyn_ssl_read: ?__FnSslRead = null;
    var __tlsdyn_ssl_shutdown: ?__FnSslShutdown = null;
    var __tlsdyn_ssl_free: ?__FnSslFree = null;

    fn __tlsdyn_open_lib() ?std.DynLib {
        const candidates: []const []const u8 = switch (__tlsdyn_builtin.os.tag) {
            .macos => &.{
                "libssl.3.dylib",
                "/opt/homebrew/opt/openssl@3/lib/libssl.3.dylib",
                "/usr/local/opt/openssl@3/lib/libssl.3.dylib",
                "libssl.dylib",
            },
            .windows => &.{
                "libssl-3-x64.dll",
                "libssl-1_1-x64.dll",
            },
            else => &.{
                "libssl.so.3",
                "libssl.so.1.1",
                "libssl.so",
            },
        };
        for (candidates) |name| {
            if (std.DynLib.open(name)) |lib| {
                return lib;
            } else |_| {}
        }
        return null;
    }

    fn __tlsdyn_init_once() i32 {
        const cur = __tlsdyn_state.load(.acquire);
        if (cur == 2) return 0;
        if (cur == 3) return -1;

        while (true) {
            const prev = __tlsdyn_state.cmpxchgWeak(0, 1, .acq_rel, .acquire);
            if (prev == null) break;
            const st = prev.?;
            if (st == 2) return 0;
            if (st == 3) return -1;
            std.atomic.spinLoopHint();
        }

        var lib = __tlsdyn_open_lib() orelse {
            __tlsdyn_state.store(3, .release);
            return -1;
        };

        const f_method = lib.lookup(__FnTlsMethod, "TLS_client_method") orelse {
            __tlsdyn_state.store(3, .release);
            return -2;
        };
        const f_ctx_new = lib.lookup(__FnSslCtxNew, "SSL_CTX_new") orelse {
            __tlsdyn_state.store(3, .release);
            return -2;
        };
        const f_def_verify = lib.lookup(__FnSslCtxDefaultVerify, "SSL_CTX_set_default_verify_paths");
        const f_ctx_verify = lib.lookup(__FnSslCtxSetVerify, "SSL_CTX_set_verify");

        __tlsdyn_ssl_new = lib.lookup(__FnSslNew, "SSL_new");
        __tlsdyn_ssl_set_fd = lib.lookup(__FnSslSetFd, "SSL_set_fd");
        __tlsdyn_ssl_ctrl = lib.lookup(__FnSslCtrl, "SSL_ctrl");
        __tlsdyn_ssl_set_verify = lib.lookup(__FnSslSetVerify, "SSL_set_verify");
        __tlsdyn_ssl_set1_host = lib.lookup(__FnSslSet1Host, "SSL_set1_host");
        __tlsdyn_ssl_connect = lib.lookup(__FnSslConnect, "SSL_connect");
        __tlsdyn_ssl_write = lib.lookup(__FnSslWrite, "SSL_write");
        __tlsdyn_ssl_read = lib.lookup(__FnSslRead, "SSL_read");
        __tlsdyn_ssl_shutdown = lib.lookup(__FnSslShutdown, "SSL_shutdown");
        __tlsdyn_ssl_free = lib.lookup(__FnSslFree, "SSL_free");

        if (__tlsdyn_ssl_new == null or __tlsdyn_ssl_set_fd == null or __tlsdyn_ssl_ctrl == null or
            __tlsdyn_ssl_connect == null or __tlsdyn_ssl_write == null or __tlsdyn_ssl_read == null or
            __tlsdyn_ssl_shutdown == null or __tlsdyn_ssl_free == null)
        {
            __tlsdyn_state.store(3, .release);
            return -2;
        }

        const method = f_method() orelse {
            __tlsdyn_state.store(3, .release);
            return -3;
        };
        const ctx = f_ctx_new(method) orelse {
            __tlsdyn_state.store(3, .release);
            return -3;
        };

        if (f_def_verify) |dv| {
            _ = dv(ctx);
        }
        if (f_ctx_verify) |cv| {
            cv(ctx, __SSL_VERIFY_PEER, null);
        }

        __tlsdyn_ctx = ctx;
        __tlsdyn_state.store(2, .release);
        return 0;
    }

    fn __tlsdyn_connect_raw(fd: i32, sni_host: []const u8, verify_peer: bool, verify_hostname: bool, out_ssl: *?*anyopaque) i32 {
        const init_rc = __tlsdyn_init_once();
        if (init_rc != 0) return init_rc;

        const ctx = __tlsdyn_ctx orelse return -3;
        const f_new = __tlsdyn_ssl_new orelse return -2;
        const f_set_fd = __tlsdyn_ssl_set_fd orelse return -2;
        const f_ctrl = __tlsdyn_ssl_ctrl orelse return -2;
        const f_connect = __tlsdyn_ssl_connect orelse return -2;
        const f_free = __tlsdyn_ssl_free orelse return -2;

        if (sni_host.len >= 512) return -6;
        var host_z: [512]u8 = undefined;
        if (sni_host.len > 0) {
            @memcpy(host_z[0..sni_host.len], sni_host);
            host_z[sni_host.len] = 0;
        }

        const ssl = f_new(ctx) orelse return -4;
        if (f_set_fd(ssl, @intCast(fd)) != 1) {
            f_free(ssl);
            return -4;
        }

        if (verify_peer) {
            if (__tlsdyn_ssl_set_verify) |f_sv| {
                f_sv(ssl, __SSL_VERIFY_PEER, null);
            }
            if (verify_hostname and sni_host.len > 0) {
                if (__tlsdyn_ssl_set1_host) |f_s1h| {
                    if (f_s1h(ssl, @ptrCast(&host_z[0])) != 1) {
                        f_free(ssl);
                        return -6;
                    }
                }
            }
        } else {
            if (__tlsdyn_ssl_set_verify) |f_sv| {
                f_sv(ssl, __SSL_VERIFY_NONE, null);
            }
        }

        if (sni_host.len > 0) {
            _ = f_ctrl(ssl, __SSL_CTRL_SET_TLSEXT_HOSTNAME, __TLSEXT_NAMETYPE_HOST_NAME, @ptrCast(&host_z[0]));
        }

        if (f_connect(ssl) <= 0) {
            f_free(ssl);
            return -5;
        }

        out_ssl.* = ssl;
        return 0;
    }

    fn __tlsdyn_write_raw(ssl: ?*anyopaque, data: []const u8) i32 {
        if (data.len == 0) return 0;
        const s = ssl orelse return -1;
        const f_write = __tlsdyn_ssl_write orelse return -1;
        const chunk_len: c_int = if (data.len > 1073741824) 1073741824 else @intCast(data.len);
        return @intCast(f_write(s, @ptrCast(data.ptr), chunk_len));
    }

    fn __tlsdyn_read_raw(ssl: ?*anyopaque, buf: []u8) i32 {
        if (buf.len == 0) return 0;
        const s = ssl orelse return -1;
        const f_read = __tlsdyn_ssl_read orelse return -1;
        const cap_len: c_int = if (buf.len > 1073741824) 1073741824 else @intCast(buf.len);
        return @intCast(f_read(s, @ptrCast(buf.ptr), cap_len));
    }

    fn __tlsdyn_shutdown_raw(ssl: ?*anyopaque) void {
        if (ssl) |s| {
            if (__tlsdyn_ssl_shutdown) |f_sd| {
                _ = f_sd(s);
            }
        }
    }

    fn __tlsdyn_close_raw(ssl: ?*anyopaque) void {
        if (ssl) |s| {
            if (__tlsdyn_ssl_shutdown) |f_sd| {
                _ = f_sd(s);
            }
            if (__tlsdyn_ssl_free) |f_free| {
                f_free(s);
            }
        }
    }
}

fn mapConnectCode(rc: i32): TlsDynError {
    return switch (rc) {
        -1 => TlsDynError.LibraryNotFound,
        -2 => TlsDynError.SymbolNotFound,
        -3 => TlsDynError.ContextInitFailed,
        -4 => TlsDynError.SessionInitFailed,
        -6 => TlsDynError.InvalidHost,
        else => TlsDynError.HandshakeFailed,
    };
}

/// Returns true if system libssl can be dynamically loaded and initialized at runtime.
pub fn tlsDynIsAvailable(): bool {
    const rc = unsafe { __tlsdyn_init_once() };
    return rc == 0;
}

/// Streaming zero-link TLS 1.2/1.3 client session wrapping an already-connected TCP socket fd.
pub struct TlsDynSession {
    ssl: (*anyopaque)? = null,

    /// Performs TLS handshake over connected socket `fd` with SNI and strict peer/hostname verification by default.
    pub static fn connect(fd: i32, sni_host: []const u8, opts: TlsDynOptions): TlsDynSession!TlsDynError {
        let handle: (*anyopaque)? = null;
        const rc = unsafe { __tlsdyn_connect_raw(fd, sni_host, opts.verify_peer, opts.verify_hostname, &handle) };
        if (rc != 0) return mapConnectCode(rc);
        return TlsDynSession{ ssl: handle };
    }

    pub fn write(data: []const u8): usize!TlsDynError {
        if (data.len == 0) return 0;
        const n = unsafe { __tlsdyn_write_raw(_.ssl, data) };
        if (n <= 0) return TlsDynError.WriteFailed;
        return @intCast(n);
    }

    pub fn writeAll(data: []const u8): void!TlsDynError {
        let sent: usize = 0;
        while (sent < data.len) {
            const n = _.write(data[sent..])?;
            if (n == 0) return TlsDynError.WriteFailed;
            sent += n;
        }
    }

    pub fn read(buf: []u8): usize!TlsDynError {
        if (buf.len == 0) return 0;
        const n = unsafe { __tlsdyn_read_raw(_.ssl, buf) };
        if (n <= 0) return 0;
        return @intCast(n);
    }

    pub fn readAll(buf: []u8): usize!TlsDynError {
        let total: usize = 0;
        while (total < buf.len) {
            const got = _.read(buf[total..])?;
            if (got == 0) break;
            total += got;
        }
        return total;
    }

    pub fn shutdown(*_) {
        unsafe { __tlsdyn_shutdown_raw(_.ssl); }
    }

    pub fn close(*_) {
        if (_.ssl != null) {
            unsafe { __tlsdyn_close_raw(_.ssl); }
            _.ssl = null;
        }
    }
}

/// One-shot TLS 1.2/1.3 request/response exchange over connected socket `fd`.
/// Defaults to strict peer CA + SAN/CN hostname verification (`TlsDynOptions{}`).
pub fn tlsDynExchange(
    fd: i32,
    sni_host: []const u8,
    req: []const u8,
    out_buf: []u8,
    opts: TlsDynOptions,
): usize!TlsDynError {
    let sess = TlsDynSession.connect(fd, sni_host, opts)?;
    defer sess.close();
    sess.writeAll(req)?;
    return sess.readAll(out_buf);
}

/// Ergonomic namespace facade for zero-link runtime-dlopen TLS client.
pub struct TlsDynClient {
    pub static fn isAvailable(): bool {
        return tlsDynIsAvailable();
    }

    pub static fn connect(fd: i32, sni_host: []const u8, opts: TlsDynOptions): TlsDynSession!TlsDynError {
        return TlsDynSession.connect(fd, sni_host, opts);
    }

    pub static fn exchange(
        fd: i32,
        sni_host: []const u8,
        req: []const u8,
        out_buf: []u8,
        opts: TlsDynOptions,
    ): usize!TlsDynError {
        return tlsDynExchange(fd, sni_host, req, out_buf, opts);
    }
}
