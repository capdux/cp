// packages/postgres/src/startup.cp
// Pure-CP port of `postgres@4.2.0` `src/startup.js` & `src/socket.js`:
// PostgreSQL URL/options parser, SSL modes, MD5 & SCRAM-SHA-256 authentication, and startup state machine.

const std = @import("std");
import { eqIgnoreCase, trim } from "cap:ascii";
import { readU32BE } from "cap:bin";
import { sha256 } from "cap:crypto";
import { encodeStandardAlloc, decodeStandardAlloc } from "cap:base64";
import { WireWriter, BackendFrame, BE_AUTH, BE_PARAM_STATUS, BE_BACKEND_KEY_DATA, BE_READY_FOR_QUERY, BE_ERROR_RESPONSE, parseParameterStatus, parseBackendKeyData, parseReadyForQuery, TxIndicator } from "./protocol.cp";
import { PostgresError, Errors, parseErrorFields } from "./errors.cp";

/// SSL negotiation mode matching Postgres.js `ssl` option.
pub enum SslMode {
    Disable = 0,
    Allow = 1,
    Prefer = 2,
    Require = 3,
    VerifyCa = 4,
    VerifyFull = 5,
}

pub fn parseSslMode(s: string): SslMode {
    if (eqIgnoreCase(s, "disable") || eqIgnoreCase(s, "false") || std.mem.eql(u8, s, "0")) return SslMode.Disable;
    if (eqIgnoreCase(s, "allow")) return SslMode.Allow;
    if (eqIgnoreCase(s, "prefer")) return SslMode.Prefer;
    if (eqIgnoreCase(s, "require") || eqIgnoreCase(s, "true") || std.mem.eql(u8, s, "1")) return SslMode.Require;
    if (eqIgnoreCase(s, "verify-ca")) return SslMode.VerifyCa;
    if (eqIgnoreCase(s, "verify-full")) return SslMode.VerifyFull;
    return SslMode.Prefer;
}

/// Complete PostgreSQL connection & pool options (`Postgres(url, options)`).
pub struct PostgresOptions {
    pub host: string = "localhost";
    pub port: u16 = 5432;
    pub database: string = "postgres";
    pub user: string = "postgres";
    pub password: string = "";
    pub applicationName: string = "postgres.cp";
    pub ssl: SslMode = SslMode.Prefer;
    pub max: usize = 10;
    pub idleTimeoutSec: u32 = 0;
    pub maxLifetimeSec: u32 = 3600;
    pub connectTimeoutSec: u32 = 30;
    pub prepare: bool = true;
    pub fetchTypes: bool = true;
    pub maxPipeline: usize = 100;
    pub backoffMs: u32 = 250;
    pub targetSessionAttrs: string = "any";
}

/// Parse a `postgres://user:pass@host:port/db?sslmode=require&application_name=app` URI.
pub fn parsePostgresUrl(url: string): PostgresOptions {
    let opts = PostgresOptions{};
    let s = trim(url);
    if (std.mem.startsWith(u8, s, "postgres://")) {
        s = s["postgres://".len..];
    } else if (std.mem.startsWith(u8, s, "postgresql://")) {
        s = s["postgresql://".len..];
    } else {
        return opts;
    }

    // Split query string
    let queryStr: string = "";
    if (qPos := std.mem.indexOfScalar(u8, s, '?')) {
        queryStr = s[qPos + 1 ..];
        s = s[0..qPos];
    }

    // Split authority / database path
    if (slashPos := std.mem.indexOfScalar(u8, s, '/')) {
        const dbPart = s[slashPos + 1 ..];
        if (dbPart.len > 0) opts.database = dbPart;
        s = s[0..slashPos];
    }

    // Split userinfo @ hostport
    if (atPos := std.mem.lastIndexOfScalar(u8, s, '@')) {
        const userInfo = s[0..atPos];
        s = s[atPos + 1 ..];
        if (colon := std.mem.indexOfScalar(u8, userInfo, ':')) {
            opts.user = userInfo[0..colon];
            opts.password = userInfo[colon + 1 ..];
        } else if (userInfo.len > 0) {
            opts.user = userInfo;
        }
    }

    // Host and optional port (handles IPv6 `[::1]:5432`)
    if (s.len > 0) {
        if (s[0] == '[') {
            if (rb := std.mem.indexOfScalar(u8, s, ']')) {
                opts.host = s[1..rb];
                if (rb + 2 <= s.len && s[rb + 1] == ':') {
                    opts.port = std.fmt.parseInt(u16, s[rb + 2 ..], 10) catch 5432;
                }
            }
        } else if (colon := std.mem.lastIndexOfScalar(u8, s, ':')) {
            opts.host = s[0..colon];
            opts.port = std.fmt.parseInt(u16, s[colon + 1 ..], 10) catch 5432;
        } else {
            opts.host = s;
        }
    }

    // Parse query params
    if (queryStr.len > 0) {
        let it = std.mem.splitScalar(u8, queryStr, '&');
        while (pair := it.next()) {
            const eq = std.mem.indexOfScalar(u8, pair, '=') orelse continue;
            const k = pair[0..eq];
            const v = pair[eq + 1 ..];
            if (eqIgnoreCase(k, "sslmode") || eqIgnoreCase(k, "ssl")) {
                opts.ssl = parseSslMode(v);
            } else if (eqIgnoreCase(k, "application_name")) {
                opts.applicationName = v;
            } else if (eqIgnoreCase(k, "connect_timeout")) {
                opts.connectTimeoutSec = std.fmt.parseInt(u32, v, 10) catch 30;
            } else if (eqIgnoreCase(k, "target_session_attrs")) {
                opts.targetSessionAttrs = v;
            }
        }
    }
    return opts;
}

