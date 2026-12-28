// lib/ws/_wsNet.cp
// Pure Safe CP (zero zig{}, zero var, zero opaque raw pointers) POSIX TCP + runtime-dlopen OpenSSL TLS 1.2/1.3 client transport.
// Used internally by `lib/ws/client.cp` for RFC 6455 `ws://` and `wss://` connections.

const std = @import("std");
const builtin = @import("builtin");

@c {
    fn dlopen(filename: [*c]const u8, flags: c_int): usize;
    fn dlsym(handle: usize, symbol: [*c]const u8): usize;
    fn dlclose(handle: usize): c_int;
}

pub err WsNetError {
    InvalidHost,
    DnsFailed,
    ConnectFailed,
    TlsLibraryNotFound,
    TlsInitFailed,
    TlsHandshakeFailed,
    IoError,
    Timeout,
}

const RTLD_LAZY: c_int = 1;
const IPPROTO_TCP: c_int = 6;
const TCP_NODELAY: c_int = 1;

const SSL_VERIFY_NONE: c_int = 0;
const SSL_VERIFY_PEER: c_int = 1;
const SSL_CTRL_SET_TLSEXT_HOSTNAME: c_int = 55;
const TLSEXT_NAMETYPE_HOST_NAME: c_long = 0;

const SSL_ERROR_WANT_READ: c_int = 2;
const SSL_ERROR_WANT_WRITE: c_int = 3;
const SSL_ERROR_SYSCALL: c_int = 5;
const SSL_ERROR_ZERO_RETURN: c_int = 6;

const FnTlsClientMethod = *const fn () callconv(.c) usize;
const FnSslCtxNew = *const fn (usize) callconv(.c) usize;
const FnSslCtxFree = *const fn (usize) callconv(.c) void;
const FnSslCtxSetDefaultVerifyPaths = *const fn (usize) callconv(.c) c_int;
const FnSslCtxLoadVerifyLocations = *const fn (usize, [*:0]const u8, usize) callconv(.c) c_int;
const FnSslCtxSetVerify = *const fn (usize, c_int, usize) callconv(.c) void;
const FnSslCtxGetCertStore = *const fn (usize) callconv(.c) usize;
const FnSslNew = *const fn (usize) callconv(.c) usize;
const FnSslFree = *const fn (usize) callconv(.c) void;
const FnSslSetFd = *const fn (usize, c_int) callconv(.c) c_int;
const FnSslSetVerify = *const fn (usize, c_int, usize) callconv(.c) void;
const FnSslSet1Host = *const fn (usize, [*:0]const u8) callconv(.c) c_int;
const FnSslGet0Param = *const fn (usize) callconv(.c) usize;
const FnSslCtrl = *const fn (usize, c_int, c_long, usize) callconv(.c) c_long;
const FnSslConnect = *const fn (usize) callconv(.c) c_int;
const FnSslRead = *const fn (usize, [*]u8, c_int) callconv(.c) c_int;
const FnSslWrite = *const fn (usize, [*]const u8, c_int) callconv(.c) c_int;
const FnSslShutdown = *const fn (usize) callconv(.c) c_int;
const FnSslGetError = *const fn (usize, c_int) callconv(.c) c_int;

const FnX509VerifyParamSet1IpAsc = *const fn (usize, [*:0]const u8) callconv(.c) c_int;
const FnBioNewMemBuf = *const fn ([*]const u8, c_int) callconv(.c) usize;
const FnBioFree = *const fn (usize) callconv(.c) c_int;
const FnPemReadBioX509 = *const fn (usize, usize, usize, usize) callconv(.c) usize;
const FnX509StoreAddCert = *const fn (usize, usize) callconv(.c) c_int;
const FnX509Free = *const fn (usize) callconv(.c) void;

