// Source: Absorbed from /data/dev/capdux/src/edge/tls_server.cp | Synced: 2026-12-03
// Reference: /data/dev/_ref/traefik/pkg/tls/, /data/dev/_ref/traefik/pkg/provider/acme/ (SNI Multi-Domain TLS 1.2/1.3 Server & ACME HTTP-01)
// Pure CP (zero escape, zero var): Zero-link runtime dlopen OpenSSL 3.x SNI TLS Server & ACME HTTP-01 Store

import {
    isTlsClientHello,
    extractSniFromClientHello,
    validatePemCertBytes,
    validatePemKeyBytes,
} from "cap:web";

@c {
    fn dlopen(filename: [*c]const u8, flags: c_int): *!?;
    fn dlsym(handle: *!, symbol: [*c]const u8): *!?;
    fn dlclose(handle: *!): c_int;
    fn recv(sockfd: c_int, buf: *!, len: usize, flags: c_int): isize;
    fn fopen(pathname: [*c]const u8, mode: [*c]const u8): *!?;
    fn fclose(stream: *!): c_int;
    fn fread(ptr: *!, size: usize, nmemb: usize, stream: *!): usize;
    fn fseek(stream: *!, offset: c_long, whence: c_int): c_int;
    fn ftell(stream: *!): c_long;
}

pub err TlsServerError {
    LibraryNotFound,
    SymbolNotFound,
    InvalidPemCert,
    InvalidPemKey,
    CertStoreFull,
    AcmeStoreFull,
    DomainTooLong,
    TokenTooLong,
    FileReadFailed,
    ContextCreateFailed,
    CertLoadFailed,
    KeyLoadFailed,
    KeyMismatch,
    SelfSignFailed,
    NoCertificateForSni,
    NotTlsClientHello,
    SessionCreateFailed,
    HandshakeFailed,
    ReadFailed,
    WriteFailed,
    OutOfMemory,
}

pub const MAX_CERT_SLOTS: usize = 64;
pub const MAX_ACME_CHALLENGES: usize = 32;
pub const MAX_DOMAIN_LEN: usize = 256;
pub const MAX_ACME_TOKEN_LEN: usize = 128;
pub const MAX_ACME_KEYAUTH_LEN: usize = 256;
pub const MAX_PEM_FILE_SIZE: usize = 65536;

const RTLD_LAZY: c_int = 1;
const MSG_PEEK_FLAG: c_int = 2;
const SSL_CTRL_EXTRA_CHAIN_CERT: c_int = 14;
const SSL_CTRL_SET_MIN_PROTO_VERSION: c_int = 123;
const TLS1_2_VERSION: c_long = 0x0303;
const MBSTRING_ASC: c_int = 0x1001;
const SELF_SIGN_VALID_SECS: c_long = 31536000;

type OpaquePtr = *!;
type OpaquePtrOpt = *!?;
type ConstOpaquePtr = *const void;

// OpenSSL libssl function pointer signatures
const FnTlsServerMethod = *const fn () callconv(.c) OpaquePtrOpt;
const FnSslCtxNew = *const fn (OpaquePtr) callconv(.c) OpaquePtrOpt;
const FnSslCtxFree = *const fn (OpaquePtr) callconv(.c) void;
const FnSslCtxCtrl = *const fn (OpaquePtr, c_int, c_long, OpaquePtrOpt) callconv(.c) c_long;
const FnSslCtxUseCert = *const fn (OpaquePtr, OpaquePtr) callconv(.c) c_int;
const FnSslCtxUsePkey = *const fn (OpaquePtr, OpaquePtr) callconv(.c) c_int;
const FnSslCtxCheckPkey = *const fn (OpaquePtr) callconv(.c) c_int;
const FnSslNew = *const fn (OpaquePtr) callconv(.c) OpaquePtrOpt;
const FnSslSetFd = *const fn (OpaquePtr, c_int) callconv(.c) c_int;
const FnSslAccept = *const fn (OpaquePtr) callconv(.c) c_int;
const FnSslRead = *const fn (OpaquePtr, OpaquePtr, c_int) callconv(.c) c_int;
const FnSslPending = *const fn (OpaquePtr) callconv(.c) c_int;
const FnSslWrite = *const fn (OpaquePtr, ConstOpaquePtr, c_int) callconv(.c) c_int;
const FnSslShutdown = *const fn (OpaquePtr) callconv(.c) c_int;
const FnSslFree = *const fn (OpaquePtr) callconv(.c) void;

// OpenSSL libcrypto function pointer signatures
const FnBioNewMemBuf = *const fn (ConstOpaquePtr, c_int) callconv(.c) OpaquePtrOpt;
const FnBioFree = *const fn (OpaquePtr) callconv(.c) c_int;
const FnPemReadBioX509 = *const fn (OpaquePtr, OpaquePtrOpt, OpaquePtrOpt, OpaquePtrOpt) callconv(.c) OpaquePtrOpt;
const FnPemReadBioPkey = *const fn (OpaquePtr, OpaquePtrOpt, OpaquePtrOpt, OpaquePtrOpt) callconv(.c) OpaquePtrOpt;
const FnX509New = *const fn () callconv(.c) OpaquePtrOpt;
const FnX509Free = *const fn (OpaquePtr) callconv(.c) void;
const FnX509SetVersion = *const fn (OpaquePtr, c_long) callconv(.c) c_int;
const FnX509GetSerial = *const fn (OpaquePtr) callconv(.c) OpaquePtrOpt;
const FnAsn1IntegerSet = *const fn (OpaquePtr, c_long) callconv(.c) c_int;
const FnX509GetmNotBefore = *const fn (OpaquePtr) callconv(.c) OpaquePtrOpt;
const FnX509GetmNotAfter = *const fn (OpaquePtr) callconv(.c) OpaquePtrOpt;
const FnX509GmtimeAdj = *const fn (OpaquePtr, c_long) callconv(.c) OpaquePtrOpt;
const FnX509SetPubkey = *const fn (OpaquePtr, OpaquePtr) callconv(.c) c_int;
const FnX509GetSubjectName = *const fn (OpaquePtr) callconv(.c) OpaquePtrOpt;
const FnX509NameAddEntry = *const fn (OpaquePtr, [*c]const u8, c_int, [*c]const u8, c_int, c_int, c_int) callconv(.c) c_int;
const FnX509SetIssuerName = *const fn (OpaquePtr, OpaquePtr) callconv(.c) c_int;
const FnX509Sign = *const fn (OpaquePtr, OpaquePtr, OpaquePtr) callconv(.c) c_int;
const FnEvpSha256 = *const fn () callconv(.c) OpaquePtrOpt;
const FnEvpRsaGen = *const fn (OpaquePtrOpt, OpaquePtrOpt, [*:0]const u8, usize) callconv(.c) OpaquePtrOpt;
const FnEvpPkeyFree = *const fn (OpaquePtr) callconv(.c) void;