/// PostgreSQL Authentication request codes (from `Authentication*` 'R' messages).
pub enum AuthKind {
    Ok = 0,
    CleartextPassword = 3,
    Md5Password = 5,
    Sasl = 10,
    SaslContinue = 11,
    SaslFinal = 12,
    Unknown = 255,
}

pub struct AuthRequest {
    pub kind: AuthKind = AuthKind.Unknown;
    pub md5Salt: [4]u8 = [0, 0, 0, 0];
    pub saslData: []const u8 = "";
}

pub fn parseAuthRequest(payload: []const u8): AuthRequest {
    if (payload.len < 4) return AuthRequest{};
    const code = (readU32BE(payload, 0) ?? 0);
    let req = AuthRequest{};
    switch (code) {
        0 => req.kind = AuthKind.Ok,
        3 => req.kind = AuthKind.CleartextPassword,
        5 => {
            req.kind = AuthKind.Md5Password;
            if (payload.len >= 8) {
                req.md5Salt[0] = payload[4];
                req.md5Salt[1] = payload[5];
                req.md5Salt[2] = payload[6];
                req.md5Salt[3] = payload[7];
            }
        },
        10 => {
            req.kind = AuthKind.Sasl;
            req.saslData = payload[4..];
        },
        11 => {
            req.kind = AuthKind.SaslContinue;
            req.saslData = payload[4..];
        },
        12 => {
            req.kind = AuthKind.SaslFinal;
            req.saslData = payload[4..];
        },
        else => req.kind = AuthKind.Unknown,
    }
    return req;
}

/// Compute PostgreSQL MD5 password hash: `"md5" + md5(md5(password + user) + salt)`.
pub fn computeMd5Password(alloc: std.mem.Allocator, user: string, password: string, salt: [4]u8): []u8! {
    let h1 = std.crypto.hash.Md5.init(.{});
    h1.update(password);
    h1.update(user);
    let d1: [16]u8 = undefined;
    h1.final(&d1);
    const hex1 = bytesToHexLower(&d1);

    let h2 = std.crypto.hash.Md5.init(.{});
    h2.update(&hex1);
    h2.update(&salt);
    let d2: [16]u8 = undefined;
    h2.final(&d2);
    const hex2 = bytesToHexLower(&d2);

    let out = try unsafe { alloc.alloc(u8, 3 + 32) };
    out[0] = 'm';
    out[1] = 'd';
    out[2] = '5';
    @memcpy(out[3..35], &hex2);
    return out;
}

fn bytesToHexLower(bytes: *const [16]u8): [32]u8 {
    const hex = "0123456789abcdef";
    let out: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 16) {
        out[i * 2] = hex[(bytes[i] >> 4) & 0x0f];
        out[i * 2 + 1] = hex[bytes[i] & 0x0f];
        i += 1;
    }
    return out;
}

fn hmac256Raw(key: []const u8, msg: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&out, msg, key);
    return out;
}