type FnTlsClientMethodOpt = FnTlsClientMethod?;
type FnSslCtxNewOpt = FnSslCtxNew?;
type FnSslCtxFreeOpt = FnSslCtxFree?;
type FnSslCtxSetDefaultVerifyPathsOpt = FnSslCtxSetDefaultVerifyPaths?;
type FnSslCtxLoadVerifyLocationsOpt = FnSslCtxLoadVerifyLocations?;
type FnSslCtxSetVerifyOpt = FnSslCtxSetVerify?;
type FnSslCtxGetCertStoreOpt = FnSslCtxGetCertStore?;
type FnSslNewOpt = FnSslNew?;
type FnSslFreeOpt = FnSslFree?;
type FnSslSetFdOpt = FnSslSetFd?;
type FnSslSetVerifyOpt = FnSslSetVerify?;
type FnSslSet1HostOpt = FnSslSet1Host?;
type FnSslGet0ParamOpt = FnSslGet0Param?;
type FnSslCtrlOpt = FnSslCtrl?;
type FnSslConnectOpt = FnSslConnect?;
type FnSslReadOpt = FnSslRead?;
type FnSslWriteOpt = FnSslWrite?;
type FnSslShutdownOpt = FnSslShutdown?;
type FnSslGetErrorOpt = FnSslGetError?;

type FnX509VerifyParamSet1IpAscOpt = FnX509VerifyParamSet1IpAsc?;
type FnBioNewMemBufOpt = FnBioNewMemBuf?;
type FnBioFreeOpt = FnBioFree?;
type FnPemReadBioX509Opt = FnPemReadBioX509?;
type FnX509StoreAddCertOpt = FnX509StoreAddCert?;
type FnX509FreeOpt = FnX509Free?;

struct WsOpenSslApi {
    ssl_handle: usize = 0,
    crypto_handle: usize = 0,

    tls_client_method: FnTlsClientMethodOpt = null,
    ssl_ctx_new: FnSslCtxNewOpt = null,
    ssl_ctx_free: FnSslCtxFreeOpt = null,
    ssl_ctx_set_default_verify_paths: FnSslCtxSetDefaultVerifyPathsOpt = null,
    ssl_ctx_load_verify_locations: FnSslCtxLoadVerifyLocationsOpt = null,
    ssl_ctx_set_verify: FnSslCtxSetVerifyOpt = null,
    ssl_ctx_get_cert_store: FnSslCtxGetCertStoreOpt = null,
    ssl_new: FnSslNewOpt = null,
    ssl_free: FnSslFreeOpt = null,
    ssl_set_fd: FnSslSetFdOpt = null,
    ssl_set_verify: FnSslSetVerifyOpt = null,
    ssl_set1_host: FnSslSet1HostOpt = null,
    ssl_get0_param: FnSslGet0ParamOpt = null,
    ssl_ctrl: FnSslCtrlOpt = null,
    ssl_connect: FnSslConnectOpt = null,
    ssl_read: FnSslReadOpt = null,
    ssl_write: FnSslWriteOpt = null,
    ssl_shutdown: FnSslShutdownOpt = null,
    ssl_get_error: FnSslGetErrorOpt = null,

    x509_verify_param_set1_ip_asc: FnX509VerifyParamSet1IpAscOpt = null,
    bio_new_mem_buf: FnBioNewMemBufOpt = null,
    bio_free: FnBioFreeOpt = null,
    pem_read_bio_x509: FnPemReadBioX509Opt = null,
    x509_store_add_cert: FnX509StoreAddCertOpt = null,
    x509_free: FnX509FreeOpt = null,
}

// 0 = uninit, 1 = loading, 2 = ready, 3 = failed
let g_ws_tls_state: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);
let g_ws_tls_api: WsOpenSslApi = WsOpenSslApi{};