type FnTlsServerMethodOpt = FnTlsServerMethod?;
type FnSslCtxNewOpt = FnSslCtxNew?;
type FnSslCtxFreeOpt = FnSslCtxFree?;
type FnSslCtxCtrlOpt = FnSslCtxCtrl?;
type FnSslCtxUseCertOpt = FnSslCtxUseCert?;
type FnSslCtxUsePkeyOpt = FnSslCtxUsePkey?;
type FnSslCtxCheckPkeyOpt = FnSslCtxCheckPkey?;
type FnSslNewOpt = FnSslNew?;
type FnSslSetFdOpt = FnSslSetFd?;
type FnSslAcceptOpt = FnSslAccept?;
type FnSslReadOpt = FnSslRead?;
type FnSslPendingOpt = FnSslPending?;
type FnSslWriteOpt = FnSslWrite?;
type FnSslShutdownOpt = FnSslShutdown?;
type FnSslFreeOpt = FnSslFree?;

type FnBioNewMemBufOpt = FnBioNewMemBuf?;
type FnBioFreeOpt = FnBioFree?;
type FnPemReadBioX509Opt = FnPemReadBioX509?;
type FnPemReadBioPkeyOpt = FnPemReadBioPkey?;
type FnX509NewOpt = FnX509New?;
type FnX509FreeOpt = FnX509Free?;
type FnX509SetVersionOpt = FnX509SetVersion?;
type FnX509GetSerialOpt = FnX509GetSerial?;
type FnAsn1IntegerSetOpt = FnAsn1IntegerSet?;
type FnX509GetmNotBeforeOpt = FnX509GetmNotBefore?;
type FnX509GetmNotAfterOpt = FnX509GetmNotAfter?;
type FnX509GmtimeAdjOpt = FnX509GmtimeAdj?;
type FnX509SetPubkeyOpt = FnX509SetPubkey?;
type FnX509GetSubjectNameOpt = FnX509GetSubjectName?;
type FnX509NameAddEntryOpt = FnX509NameAddEntry?;
type FnX509SetIssuerNameOpt = FnX509SetIssuerName?;
type FnX509SignOpt = FnX509Sign?;
type FnEvpSha256Opt = FnEvpSha256?;
type FnEvpRsaGenOpt = FnEvpRsaGen?;
type FnEvpPkeyFreeOpt = FnEvpPkeyFree?;

struct OpenSslApi {
    // 0 = uninit, 1 = ready, 2 = failed
    state: u8 = 0,
    ssl_handle: *!? = null,
    crypto_handle: *!? = null,

    tls_server_method: FnTlsServerMethodOpt = null,
    ssl_ctx_new: FnSslCtxNewOpt = null,
    ssl_ctx_free: FnSslCtxFreeOpt = null,
    ssl_ctx_ctrl: FnSslCtxCtrlOpt = null,
    ssl_ctx_use_cert: FnSslCtxUseCertOpt = null,
    ssl_ctx_use_pkey: FnSslCtxUsePkeyOpt = null,
    ssl_ctx_check_pkey: FnSslCtxCheckPkeyOpt = null,
    ssl_new: FnSslNewOpt = null,
    ssl_set_fd: FnSslSetFdOpt = null,
    ssl_accept: FnSslAcceptOpt = null,
    ssl_read: FnSslReadOpt = null,
    ssl_pending: FnSslPendingOpt = null,
    ssl_write: FnSslWriteOpt = null,
    ssl_shutdown: FnSslShutdownOpt = null,
    ssl_free: FnSslFreeOpt = null,

    bio_new_mem_buf: FnBioNewMemBufOpt = null,
    bio_free: FnBioFreeOpt = null,
    pem_read_bio_x509: FnPemReadBioX509Opt = null,
    pem_read_bio_pkey: FnPemReadBioPkeyOpt = null,
    x509_new: FnX509NewOpt = null,
    x509_free: FnX509FreeOpt = null,
    x509_set_version: FnX509SetVersionOpt = null,
    x509_get_serial: FnX509GetSerialOpt = null,
    asn1_integer_set: FnAsn1IntegerSetOpt = null,
    x509_getm_not_before: FnX509GetmNotBeforeOpt = null,
    x509_getm_not_after: FnX509GetmNotAfterOpt = null,
    x509_gmtime_adj: FnX509GmtimeAdjOpt = null,
    x509_set_pubkey: FnX509SetPubkeyOpt = null,
    x509_get_subject_name: FnX509GetSubjectNameOpt = null,
    x509_name_add_entry: FnX509NameAddEntryOpt = null,
    x509_set_issuer_name: FnX509SetIssuerNameOpt = null,
    x509_sign: FnX509SignOpt = null,
    evp_sha256: FnEvpSha256Opt = null,
    evp_rsa_gen: FnEvpRsaGenOpt = null,
    evp_pkey_free: FnEvpPkeyFreeOpt = null,
}

let g_ssl_api: OpenSslApi = OpenSslApi{};

fn tlsOpenLibSsl(): *!? {
    const h1 = unsafe { dlopen("libssl.so.3", RTLD_LAZY) };
    if (h1 != null) return h1;
    const h2 = unsafe { dlopen("libssl.so.1.1", RTLD_LAZY) };
    if (h2 != null) return h2;
    return unsafe { dlopen("libssl.so", RTLD_LAZY) };
}

fn tlsOpenLibCrypto(): *!? {
    const h1 = unsafe { dlopen("libcrypto.so.3", RTLD_LAZY) };
    if (h1 != null) return h1;
    const h2 = unsafe { dlopen("libcrypto.so.1.1", RTLD_LAZY) };
    if (h2 != null) return h2;
    return unsafe { dlopen("libcrypto.so", RTLD_LAZY) };
}

fn tlsLoadSym(comptime FnT: type, handle: *!, name: [*c]const u8): FnT? {
    const raw_opt = unsafe { dlsym(handle, name) };
    if (raw_opt == null) return null;
    const raw = raw_opt.?;
    return unsafe { @as(FnT, @ptrCast(@alignCast(raw))) };
}