/// PBKDF2-HMAC-SHA256 Hi() function for SCRAM-SHA-256 (RFC 5802).
pub fn scramHi(password: []const u8, salt: []const u8, iterations: u32): [32]u8 {
    let uPrev: [32]u8 = undefined;
    let saltPlusOne: [260]u8 = undefined;
    const sLen = if (salt.len > 256) 256 else salt.len;
    @memcpy(saltPlusOne[0..sLen], salt[0..sLen]);
    saltPlusOne[sLen] = 0;
    saltPlusOne[sLen + 1] = 0;
    saltPlusOne[sLen + 2] = 0;
    saltPlusOne[sLen + 3] = 1;

    uPrev = hmac256Raw(password, saltPlusOne[0 .. sLen + 4]);
    let acc = uPrev;
    let iter: u32 = 1;
    while (iter < iterations) {
        uPrev = hmac256Raw(password, &uPrev);
        let j: usize = 0;
        while (j < 32) {
            acc[j] ^= uPrev[j];
            j += 1;
        }
        iter += 1;
    }
    return acc;
}

/// SCRAM-SHA-256 client authentication state machine (`Auth` in `src/startup.js`).
pub struct ScramClient {
    pub clientNonce: string;
    pub clientFirstBare: []u8;
    pub serverSignature: [32]u8;
    pub authenticated: bool;

    pub static fn init(clientNonce: string): ScramClient {
        return ScramClient{
            clientNonce: clientNonce,
            clientFirstBare: "",
            serverSignature: undefined,
            authenticated: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.clientFirstBare.len > 0) unsafe { alloc.free(_.clientFirstBare); }
    }

    /// Build GS2 SCRAM client-first-message (`n,,n=,r=<nonce>`).
    pub fn clientFirst(*_, alloc: std.mem.Allocator): []u8! {
        if (_.clientFirstBare.len > 0) unsafe { alloc.free(_.clientFirstBare); }
        _.clientFirstBare = try std.fmt.allocPrint(alloc, "n=,r={s}", .{ _.clientNonce });
        return std.fmt.allocPrint(alloc, "n,,{s}", .{ _.clientFirstBare });
    }

    /// Process server-first-message (`r=<nonce>,s=<b64salt>,i=<iter>`) and produce client-final-message.
    pub fn clientFinal(*_, alloc: std.mem.Allocator, password: string, serverFirst: string): []u8! {
        let serverNonce: string = "";
        let saltB64: string = "";
        let iterations: u32 = 4096;

        let it = std.mem.splitScalar(u8, serverFirst, ',');
        while (part := it.next()) {
            if (std.mem.startsWith(u8, part, "r=")) {
                serverNonce = part[2..];
            } else if (std.mem.startsWith(u8, part, "s=")) {
                saltB64 = part[2..];
            } else if (std.mem.startsWith(u8, part, "i=")) {
                iterations = std.fmt.parseInt(u32, part[2..], 10) catch 4096;
            }
        }

        const saltBytes = try decodeStandardAlloc(alloc, saltB64);
        defer { unsafe { alloc.free(saltBytes); } }

        const saltedPassword = scramHi(password, saltBytes, iterations);
        const clientKey = hmac256Raw(&saltedPassword, "Client Key");
        const storedKey = sha256(&clientKey);
        const serverKey = hmac256Raw(&saltedPassword, "Server Key");

        const clientFinalWithoutProof = try std.fmt.allocPrint(alloc, "c=biws,r={s}", .{ serverNonce });
        defer { unsafe { alloc.free(clientFinalWithoutProof); } }

        const authMessage = try std.fmt.allocPrint(
            alloc,
            "{s},{s},{s}",
            .{ _.clientFirstBare, serverFirst, clientFinalWithoutProof },
        );
        defer { unsafe { alloc.free(authMessage); } }

        const clientSig = hmac256Raw(storedKey, authMessage);
        _.serverSignature = hmac256Raw(&serverKey, authMessage);

        let clientProof: [32]u8 = undefined;
        let i: usize = 0;
        while (i < 32) {
            clientProof[i] = clientKey[i] ^ clientSig[i];
            i += 1;
        }

        const proofB64 = try encodeStandardAlloc(alloc, &clientProof);
        defer { unsafe { alloc.free(proofB64); } }

        return std.fmt.allocPrint(alloc, "{s},p={s}", .{ clientFinalWithoutProof, proofB64 });
    }