fn openLibSsl(): usize {
    if (builtin.os.tag == .macos) {
        const h1 = unsafe { dlopen("libssl.3.dylib", RTLD_LAZY) };
        if (h1 != 0) return h1;
        const h2 = unsafe { dlopen("/opt/homebrew/opt/openssl@3/lib/libssl.3.dylib", RTLD_LAZY) };
        if (h2 != 0) return h2;
        const h3 = unsafe { dlopen("/usr/local/opt/openssl@3/lib/libssl.3.dylib", RTLD_LAZY) };
        if (h3 != 0) return h3;
        return unsafe { dlopen("libssl.dylib", RTLD_LAZY) };
    }
    const h1 = unsafe { dlopen("libssl.so.3", RTLD_LAZY) };
    if (h1 != 0) return h1;
    const h2 = unsafe { dlopen("libssl.so.1.1", RTLD_LAZY) };
    if (h2 != 0) return h2;
    return unsafe { dlopen("libssl.so", RTLD_LAZY) };
}

fn openLibCrypto(): usize {
    if (builtin.os.tag == .macos) {
        const h1 = unsafe { dlopen("libcrypto.3.dylib", RTLD_LAZY) };
        if (h1 != 0) return h1;
        const h2 = unsafe { dlopen("/opt/homebrew/opt/openssl@3/lib/libcrypto.3.dylib", RTLD_LAZY) };
        if (h2 != 0) return h2;
        const h3 = unsafe { dlopen("/usr/local/opt/openssl@3/lib/libcrypto.3.dylib", RTLD_LAZY) };
        if (h3 != 0) return h3;
        return unsafe { dlopen("libcrypto.dylib", RTLD_LAZY) };
    }
    const h1 = unsafe { dlopen("libcrypto.so.3", RTLD_LAZY) };
    if (h1 != 0) return h1;
    const h2 = unsafe { dlopen("libcrypto.so.1.1", RTLD_LAZY) };
    if (h2 != 0) return h2;
    return unsafe { dlopen("libcrypto.so", RTLD_LAZY) };
}

fn loadSym(comptime FnT: type, handle: usize, name: [*c]const u8): FnT? {
    if (handle == 0) return null;
    const addr = unsafe { dlsym(handle, name) };
    if (addr == 0) return null;
    return unsafe { @as(FnT, @ptrFromInt(addr)) };
}