fn tlsEnsureApiLoaded()! {
    if (g_ssl_api.state == 1) return;
    if (g_ssl_api.state == 2) return error.LibraryNotFound;

    const ssl_h_opt = tlsOpenLibSsl();
    if (ssl_h_opt == null) {
        g_ssl_api.state = 2;
        return error.LibraryNotFound;
    }
    const ssl_h = ssl_h_opt.?;

    const crypto_h_opt = tlsOpenLibCrypto();
    if (crypto_h_opt == null) {
        * = unsafe { dlclose(ssl_h) };
        g_ssl_api.state = 2;
        return error.LibraryNotFound;
    }
    const crypto_h = crypto_h_opt.?;

    g_ssl_api.ssl_handle = ssl_h;
    g_ssl_api.crypto_handle = crypto_h;

    g_ssl_api.tls_server_method = tlsLoadSym(FnTlsServerMethod, ssl_h, "TLS_server_method");
    g_ssl_api.ssl_ctx_new = tlsLoadSym(FnSslCtxNew, ssl_h, "SSL_CTX_new");
    g_ssl_api.ssl_ctx_free = tlsLoadSym(FnSslCtxFree, ssl_h, "SSL_CTX_free");
    g_ssl_api.ssl_ctx_ctrl = tlsLoadSym(FnSslCtxCtrl, ssl_h, "SSL_CTX_ctrl");
    g_ssl_api.ssl_ctx_use_cert = tlsLoadSym(FnSslCtxUseCert, ssl_h, "SSL_CTX_use_certificate");
    g_ssl_api.ssl_ctx_use_pkey = tlsLoadSym(FnSslCtxUsePkey, ssl_h, "SSL_CTX_use_PrivateKey");
    g_ssl_api.ssl_ctx_check_pkey = tlsLoadSym(FnSslCtxCheckPkey, ssl_h, "SSL_CTX_check_private_key");
    g_ssl_api.ssl_new = tlsLoadSym(FnSslNew, ssl_h, "SSL_new");
    g_ssl_api.ssl_set_fd = tlsLoadSym(FnSslSetFd, ssl_h, "SSL_set_fd");
    g_ssl_api.ssl_accept = tlsLoadSym(FnSslAccept, ssl_h, "SSL_accept");
    g_ssl_api.ssl_read = tlsLoadSym(FnSslRead, ssl_h, "SSL_read");
    g_ssl_api.ssl_pending = tlsLoadSym(FnSslPending, ssl_h, "SSL_pending");
    g_ssl_api.ssl_write = tlsLoadSym(FnSslWrite, ssl_h, "SSL_write");
    g_ssl_api.ssl_shutdown = tlsLoadSym(FnSslShutdown, ssl_h, "SSL_shutdown");
    g_ssl_api.ssl_free = tlsLoadSym(FnSslFree, ssl_h, "SSL_free");

    g_ssl_api.bio_new_mem_buf = tlsLoadSym(FnBioNewMemBuf, crypto_h, "BIO_new_mem_buf");
    g_ssl_api.bio_free = tlsLoadSym(FnBioFree, crypto_h, "BIO_free");
    g_ssl_api.pem_read_bio_x509 = tlsLoadSym(FnPemReadBioX509, crypto_h, "PEM_read_bio_X509");
    g_ssl_api.pem_read_bio_pkey = tlsLoadSym(FnPemReadBioPkey, crypto_h, "PEM_read_bio_PrivateKey");
    g_ssl_api.x509_new = tlsLoadSym(FnX509New, crypto_h, "X509_new");
    g_ssl_api.x509_free = tlsLoadSym(FnX509Free, crypto_h, "X509_free");
    g_ssl_api.x509_set_version = tlsLoadSym(FnX509SetVersion, crypto_h, "X509_set_version");
    g_ssl_api.x509_get_serial = tlsLoadSym(FnX509GetSerial, crypto_h, "X509_get_serialNumber");
    g_ssl_api.asn1_integer_set = tlsLoadSym(FnAsn1IntegerSet, crypto_h, "ASN1_INTEGER_set");
    g_ssl_api.x509_getm_not_before = tlsLoadSym(FnX509GetmNotBefore, crypto_h, "X509_getm_notBefore");
    g_ssl_api.x509_getm_not_after = tlsLoadSym(FnX509GetmNotAfter, crypto_h, "X509_getm_notAfter");
    g_ssl_api.x509_gmtime_adj = tlsLoadSym(FnX509GmtimeAdj, crypto_h, "X509_gmtime_adj");
    g_ssl_api.x509_set_pubkey = tlsLoadSym(FnX509SetPubkey, crypto_h, "X509_set_pubkey");
    g_ssl_api.x509_get_subject_name = tlsLoadSym(FnX509GetSubjectName, crypto_h, "X509_get_subject_name");
    g_ssl_api.x509_name_add_entry = tlsLoadSym(FnX509NameAddEntry, crypto_h, "X509_NAME_add_entry_by_txt");
    g_ssl_api.x509_set_issuer_name = tlsLoadSym(FnX509SetIssuerName, crypto_h, "X509_set_issuer_name");
    g_ssl_api.x509_sign = tlsLoadSym(FnX509Sign, crypto_h, "X509_sign");
    g_ssl_api.evp_sha256 = tlsLoadSym(FnEvpSha256, crypto_h, "EVP_sha256");
    g_ssl_api.evp_rsa_gen = tlsLoadSym(FnEvpRsaGen, crypto_h, "EVP_PKEY_Q_keygen");
    g_ssl_api.evp_pkey_free = tlsLoadSym(FnEvpPkeyFree, crypto_h, "EVP_PKEY_free");

    if (g_ssl_api.tls_server_method == null || g_ssl_api.ssl_ctx_new == null || g_ssl_api.ssl_ctx_free == null ||
        g_ssl_api.ssl_ctx_use_cert == null || g_ssl_api.ssl_ctx_use_pkey == null || g_ssl_api.ssl_ctx_check_pkey == null ||
        g_ssl_api.ssl_new == null || g_ssl_api.ssl_set_fd == null || g_ssl_api.ssl_accept == null ||
        g_ssl_api.ssl_read == null || g_ssl_api.ssl_write == null || g_ssl_api.ssl_shutdown == null ||
        g_ssl_api.ssl_free == null || g_ssl_api.bio_new_mem_buf == null || g_ssl_api.bio_free == null ||
        g_ssl_api.pem_read_bio_x509 == null || g_ssl_api.pem_read_bio_pkey == null ||
        g_ssl_api.x509_free == null || g_ssl_api.evp_pkey_free == null)
    {
        g_ssl_api.state = 2;
        return error.SymbolNotFound;
    }

    g_ssl_api.state = 1;
}