    /// Verify server-final-message (`v=<b64_server_sig>`).
    pub fn verifyServerFinal(*_, alloc: std.mem.Allocator, serverFinal: string): bool! {
        if (!std.mem.startsWith(u8, serverFinal, "v=")) return false;
        const expectedB64 = try encodeStandardAlloc(alloc, &_.serverSignature);
        defer { unsafe { alloc.free(expectedB64); } }
        const ok = std.mem.eql(u8, serverFinal[2..], expectedB64);
        _.authenticated = ok;
        return ok;
    }
}

/// Startup handshake phase (`src/startup.js`).
pub enum StartupPhase {
    Init = 0,
    SslNegotiating = 1,
    Authenticating = 2,
    Ready = 3,
    Failed = 4,
}

/// Stateful PostgreSQL startup session processor.
pub struct StartupSession {
    pub options: PostgresOptions;
    pub phase: StartupPhase;
    pub processId: i32;
    pub secretKey: i32;
    pub txStatus: TxIndicator;
    pub serverVersion: string;
    pub serverEncoding: string;
    pub scram: ScramClient;
    pub lastError: PostgresError?;

    pub static fn init(opts: PostgresOptions, nonce: string): StartupSession {
        return StartupSession{
            options: opts,
            phase: StartupPhase.Init,
            processId: 0,
            secretKey: 0,
            txStatus: TxIndicator.Idle,
            serverVersion: "",
            serverEncoding: "",
            scram: ScramClient.init(nonce),
            lastError: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scram.deinit(alloc);
    }

    /// Emit initial startup packet into `writer`.
    pub fn beginStartup(*_, alloc: std.mem.Allocator, writer: *WireWriter): void! {
        _.phase = StartupPhase.Authenticating;
        try writer.writeStartup(alloc, _.options.user, _.options.database, _.options.applicationName);
    }

    /// Process one backend frame during startup and emit any required auth response.
    pub fn handleFrame(*_, alloc: std.mem.Allocator, frame: BackendFrame, writer: *WireWriter): void! {
        switch (frame.tag) {
            BE_AUTH => {
                const req = parseAuthRequest(frame.payload);
                switch (req.kind) {
                    AuthKind.Ok => {},
                    AuthKind.CleartextPassword => {
                        try writer.writePassword(alloc, _.options.password);
                    },
                    AuthKind.Md5Password => {
                        const hash = try computeMd5Password(alloc, _.options.user, _.options.password, req.md5Salt);
                        defer { unsafe { alloc.free(hash); } }
                        try writer.writePassword(alloc, hash);
                    },
                    AuthKind.Sasl => {
                        const first = try _.scram.clientFirst(alloc);
                        defer { unsafe { alloc.free(first); } }
                        try writer.writeSaslInitialResponse(alloc, "SCRAM-SHA-256", first);
                    },
                    AuthKind.SaslContinue => {
                        const finalMsg = try _.scram.clientFinal(alloc, _.options.password, req.saslData);
                        defer { unsafe { alloc.free(finalMsg); } }
                        try writer.writeSaslResponse(alloc, finalMsg);
                    },
                    AuthKind.SaslFinal => {
                        const ok = try _.scram.verifyServerFinal(alloc, req.saslData);
                        if (!ok) {
                            _.phase = StartupPhase.Failed;
                            _.lastError = Errors.authFailed("SCRAM server signature mismatch");
                        }
                    },
                    AuthKind.Unknown => {
                        _.phase = StartupPhase.Failed;
                        _.lastError = Errors.authFailed("Unsupported PostgreSQL authentication method");
                    },
                }
            },
            BE_PARAM_STATUS => {
                const ps = parseParameterStatus(frame.payload);
                if (std.mem.eql(u8, ps.name, "server_version")) {
                    _.serverVersion = ps.value;
                } else if (std.mem.eql(u8, ps.name, "server_encoding")) {
                    _.serverEncoding = ps.value;
                }
            },
            BE_BACKEND_KEY_DATA => {
                const bkd = parseBackendKeyData(frame.payload);
                _.processId = bkd.processId;
                _.secretKey = bkd.secretKey;
            },
            BE_READY_FOR_QUERY => {
                _.txStatus = parseReadyForQuery(frame.payload);
                _.phase = StartupPhase.Ready;
            },
            BE_ERROR_RESPONSE => {
                _.lastError = parseErrorFields(frame.payload);
                _.phase = StartupPhase.Failed;
            },
            else => {},
        }
    }
}