fn ensureOpenSslLoaded(): void!WsNetError {
    const cur = g_ws_tls_state.load(.acquire);
    if (cur == 2) return;
    if (cur == 3) return WsNetError.TlsLibraryNotFound;

    while (true) {
        const prev = g_ws_tls_state.cmpxchgWeak(0, 1, .acq_rel, .acquire);
        if (prev == null) break;
        const st = prev.?;
        if (st == 2) return;
        if (st == 3) return WsNetError.TlsLibraryNotFound;
        std.atomic.spinLoopHint();
    }

    const ssl_h = openLibSsl();
    if (ssl_h == 0) {
        g_ws_tls_state.store(3, .release);
        return WsNetError.TlsLibraryNotFound;
    }

    const crypto_h = openLibCrypto();

    g_ws_tls_api.ssl_handle = ssl_h;
    g_ws_tls_api.crypto_handle = crypto_h;

    g_ws_tls_api.tls_client_method = loadSym(FnTlsClientMethod, ssl_h, "TLS_client_method");
    g_ws_tls_api.ssl_ctx_new = loadSym(FnSslCtxNew, ssl_h, "SSL_CTX_new");
    g_ws_tls_api.ssl_ctx_free = loadSym(FnSslCtxFree, ssl_h, "SSL_CTX_free");
    g_ws_tls_api.ssl_ctx_set_default_verify_paths = loadSym(FnSslCtxSetDefaultVerifyPaths, ssl_h, "SSL_CTX_set_default_verify_paths");
    g_ws_tls_api.ssl_ctx_load_verify_locations = loadSym(FnSslCtxLoadVerifyLocations, ssl_h, "SSL_CTX_load_verify_locations");
    g_ws_tls_api.ssl_ctx_set_verify = loadSym(FnSslCtxSetVerify, ssl_h, "SSL_CTX_set_verify");
    g_ws_tls_api.ssl_ctx_get_cert_store = loadSym(FnSslCtxGetCertStore, ssl_h, "SSL_CTX_get_cert_store");
    g_ws_tls_api.ssl_new = loadSym(FnSslNew, ssl_h, "SSL_new");
    g_ws_tls_api.ssl_free = loadSym(FnSslFree, ssl_h, "SSL_free");
    g_ws_tls_api.ssl_set_fd = loadSym(FnSslSetFd, ssl_h, "SSL_set_fd");
    g_ws_tls_api.ssl_set_verify = loadSym(FnSslSetVerify, ssl_h, "SSL_set_verify");
    g_ws_tls_api.ssl_set1_host = loadSym(FnSslSet1Host, ssl_h, "SSL_set1_host");
    g_ws_tls_api.ssl_get0_param = loadSym(FnSslGet0Param, ssl_h, "SSL_get0_param");
    g_ws_tls_api.ssl_ctrl = loadSym(FnSslCtrl, ssl_h, "SSL_ctrl");
    g_ws_tls_api.ssl_connect = loadSym(FnSslConnect, ssl_h, "SSL_connect");
    g_ws_tls_api.ssl_read = loadSym(FnSslRead, ssl_h, "SSL_read");
    g_ws_tls_api.ssl_write = loadSym(FnSslWrite, ssl_h, "SSL_write");
    g_ws_tls_api.ssl_shutdown = loadSym(FnSslShutdown, ssl_h, "SSL_shutdown");
    g_ws_tls_api.ssl_get_error = loadSym(FnSslGetError, ssl_h, "SSL_get_error");

    const sym_src = if (crypto_h != 0) crypto_h else ssl_h;
    g_ws_tls_api.x509_verify_param_set1_ip_asc = loadSym(FnX509VerifyParamSet1IpAsc, sym_src, "X509_VERIFY_PARAM_set1_ip_asc");
    g_ws_tls_api.bio_new_mem_buf = loadSym(FnBioNewMemBuf, sym_src, "BIO_new_mem_buf");
    g_ws_tls_api.bio_free = loadSym(FnBioFree, sym_src, "BIO_free");
    g_ws_tls_api.pem_read_bio_x509 = loadSym(FnPemReadBioX509, sym_src, "PEM_read_bio_X509");
    g_ws_tls_api.x509_store_add_cert = loadSym(FnX509StoreAddCert, sym_src, "X509_STORE_add_cert");
    g_ws_tls_api.x509_free = loadSym(FnX509Free, sym_src, "X509_free");

    if (g_ws_tls_api.tls_client_method == null ||
        g_ws_tls_api.ssl_ctx_new == null ||
        g_ws_tls_api.ssl_ctx_free == null ||
        g_ws_tls_api.ssl_new == null ||
        g_ws_tls_api.ssl_free == null ||
        g_ws_tls_api.ssl_set_fd == null ||
        g_ws_tls_api.ssl_ctrl == null ||
        g_ws_tls_api.ssl_connect == null ||
        g_ws_tls_api.ssl_read == null ||
        g_ws_tls_api.ssl_write == null ||
        g_ws_tls_api.ssl_shutdown == null)
    {
        if (crypto_h != 0) {
            * = unsafe { dlclose(crypto_h) };
        }
        * = unsafe { dlclose(ssl_h) };
        g_ws_tls_api.ssl_handle = 0;
        g_ws_tls_api.crypto_handle = 0;
        g_ws_tls_state.store(3, .release);
        return WsNetError.TlsLibraryNotFound;
    }

    g_ws_tls_state.store(2, .release);
}

fn isIpLiteral(host: []const u8): bool {
    if (host.len == 0) return false;
    let has_dot = false;
    let all_ipv4_chars = true;
    let i: usize = 0;
    while (i < host.len) : (i += 1) {
        const c = host[i];
        if (c == ':') return true;
        if (c == '.') {
            has_dot = true;
        } else if (c < '0' || c > '9') {
            all_ipv4_chars = false;
        }
    }
    return has_dot && all_ipv4_chars;
}