pub fn tlsServerIsAvailable(): bool {
    tlsEnsureApiLoaded() catch return false;
    return g_ssl_api.state == 1;
}

fn tlsAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn tlsEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (tlsAsciiLower(a[i]) != tlsAsciiLower(b[i])) return false;
    }
    return true;
}

fn tlsCopyLower(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        dst[i] = tlsAsciiLower(src[i]);
    }
    return n;
}

fn tlsCopyBytes(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        dst[i] = src[i];
    }
    return n;
}

fn tlsStripPort(host: []const u8): []const u8 {
    let i: usize = 0;
    while (i < host.len) : (i += 1) {
        if (host[i] == ':') return host[0..i];
    }
    return host;
}

fn tlsReadFile(path: []const u8, buf: *[MAX_PEM_FILE_SIZE]u8): ([]const u8)! {
    if (path.len == 0 || path.len >= 511) return error.FileReadFailed;
    let path_z: [512]u8 = undefined;
    std.mem.copyForwards(u8, path_z[0..path.len], path);
    path_z[path.len] = 0;

    const fp_opt = unsafe { fopen(@ptrCast(&path_z[0]), "rb") };
    if (fp_opt == null) return error.FileReadFailed;
    const fp = fp_opt.?;

    * = unsafe { fseek(fp, 0, 2) };
    const sz_long = unsafe { ftell(fp) };
    * = unsafe { fseek(fp, 0, 0) };
    if (sz_long <= 0 || sz_long >= @as(c_long, @intCast(MAX_PEM_FILE_SIZE))) {
        * = unsafe { fclose(fp) };
        return error.FileReadFailed;
    }
    const sz: usize = @intCast(sz_long);
    const n = unsafe { fread(@ptrCast(&buf[0]), 1, sz, fp) };
    * = unsafe { fclose(fp) };
    return buf[0..n];
}

fn tlsBuildCtxFromPem(cert_pem: []const u8, key_pem: []const u8): OpaquePtr! {
    tlsEnsureApiLoaded()?;
    if (!validatePemCertBytes(cert_pem)) return error.InvalidPemCert;
    if (!validatePemKeyBytes(key_pem)) return error.InvalidPemKey;

    if (g_ssl_api.tls_server_method == null || g_ssl_api.ssl_ctx_new == null || g_ssl_api.ssl_ctx_free == null ||
        g_ssl_api.ssl_ctx_use_cert == null || g_ssl_api.ssl_ctx_use_pkey == null || g_ssl_api.ssl_ctx_check_pkey == null ||
        g_ssl_api.bio_new_mem_buf == null || g_ssl_api.bio_free == null ||
        g_ssl_api.pem_read_bio_x509 == null || g_ssl_api.pem_read_bio_pkey == null ||
        g_ssl_api.x509_free == null || g_ssl_api.evp_pkey_free == null)
    {
        return error.SymbolNotFound;
    }

    const f_method = g_ssl_api.tls_server_method.?;
    const f_ctx_new = g_ssl_api.ssl_ctx_new.?;
    const f_ctx_free = g_ssl_api.ssl_ctx_free.?;
    const f_use_cert = g_ssl_api.ssl_ctx_use_cert.?;
    const f_use_pkey = g_ssl_api.ssl_ctx_use_pkey.?;
    const f_check_pkey = g_ssl_api.ssl_ctx_check_pkey.?;
    const f_bio_new = g_ssl_api.bio_new_mem_buf.?;
    const f_bio_free = g_ssl_api.bio_free.?;
    const f_read_x509 = g_ssl_api.pem_read_bio_x509.?;
    const f_read_pkey = g_ssl_api.pem_read_bio_pkey.?;
    const f_x509_free = g_ssl_api.x509_free.?;
    const f_pkey_free = g_ssl_api.evp_pkey_free.?;

    const method_opt = f_method();
    if (method_opt == null) return error.ContextCreateFailed;
    const ctx_opt = f_ctx_new(method_opt.?);
    if (ctx_opt == null) return error.ContextCreateFailed;
    const ctx = ctx_opt.?;

    if (f_ctrl := g_ssl_api.ssl_ctx_ctrl) {
        * = f_ctrl(ctx, SSL_CTRL_SET_MIN_PROTO_VERSION, TLS1_2_VERSION, null);
    }

    // Load leaf certificate + optional intermediate chain from memory BIO
    const cert_bio_opt = f_bio_new(unsafe { @ptrCast(cert_pem.ptr) }, @intCast(cert_pem.len));
    if (cert_bio_opt == null) {
        f_ctx_free(ctx);
        return error.CertLoadFailed;
    }
    const cert_bio = cert_bio_opt.?;

    const leaf_opt = f_read_x509(cert_bio, null, null, null);
    if (leaf_opt == null) {
        * = f_bio_free(cert_bio);
        f_ctx_free(ctx);
        return error.CertLoadFailed;
    }
    const leaf = leaf_opt.?;

    if (f_use_cert(ctx, leaf) != 1) {
        f_x509_free(leaf);
        * = f_bio_free(cert_bio);
        f_ctx_free(ctx);
        return error.CertLoadFailed;
    }
    f_x509_free(leaf);

    // Load any additional chain certificates (SSL_CTX_add_extra_chain_cert takes ownership)
    if (f_ctrl := g_ssl_api.ssl_ctx_ctrl) {
        while (true) {
            const chain_opt = f_read_x509(cert_bio, null, null, null);
            if (chain_opt == null) break;
            const chain_cert = chain_opt.?;
            if (f_ctrl(ctx, SSL_CTRL_EXTRA_CHAIN_CERT, 0, chain_cert) != 1) {
                f_x509_free(chain_cert);
                break;
            }
        }
    }
    * = f_bio_free(cert_bio);

    // Load private key from memory BIO
    const key_bio_opt = f_bio_new(unsafe { @ptrCast(key_pem.ptr) }, @intCast(key_pem.len));
    if (key_bio_opt == null) {
        f_ctx_free(ctx);
        return error.KeyLoadFailed;
    }
    const key_bio = key_bio_opt.?;

    const pkey_opt = f_read_pkey(key_bio, null, null, null);
    if (pkey_opt == null) {
        * = f_bio_free(key_bio);
        f_ctx_free(ctx);
        return error.KeyLoadFailed;
    }
    const pkey = pkey_opt.?;
    * = f_bio_free(key_bio);

    if (f_use_pkey(ctx, pkey) != 1) {
        f_pkey_free(pkey);
        f_ctx_free(ctx);
        return error.KeyLoadFailed;
    }
    f_pkey_free(pkey);

    if (f_check_pkey(ctx) != 1) {
        f_ctx_free(ctx);
        return error.KeyMismatch;
    }

    return ctx;
}