fn setSocketTimeouts(fd: i32, timeout_ms: u32) {
    let tv: std.c.timeval = std.mem.zeroes(std.c.timeval);
    tv.sec = @intCast(timeout_ms / 1000);
    tv.usec = @intCast((timeout_ms % 1000) * 1000);
    const tv_bytes = std.mem.asBytes(&tv);
    * = std.c.setsockopt(fd, std.c.SOL.SOCKET, std.c.SO.RCVTIMEO, tv_bytes.ptr, @intCast(tv_bytes.len));
    * = std.c.setsockopt(fd, std.c.SOL.SOCKET, std.c.SO.SNDTIMEO, tv_bytes.ptr, @intCast(tv_bytes.len));
}

fn isTimeoutErrno(err_code: c_int): bool {
    const e_again: c_int = @intFromEnum(std.c.E.AGAIN);
    const e_timedout: c_int = @intFromEnum(std.c.E.TIMEDOUT);
    return err_code == e_again || err_code == e_timedout;
}

fn isIntrErrno(err_code: c_int): bool {
    const e_intr: c_int = @intFromEnum(std.c.E.INTR);
    return err_code == e_intr;
}

/// Connects a blocking IPv4/IPv6 TCP socket via `getaddrinfo`, enabling `TCP_NODELAY`
/// and configuring `SO_RCVTIMEO` / `SO_SNDTIMEO`.
pub fn tcpConnect(
    host: []const u8,
    port: u16,
    connect_timeout_ms: u32,
    read_timeout_ms: u32,
): i32!WsNetError {
    if (host.len == 0 || host.len >= 512 || port == 0) {
        return WsNetError.InvalidHost;
    }

    let host_z: [512]u8 = [0; 512];
    @memcpy(host_z[0..host.len], host);
    host_z[host.len] = 0;

    let port_z: [16]u8 = [0; 16];
    const port_slice = std.fmt.bufPrint(port_z[0..15], "{d}", .{port}) catch return WsNetError.InvalidHost;
    port_z[port_slice.len] = 0;

    const host_cptr: [*:0]const u8 = unsafe { @ptrCast(&host_z[0]) };
    const port_cptr: [*:0]const u8 = unsafe { @ptrCast(&port_z[0]) };

    let hints: std.c.addrinfo = std.mem.zeroes(std.c.addrinfo);
    hints.family = std.c.AF.UNSPEC;
    hints.socktype = std.c.SOCK.STREAM;

    let res_ptr: (*std.c.addrinfo)? = null;
    const gai_rc = std.c.getaddrinfo(host_cptr, port_cptr, &hints, &res_ptr);
    if (@intFromEnum(gai_rc) != 0 || res_ptr == null) {
        return WsNetError.DnsFailed;
    }
    defer std.c.freeaddrinfo(res_ptr.?);

    let sock_fd: i32 = -1;
    let cur: (*std.c.addrinfo)? = res_ptr;
    while (cur != null) {
        const ai = cur.?;
        const fd = std.c.socket(@intCast(ai.family), @intCast(ai.socktype), @intCast(ai.protocol));
        if (fd >= 0) {
            let one: c_int = 1;
            const one_bytes = std.mem.asBytes(&one);
            * = std.c.setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, one_bytes.ptr, @intCast(one_bytes.len));
            if (connect_timeout_ms > 0) {
                setSocketTimeouts(fd, connect_timeout_ms);
            }
            if (ai.addr != null && std.c.connect(fd, ai.addr.?, ai.addrlen) == 0) {
                if (read_timeout_ms != connect_timeout_ms) {
                    setSocketTimeouts(fd, read_timeout_ms);
                }
                sock_fd = fd;
                break;
            }
            * = std.c.close(fd);
        }
        cur = ai.next;
    }

    if (sock_fd < 0) return WsNetError.ConnectFailed;
    return sock_fd;
}

pub fn tcpWriteAll(fd: i32, data: []const u8): void!WsNetError {
    if (fd < 0) return WsNetError.IoError;
    const flags: c_int = if (builtin.os.tag == .linux) 0x4000 else 0; // MSG_NOSIGNAL on Linux
    let sent: usize = 0;
    while (sent < data.len) {
        const n = std.c.send(fd, data.ptr + sent, data.len - sent, flags);
        if (n < 0) {
            const code = std.c._errno().*;
            if (isIntrErrno(code)) continue;
            if (isTimeoutErrno(code)) return WsNetError.Timeout;
            return WsNetError.IoError;
        }
        if (n == 0) return WsNetError.IoError;
        const written: usize = @intCast(n);
        sent += written;
    }
}

pub fn tcpRead(fd: i32, buf: []u8): usize!WsNetError {
    if (fd < 0) return WsNetError.IoError;
    if (buf.len == 0) return 0;
    while (true) {
        const n = std.c.recv(fd, buf.ptr, buf.len, 0);
        if (n < 0) {
            const code = std.c._errno().*;
            if (isIntrErrno(code)) continue;
            if (isTimeoutErrno(code)) return WsNetError.Timeout;
            return WsNetError.IoError;
        }
        return @intCast(n);
    }
}

pub fn tcpClose(fd: i32) {
    if (fd >= 0) {
        * = std.c.close(fd);
    }
}

fn loadCaPemIntoCtx(ctx: usize, ca_pem: []const u8): void!WsNetError {
    if (ca_pem.len == 0) return;
    if (g_ws_tls_api.ssl_ctx_get_cert_store == null ||
        g_ws_tls_api.bio_new_mem_buf == null ||
        g_ws_tls_api.bio_free == null ||
        g_ws_tls_api.pem_read_bio_x509 == null ||
        g_ws_tls_api.x509_store_add_cert == null ||
        g_ws_tls_api.x509_free == null)
    {
        return WsNetError.TlsInitFailed;
    }
    const f_get_store = g_ws_tls_api.ssl_ctx_get_cert_store.?;
    const f_bio_new = g_ws_tls_api.bio_new_mem_buf.?;
    const f_bio_free = g_ws_tls_api.bio_free.?;
    const f_pem_read = g_ws_tls_api.pem_read_bio_x509.?;
    const f_store_add = g_ws_tls_api.x509_store_add_cert.?;
    const f_x509_free = g_ws_tls_api.x509_free.?;

    const store = f_get_store(ctx);
    if (store == 0) return WsNetError.TlsInitFailed;

    const bio = f_bio_new(ca_pem.ptr, @intCast(ca_pem.len));
    if (bio == 0) return WsNetError.TlsInitFailed;
    defer {
        * = f_bio_free(bio);
    }

    let loaded_count: usize = 0;
    while (true) {
        const cert = f_pem_read(bio, 0, 0, 0);
        if (cert == 0) break;
        const add_rc = f_store_add(store, cert);
        f_x509_free(cert);
        if (add_rc == 1) {
            loaded_count += 1;
        }
    }
    if (loaded_count == 0) return WsNetError.TlsInitFailed;
}

/// Zero-link runtime-dlopen OpenSSL TLS 1.2/1.3 client connection using `usize` opaque handles.
pub struct TlsClientConn {
    ctx: usize = 0,
    ssl: usize = 0,