fn tlsBuildSelfSignedCtx(domain: []const u8): OpaquePtr! {
    tlsEnsureApiLoaded()?;

    if (g_ssl_api.tls_server_method == null || g_ssl_api.ssl_ctx_new == null || g_ssl_api.ssl_ctx_free == null ||
        g_ssl_api.ssl_ctx_use_cert == null || g_ssl_api.ssl_ctx_use_pkey == null || g_ssl_api.ssl_ctx_check_pkey == null ||
        g_ssl_api.x509_new == null || g_ssl_api.x509_free == null || g_ssl_api.x509_set_version == null ||
        g_ssl_api.x509_get_serial == null || g_ssl_api.asn1_integer_set == null ||
        g_ssl_api.x509_getm_not_before == null || g_ssl_api.x509_getm_not_after == null ||
        g_ssl_api.x509_gmtime_adj == null || g_ssl_api.x509_set_pubkey == null ||
        g_ssl_api.x509_get_subject_name == null || g_ssl_api.x509_name_add_entry == null ||
        g_ssl_api.x509_set_issuer_name == null || g_ssl_api.x509_sign == null ||
        g_ssl_api.evp_sha256 == null || g_ssl_api.evp_rsa_gen == null || g_ssl_api.evp_pkey_free == null)
    {
        return error.SymbolNotFound;
    }

    const f_method = g_ssl_api.tls_server_method.?;
    const f_ctx_new = g_ssl_api.ssl_ctx_new.?;
    const f_ctx_free = g_ssl_api.ssl_ctx_free.?;
    const f_use_cert = g_ssl_api.ssl_ctx_use_cert.?;
    const f_use_pkey = g_ssl_api.ssl_ctx_use_pkey.?;
    const f_check_pkey = g_ssl_api.ssl_ctx_check_pkey.?;
    const f_x509_new = g_ssl_api.x509_new.?;
    const f_x509_free = g_ssl_api.x509_free.?;
    const f_set_ver = g_ssl_api.x509_set_version.?;
    const f_get_ser = g_ssl_api.x509_get_serial.?;
    const f_asn1_set = g_ssl_api.asn1_integer_set.?;
    const f_not_before = g_ssl_api.x509_getm_not_before.?;
    const f_not_after = g_ssl_api.x509_getm_not_after.?;
    const f_gmtime = g_ssl_api.x509_gmtime_adj.?;
    const f_set_pub = g_ssl_api.x509_set_pubkey.?;
    const f_get_subj = g_ssl_api.x509_get_subject_name.?;
    const f_add_entry = g_ssl_api.x509_name_add_entry.?;
    const f_set_issuer = g_ssl_api.x509_set_issuer_name.?;
    const f_sign = g_ssl_api.x509_sign.?;
    const f_sha256 = g_ssl_api.evp_sha256.?;
    const f_rsa_gen = g_ssl_api.evp_rsa_gen.?;
    const f_pkey_free = g_ssl_api.evp_pkey_free.?;

    const cn = if (domain.len == 0 || std.mem.eql(u8, domain, "default")) "localhost" else domain;
    if (cn.len >= MAX_DOMAIN_LEN) return error.DomainTooLong;
    let cn_z: [MAX_DOMAIN_LEN]u8 = undefined;
    std.mem.copyForwards(u8, cn_z[0..cn.len], cn);
    cn_z[cn.len] = 0;

    const pkey_opt = f_rsa_gen(null, null, "RSA", 2048);
    if (pkey_opt == null) return error.SelfSignFailed;
    const pkey = pkey_opt.?;

    const x509_opt = f_x509_new();
    if (x509_opt == null) {
        f_pkey_free(pkey);
        return error.SelfSignFailed;
    }
    const x509 = x509_opt.?;

    * = f_set_ver(x509, 2);
    if (serial := f_get_ser(x509)) {
        * = f_asn1_set(serial, 1);
    }
    if (nb := f_not_before(x509)) {
        * = f_gmtime(nb, 0);
    }
    if (na := f_not_after(x509)) {
        * = f_gmtime(na, SELF_SIGN_VALID_SECS);
    }
    if (f_set_pub(x509, pkey) != 1) {
        f_x509_free(x509);
        f_pkey_free(pkey);
        return error.SelfSignFailed;
    }

    if (subj := f_get_subj(x509)) {
        * = f_add_entry(subj, "O", MBSTRING_ASC, "Capdux Edge", -1, -1, 0);
        * = f_add_entry(subj, "CN", MBSTRING_ASC, unsafe { @ptrCast(&cn_z[0]) }, -1, -1, 0);
        * = f_set_issuer(x509, subj);
    }

    const md_opt = f_sha256();
    if (md_opt == null) {
        f_x509_free(x509);
        f_pkey_free(pkey);
        return error.SelfSignFailed;
    }
    if (f_sign(x509, pkey, md_opt.?) == 0) {
        f_x509_free(x509);
        f_pkey_free(pkey);
        return error.SelfSignFailed;
    }

    const method_opt = f_method();
    if (method_opt == null) {
        f_x509_free(x509);
        f_pkey_free(pkey);
        return error.ContextCreateFailed;
    }
    const ctx_opt = f_ctx_new(method_opt.?);
    if (ctx_opt == null) {
        f_x509_free(x509);
        f_pkey_free(pkey);
        return error.ContextCreateFailed;
    }
    const ctx = ctx_opt.?;

    if (f_ctrl := g_ssl_api.ssl_ctx_ctrl) {
        * = f_ctrl(ctx, SSL_CTRL_SET_MIN_PROTO_VERSION, TLS1_2_VERSION, null);
    }

    if (f_use_cert(ctx, x509) != 1 || f_use_pkey(ctx, pkey) != 1 || f_check_pkey(ctx) != 1) {
        f_x509_free(x509);
        f_pkey_free(pkey);
        f_ctx_free(ctx);
        return error.SelfSignFailed;
    }

    f_x509_free(x509);
    f_pkey_free(pkey);
    return ctx;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TlsCertSlot {
    active: bool = false,
    domain_buf: [MAX_DOMAIN_LEN]u8 = [0; MAX_DOMAIN_LEN],
    domain_len: usize = 0,
    ssl_ctx: *!? = null,
    is_wildcard: bool = false,
    is_default: bool = false,
    is_self_signed: bool = false,
    is_acme: bool = false,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AcmeChallengeEntry {
    active: bool = false,
    token_buf: [MAX_ACME_TOKEN_LEN]u8 = [0; MAX_ACME_TOKEN_LEN],
    token_len: usize = 0,
    key_auth_buf: [MAX_ACME_KEYAUTH_LEN]u8 = [0; MAX_ACME_KEYAUTH_LEN],
    key_auth_len: usize = 0,
}

/// Multi-domain SNI TLS 1.2/1.3 Certificate Store & ACME HTTP-01 Challenge Registry
/// Inspired by Traefik `pkg/tls/certificate_store.go` & `pkg/provider/acme/challenge_http.go`.
pub struct TlsCertStore {
    slots: [MAX_CERT_SLOTS]TlsCertSlot = [TlsCertSlot{}; MAX_CERT_SLOTS],
    cert_count: usize = 0,
    acme_challenges: [MAX_ACME_CHALLENGES]AcmeChallengeEntry = [AcmeChallengeEntry{}; MAX_ACME_CHALLENGES],
    acme_count: usize = 0,

    static fn init(): TlsCertStore {
        return TlsCertStore{};
    }

    fn deinit(*_) {
        let i: usize = 0;
        while (i < MAX_CERT_SLOTS) : (i += 1) {
            if (_.slots[i].active) {
                if (ctx := _.slots[i].ssl_ctx) {
                    if (f_free := g_ssl_api.ssl_ctx_free) {
                        f_free(ctx);
                    }
                }
                _.slots[i].ssl_ctx = null;
                _.slots[i].active = false;
            }
        }
        _.cert_count = 0;
    }

    fn installCtxSlot(*_, domain: []const u8, new_ctx: *!, is_self_signed: bool, is_acme: bool)! {
        if (domain.len == 0 || domain.len >= MAX_DOMAIN_LEN) {
            if (f_free := g_ssl_api.ssl_ctx_free) f_free(new_ctx);
            return error.DomainTooLong;
        }

        let norm_buf: [MAX_DOMAIN_LEN]u8 = [0; MAX_DOMAIN_LEN];
        const norm_len = tlsCopyLower(norm_buf[0..], domain);
        const norm = norm_buf[0..norm_len];
        const is_default = std.mem.eql(u8, norm, "default") || std.mem.eql(u8, norm, "*");
        const is_wildcard = norm.len > 2 && norm[0] == '*' && norm[1] == '.';

        // Search existing slot for atomic hot-swap (zero connection drop)
        let target_idx: usize? = null;
        let first_free: usize? = null;
        let i: usize = 0;
        while (i < MAX_CERT_SLOTS) : (i += 1) {
            if (_.slots[i].active) {
                const cur = _.slots[i].domain_buf[0.._.slots[i].domain_len];
                if (std.mem.eql(u8, cur, norm)) {
                    target_idx = i;
                    break;
                }
            } else if (first_free == null) {
                first_free = i;
            }
        }

        let slot_idx: usize = 0;
        if (ti := target_idx) {
            slot_idx = ti;
        } else if (fi := first_free) {
            slot_idx = fi;
        } else {
            if (f_free := g_ssl_api.ssl_ctx_free) f_free(new_ctx);
            return error.CertStoreFull;
        }

        const old_ctx = _.slots[slot_idx].ssl_ctx;
        const was_active = _.slots[slot_idx].active;

        _.slots[slot_idx].domain_len = tlsCopyBytes(_.slots[slot_idx].domain_buf[0..], norm);
        _.slots[slot_idx].ssl_ctx = new_ctx;
        _.slots[slot_idx].is_wildcard = is_wildcard;
        _.slots[slot_idx].is_default = is_default;
        _.slots[slot_idx].is_self_signed = is_self_signed;
        _.slots[slot_idx].is_acme = is_acme;
        _.slots[slot_idx].active = true;

        if (!was_active) {
            _.cert_count += 1;
        }
        if (prev := old_ctx) {
            if (f_free := g_ssl_api.ssl_ctx_free) {
                f_free(prev);
            }
        }
    }

    /// Validates PEM cert+key bytes via `cap:web`, loads into an OpenSSL `SSL_CTX` in memory,
    /// and atomically hot-swaps the domain slot while freeing any previous context.
    fn upsertCertPem(*_, domain: []const u8, cert_pem: []const u8, key_pem: []const u8)! {
        const new_ctx = tlsBuildCtxFromPem(cert_pem, key_pem)?;
        _.installCtxSlot(domain, new_ctx, false, false)?;
    }

    /// Same as `upsertCertPem`, marking the certificate as ACME-managed.
    fn upsertAcmeCertPem(*_, domain: []const u8, cert_pem: []const u8, key_pem: []const u8)! {
        const new_ctx = tlsBuildCtxFromPem(cert_pem, key_pem)?;
        _.installCtxSlot(domain, new_ctx, false, true)?;
    }

    /// Loads PEM certificate and private key from disk paths and hot-swaps the domain slot.
    fn upsertCertFiles(*_, domain: []const u8, cert_path: []const u8, key_path: []const u8)! {
        let cert_buf: [MAX_PEM_FILE_SIZE]u8 = undefined;
        let key_buf: [MAX_PEM_FILE_SIZE]u8 = undefined;
        const cert_pem = tlsReadFile(cert_path, &cert_buf)?;
        const key_pem = tlsReadFile(key_path, &key_buf)?;
        _.upsertCertPem(domain, cert_pem, key_pem)?;
    }

    /// Ensures a default TLS certificate exists by generating an in-memory 2048-bit RSA
    /// self-signed X.509 certificate via `libcrypto` when no default slot is loaded.
    fn ensureSelfSignedDefault(*_, domain: []const u8)! {
        let i: usize = 0;
        while (i < MAX_CERT_SLOTS) : (i += 1) {
            if (_.slots[i].active && _.slots[i].is_default && _.slots[i].ssl_ctx != null) {
                return;
            }
        }
        const ctx = tlsBuildSelfSignedCtx(domain)?;
        _.installCtxSlot("default", ctx, true, false)?;
    }

    /// Resolves the best matching `SSL_CTX` for an SNI hostname:
    /// Priority: (1) Exact domain match -> (2) Wildcard `*.parent` match -> (3) Default cert.
    fn resolveCtx(*_, sni: []const u8): *!? {
        const clean_sni = tlsStripPort(sni);
        let default_ctx: *!? = null;
        let wildcard_ctx: *!? = null;

        // Compute parent suffix for single-level wildcard matching (e.g. "api.example.com" -> ".example.com")
        let dot_pos: usize? = null;
        let k: usize = 0;
        while (k < clean_sni.len) : (k += 1) {
            if (clean_sni[k] == '.') {
                dot_pos = k;
                break;
            }
        }

        let i: usize = 0;
        while (i < MAX_CERT_SLOTS) : (i += 1) {
            if (!_.slots[i].active) continue;
            const ctx_opt = _.slots[i].ssl_ctx;
            if (ctx_opt == null) continue;
            const ctx = ctx_opt.?;
            const dom = _.slots[i].domain_buf[0.._.slots[i].domain_len];

            if (_.slots[i].is_default) {
                if (default_ctx == null) default_ctx = ctx;
            }
            if (clean_sni.len > 0 && !_.slots[i].is_wildcard && !_.slots[i].is_default) {
                if (tlsEqlIgnoreCase(dom, clean_sni)) {
                    return ctx;
                }
            }
            if (wildcard_ctx == null && _.slots[i].is_wildcard) {
                if (dp := dot_pos) {
                    const suffix = clean_sni[dp..]; // ".example.com"
                    if (dom.len == suffix.len + 1 && dom[0] == '*' && tlsEqlIgnoreCase(dom[1..], suffix)) {
                        wildcard_ctx = ctx;
                    }
                }
            }
        }

        if (wildcard_ctx != null) return wildcard_ctx;
        return default_ctx;
    }

    /// Registers or updates an ACME HTTP-01 challenge (`/.well-known/acme-challenge/<token>`).
    fn setAcmeChallenge(*_, token: []const u8, key_auth: []const u8)! {
        if (token.len == 0 || token.len > MAX_ACME_TOKEN_LEN) return error.TokenTooLong;
        if (key_auth.len == 0 || key_auth.len > MAX_ACME_KEYAUTH_LEN) return error.TokenTooLong;

        let free_idx: usize? = null;
        let i: usize = 0;
        while (i < MAX_ACME_CHALLENGES) : (i += 1) {
            if (_.acme_challenges[i].active) {
                const cur = _.acme_challenges[i].token_buf[0.._.acme_challenges[i].token_len];
                if (std.mem.eql(u8, cur, token)) {
                    _.acme_challenges[i].key_auth_len = tlsCopyBytes(_.acme_challenges[i].key_auth_buf[0..], key_auth);
                    return;
                }
            } else if (free_idx == null) {
                free_idx = i;
            }
        }

        if (free_idx == null) return error.AcmeStoreFull;
        const idx = free_idx.?;
        _.acme_challenges[idx].token_len = tlsCopyBytes(_.acme_challenges[idx].token_buf[0..], token);
        _.acme_challenges[idx].key_auth_len = tlsCopyBytes(_.acme_challenges[idx].key_auth_buf[0..], key_auth);
        _.acme_challenges[idx].active = true;
        _.acme_count += 1;
    }

    /// Looks up the ACME HTTP-01 key authorization for `token`.
    fn getAcmeChallenge(token: []const u8): ([]const u8)? {
        if (token.len == 0) return null;
        let i: usize = 0;
        while (i < MAX_ACME_CHALLENGES) : (i += 1) {
            if (!_.acme_challenges[i].active) continue;
            const cur = _.acme_challenges[i].token_buf[0.._.acme_challenges[i].token_len];
            if (std.mem.eql(u8, cur, token)) {
                return _.acme_challenges[i].key_auth_buf[0.._.acme_challenges[i].key_auth_len];
            }
        }
        return null;
    }

    /// Removes a completed ACME HTTP-01 challenge token.
    fn removeAcmeChallenge(*_, token: []const u8) {
        let i: usize = 0;
        while (i < MAX_ACME_CHALLENGES) : (i += 1) {
            if (!_.acme_challenges[i].active) continue;
            const cur = _.acme_challenges[i].token_buf[0.._.acme_challenges[i].token_len];
            if (std.mem.eql(u8, cur, token)) {
                _.acme_challenges[i].active = false;
                _.acme_challenges[i].token_len = 0;
                _.acme_challenges[i].key_auth_len = 0;
                if (_.acme_count > 0) _.acme_count -= 1;
                return;
            }
        }
    }

    /// Serializes loaded TLS certificates and ACME challenge status as JSON.
    fn certsStatusJson(*_, alloc: std.mem.Allocator): ([]u8)! {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        const avail_str = if (g_ssl_api.state == 1) "true" else "false";
        let hdr_buf: [160]u8 = undefined;
        const hdr = std.fmt.bufPrint(
            &hdr_buf,
            "{{\"tls_available\":{s},\"cert_count\":{d},\"acme_challenges\":{d},\"certs\":[",
            .{ avail_str, _.cert_count, _.acme_count },
        ) catch return error.OutOfMemory;
        out.appendSlice(alloc, hdr) catch return error.OutOfMemory;

        let first = true;
        let i: usize = 0;
        while (i < MAX_CERT_SLOTS) : (i += 1) {
            if (!_.slots[i].active) continue;
            if (!first) {
                out.append(alloc, ',') catch return error.OutOfMemory;
            }
            first = false;
            const dom = _.slots[i].domain_buf[0.._.slots[i].domain_len];
            const wc_s = if (_.slots[i].is_wildcard) "true" else "false";
            const df_s = if (_.slots[i].is_default) "true" else "false";
            const ss_s = if (_.slots[i].is_self_signed) "true" else "false";
            const ac_s = if (_.slots[i].is_acme) "true" else "false";

            let item_buf: [512]u8 = undefined;
            const item = std.fmt.bufPrint(
                &item_buf,
                "{{\"domain\":\"{s}\",\"wildcard\":{s},\"default\":{s},\"self_signed\":{s},\"acme\":{s}}}",
                .{ dom, wc_s, df_s, ss_s, ac_s },
            ) catch return error.OutOfMemory;
            out.appendSlice(alloc, item) catch return error.OutOfMemory;
        }

        out.appendSlice(alloc, "]}") catch return error.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
    }
}

/// Non-destructively peeks the socket (MSG_PEEK) to detect a TLS ClientHello on a dual-stack HTTP/HTTPS port.
pub fn peekIsTls(fd: std.posix.socket_t): bool {
    let peek_buf: [16]u8 = [0; 16];
    const n = unsafe { recv(@intCast(fd), @ptrCast(&peek_buf[0]), peek_buf.len, MSG_PEEK_FLAG) };
    if (n <= 0) return false;
    const un: usize = @intCast(n);
    return isTlsClientHello(peek_buf[0..un]);
}

/// Accepted server-side TLS 1.2/1.3 connection bound to a socket fd and SNI-selected SSL_CTX.
pub struct TlsConn {
    ssl: *!? = null,
    fd: std.posix.socket_t = -1,
    sni_buf: [MAX_DOMAIN_LEN]u8 = [0; MAX_DOMAIN_LEN],
    sni_len: usize = 0,

    /// Peeks the TLS ClientHello, extracts SNI zero-alloc via `cap:web`, selects the matching `SSL_CTX`,
    /// and completes the server-side `SSL_accept` handshake.
    static fn acceptFd(store: *TlsCertStore, fd: std.posix.socket_t): TlsConn! {
        tlsEnsureApiLoaded()?;

        // 8192B peek buffer accommodates modern TLS 1.3 post-quantum ClientHellos
        // (e.g. X25519MLKEM768 key_share > 1200B + extensions/session tickets) without truncating SNI.
        let peek_buf: [8192]u8 = [0; 8192];
        const pn = unsafe { recv(@intCast(fd), @ptrCast(&peek_buf[0]), peek_buf.len, MSG_PEEK_FLAG) };
        if (pn <= 0) return error.NotTlsClientHello;
        const pn_u: usize = @intCast(pn);
        const peek_slice = peek_buf[0..pn_u];
        if (!isTlsClientHello(peek_slice)) return error.NotTlsClientHello;

        let conn = TlsConn{ fd: fd };
        if (snilen := extractSniFromClientHello(peek_slice, conn.sni_buf[0..])) {
            conn.sni_len = snilen;
        }

        const sni_str = conn.sni_buf[0..conn.sni_len];
        const ctx_opt = store.resolveCtx(sni_str);
        if (ctx_opt == null) return error.NoCertificateForSni;
        const ctx = ctx_opt.?;

        if (g_ssl_api.ssl_new == null || g_ssl_api.ssl_set_fd == null ||
            g_ssl_api.ssl_accept == null || g_ssl_api.ssl_free == null)
        {
            return error.SymbolNotFound;
        }
        const f_ssl_new = g_ssl_api.ssl_new.?;
        const f_set_fd = g_ssl_api.ssl_set_fd.?;
        const f_accept = g_ssl_api.ssl_accept.?;
        const f_free = g_ssl_api.ssl_free.?;

        const ssl_opt = f_ssl_new(ctx);
        if (ssl_opt == null) return error.SessionCreateFailed;
        const ssl = ssl_opt.?;

        if (f_set_fd(ssl, @intCast(fd)) != 1) {
            f_free(ssl);
            return error.SessionCreateFailed;
        }
        if (f_accept(ssl) <= 0) {
            f_free(ssl);
            return error.HandshakeFailed;
        }

        conn.ssl = ssl;
        return conn;
    }

    fn sni(): []const u8 {
        return _.sni_buf[0.._.sni_len];
    }

    /// Returns the number of buffered, already-decrypted bytes waiting in OpenSSL's internal read buffer
    /// (via `SSL_pending`). Useful before returning a keep-alive TLS fd to an EventLoop.
    pub fn pending(): usize {
        if (_.ssl == null) return 0;
        if (g_ssl_api.ssl_pending == null) return 0;
        const ssl = _.ssl.?;
        const f_pending = g_ssl_api.ssl_pending.?;
        const rc = f_pending(ssl);
        if (rc <= 0) return 0;
        return @intCast(rc);
    }

    fn read(*_, buf: []u8): usize! {
        if (buf.len == 0) return 0;
        if (_.ssl == null) return error.ReadFailed;
        if (g_ssl_api.ssl_read == null) return error.SymbolNotFound;
        const ssl = _.ssl.?;
        const f_read = g_ssl_api.ssl_read.?;
        const max_chunk: usize = 1073741824;
        const cap_len: c_int = @intCast(if (buf.len > max_chunk) max_chunk else buf.len);
        const rc = f_read(ssl, unsafe { @ptrCast(buf.ptr) }, cap_len);
        if (rc < 0) return error.ReadFailed;
        return @intCast(rc);
    }

    fn writeAll(*_, data: []const u8)! {
        if (data.len == 0) return;
        if (_.ssl == null) return error.WriteFailed;
        if (g_ssl_api.ssl_write == null) return error.SymbolNotFound;
        const ssl = _.ssl.?;
        const f_write = g_ssl_api.ssl_write.?;
        let sent: usize = 0;
        const max_chunk: usize = 1073741824;
        while (sent < data.len) {
            const rem = data.len - sent;
            const chunk: c_int = @intCast(if (rem > max_chunk) max_chunk else rem);
            const rc = f_write(ssl, unsafe { @ptrCast(data.ptr + sent) }, chunk);
            if (rc <= 0) return error.WriteFailed;
            const sent_n: usize = @intCast(rc);
            sent += sent_n;
        }
    }

    fn close(*_) {
        if (ssl := _.ssl) {
            if (f_sd := g_ssl_api.ssl_shutdown) {
                * = f_sd(ssl);
            }
            if (f_free := g_ssl_api.ssl_free) {
                f_free(ssl);
            }
            _.ssl = null;
        }
        // OpenSSL SSL_set_fd() uses BIO_NOCLOSE, so SSL_free() does not close the TCP socket FD.
        if (_.fd >= 0) {
            * = std.c.close(@intCast(_.fd));
            _.fd = -1;
        }
    }
}