    pub static fn handshake(
        fd: i32,
        host: []const u8,
        ca_file: []const u8,
        ca_pem: []const u8,
        insecure: bool,
        verify_hostname: bool,
    ): TlsClientConn!WsNetError {
        ensureOpenSslLoaded()?;

        const f_method = g_ws_tls_api.tls_client_method.?;
        const f_ctx_new = g_ws_tls_api.ssl_ctx_new.?;
        const f_ctx_free = g_ws_tls_api.ssl_ctx_free.?;
        const f_ssl_new = g_ws_tls_api.ssl_new.?;
        const f_ssl_free = g_ws_tls_api.ssl_free.?;
        const f_set_fd = g_ws_tls_api.ssl_set_fd.?;
        const f_ctrl = g_ws_tls_api.ssl_ctrl.?;
        const f_connect = g_ws_tls_api.ssl_connect.?;

        const method = f_method();
        if (method == 0) return WsNetError.TlsInitFailed;

        const ctx = f_ctx_new(method);
        if (ctx == 0) return WsNetError.TlsInitFailed;

        if (!insecure) {
            if (ca_file.len == 0 && ca_pem.len == 0) {
                if (f_def := g_ws_tls_api.ssl_ctx_set_default_verify_paths) {
                    * = f_def(ctx);
                }
            }
            if (ca_file.len > 0) {
                if (ca_file.len >= 1024 || g_ws_tls_api.ssl_ctx_load_verify_locations == null) {
                    f_ctx_free(ctx);
                    return WsNetError.TlsInitFailed;
                }
                let ca_z: [1024]u8 = [0; 1024];
                @memcpy(ca_z[0..ca_file.len], ca_file);
                ca_z[ca_file.len] = 0;
                const ca_cptr: [*:0]const u8 = unsafe { @ptrCast(&ca_z[0]) };
                const f_load = g_ws_tls_api.ssl_ctx_load_verify_locations.?;
                if (f_load(ctx, ca_cptr, 0) != 1) {
                    f_ctx_free(ctx);
                    return WsNetError.TlsInitFailed;
                }
            }
            if (ca_pem.len > 0) {
                loadCaPemIntoCtx(ctx, ca_pem) catch {
                    f_ctx_free(ctx);
                    return WsNetError.TlsInitFailed;
                };
            }
            if (f_cv := g_ws_tls_api.ssl_ctx_set_verify) {
                f_cv(ctx, SSL_VERIFY_PEER, 0);
            }
        } else {
            if (f_cv := g_ws_tls_api.ssl_ctx_set_verify) {
                f_cv(ctx, SSL_VERIFY_NONE, 0);
            }
        }

        const ssl = f_ssl_new(ctx);
        if (ssl == 0) {
            f_ctx_free(ctx);
            return WsNetError.TlsInitFailed;
        }

        if (f_set_fd(ssl, @intCast(fd)) != 1) {
            f_ssl_free(ssl);
            f_ctx_free(ctx);
            return WsNetError.TlsInitFailed;
        }

        if (f_sv := g_ws_tls_api.ssl_set_verify) {
            f_sv(ssl, if (insecure) SSL_VERIFY_NONE else SSL_VERIFY_PEER, 0);
        }

        if (host.len > 0) {
            if (host.len >= 512) {
                f_ssl_free(ssl);
                f_ctx_free(ctx);
                return WsNetError.InvalidHost;
            }
            let host_z: [512]u8 = [0; 512];
            @memcpy(host_z[0..host.len], host);
            host_z[host.len] = 0;
            const host_cptr: [*:0]const u8 = unsafe { @ptrCast(&host_z[0]) };
            const is_ip = isIpLiteral(host);

            if (!is_ip) {
                const host_addr: usize = unsafe { @intFromPtr(&host_z[0]) };
                * = f_ctrl(ssl, SSL_CTRL_SET_TLSEXT_HOSTNAME, TLSEXT_NAMETYPE_HOST_NAME, host_addr);
            }

            if (!insecure && verify_hostname) {
                if (is_ip && g_ws_tls_api.ssl_get0_param != null && g_ws_tls_api.x509_verify_param_set1_ip_asc != null) {
                    const param = g_ws_tls_api.ssl_get0_param.?(ssl);
                    if (param == 0 || g_ws_tls_api.x509_verify_param_set1_ip_asc.?(param, host_cptr) != 1) {
                        f_ssl_free(ssl);
                        f_ctx_free(ctx);
                        return WsNetError.TlsInitFailed;
                    }
                } else if (f_s1h := g_ws_tls_api.ssl_set1_host) {
                    if (f_s1h(ssl, host_cptr) != 1) {
                        f_ssl_free(ssl);
                        f_ctx_free(ctx);
                        return WsNetError.TlsInitFailed;
                    }
                }
            }
        }

        if (f_connect(ssl) <= 0) {
            f_ssl_free(ssl);
            f_ctx_free(ctx);
            return WsNetError.TlsHandshakeFailed;
        }

        return TlsClientConn{
            ctx: ctx,
            ssl: ssl,
        };
    }

    pub fn writeAll(*_, data: []const u8): void!WsNetError {
        if (data.len == 0) return;
        if (_.ssl == 0 || g_ws_tls_api.ssl_write == null) return WsNetError.IoError;
        const f_write = g_ws_tls_api.ssl_write.?;
        let sent: usize = 0;
        const max_chunk: usize = 1073741824;
        while (sent < data.len) {
            const rem = data.len - sent;
            const chunk: c_int = @intCast(if (rem > max_chunk) max_chunk else rem);
            const rc = f_write(_.ssl, data.ptr + sent, chunk);
            if (rc <= 0) {
                if (f_err := g_ws_tls_api.ssl_get_error) {
                    const ssl_err = f_err(_.ssl, rc);
                    if (ssl_err == SSL_ERROR_WANT_READ || ssl_err == SSL_ERROR_WANT_WRITE) {
                        return WsNetError.Timeout;
                    }
                    if (ssl_err == SSL_ERROR_SYSCALL) {
                        const code = std.c._errno().*;
                        if (isIntrErrno(code)) continue;
                        if (isTimeoutErrno(code)) return WsNetError.Timeout;
                    }
                }
                return WsNetError.IoError;
            }
            const written: usize = @intCast(rc);
            sent += written;
        }
    }

    pub fn read(*_, buf: []u8): usize!WsNetError {
        if (buf.len == 0) return 0;
        if (_.ssl == 0 || g_ws_tls_api.ssl_read == null) return WsNetError.IoError;
        const f_read = g_ws_tls_api.ssl_read.?;
        const max_chunk: usize = 1073741824;
        const cap_len: c_int = @intCast(if (buf.len > max_chunk) max_chunk else buf.len);
        while (true) {
            const rc = f_read(_.ssl, buf.ptr, cap_len);
            if (rc > 0) return @intCast(rc);
            if (f_err := g_ws_tls_api.ssl_get_error) {
                const ssl_err = f_err(_.ssl, rc);
                if (ssl_err == SSL_ERROR_ZERO_RETURN) return 0;
                if (ssl_err == SSL_ERROR_WANT_READ || ssl_err == SSL_ERROR_WANT_WRITE) {
                    return WsNetError.Timeout;
                }
                if (ssl_err == SSL_ERROR_SYSCALL) {
                    const code = std.c._errno().*;
                    if (code == 0) return 0;
                    if (isIntrErrno(code)) continue;
                    if (isTimeoutErrno(code)) return WsNetError.Timeout;
                }
            } else if (rc == 0) {
                return 0;
            }
            return WsNetError.IoError;
        }
    }

    pub fn close(*_) {
        if (_.ssl != 0) {
            if (f_sd := g_ws_tls_api.ssl_shutdown) {
                * = f_sd(_.ssl);
            }
            if (f_free := g_ws_tls_api.ssl_free) {
                f_free(_.ssl);
            }
            _.ssl = 0;
        }
        if (_.ctx != 0) {
            if (f_ctx_free := g_ws_tls_api.ssl_ctx_free) {
                f_ctx_free(_.ctx);
            }
            _.ctx = 0;
        }
    }

    ~init() {
        _.close();
    }
}
