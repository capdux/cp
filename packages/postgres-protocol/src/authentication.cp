// Authentication and password hashing — 1:1 port of crates.io/postgres-protocol@0.6.13
// `authentication/mod.rs`, `authentication/sasl.rs`, and `password/mod.rs`.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { writeLowerHex } from "./buf.cp";

pub const SCRAM_SHA_256: []const u8 = "SCRAM-SHA-256";
pub const SCRAM_SHA_256_PLUS: []const u8 = "SCRAM-SHA-256-PLUS";

pub const SCRAM_DEFAULT_ITERATIONS: u32 = 4096;
pub const SCRAM_DEFAULT_SALT_LEN: usize = 16;
const NONCE_LEN: usize = 18;
const SHA256_LEN: usize = 32;

/// Hashes `password` with `username` and a 4-byte `salt` for PostgreSQL MD5 authentication.
///
/// Format: `"md5" + hex(md5(hex(md5(password || username)) || salt))`
/// Mirrors `postgres_protocol::authentication::md5_hash`.
pub fn md5Hash(
    alloc: std.mem.Allocator,
    password: []const u8,
    username: []const u8,
    salt: [4]u8,
): ![]u8 {
    let h1 = std.crypto.hash.Md5.init(.{});
    h1.update(password);
    h1.update(username);
    let d1: [16]u8 = undefined;
    h1.final(&d1);

    let hex1: [32]u8 = undefined;
    * = writeLowerHex(&hex1, &d1);

    let h2 = std.crypto.hash.Md5.init(.{});
    h2.update(&hex1);
    h2.update(&salt);
    let d2: [16]u8 = undefined;
    h2.final(&d2);

    let out = try unsafe { alloc.alloc(u8, 35) };
    out[0] = 'm';
    out[1] = 'd';
    out[2] = '5';
    * = writeLowerHex(out[3..35], &d2);
    return out;
}

/// Computes SHA-256 of `data`.
pub fn sha256(data: []const u8): [SHA256_LEN]u8 {
    let h = std.crypto.hash.sha2.Sha256.init(.{});
    h.update(data);
    let out: [SHA256_LEN]u8 = undefined;
    h.final(&out);
    return out;
}

/// Computes HMAC-SHA-256 of `msg` with `key`.
pub fn hmacSha256(key: []const u8, msg: []const u8): [SHA256_LEN]u8 {
    let mac = std.crypto.auth.hmac.sha2.HmacSha256.init(key);
    mac.update(msg);
    let out: [SHA256_LEN]u8 = undefined;
    mac.final(&out);
    return out;
}

/// Computes `PBKDF2-HMAC-SHA-256(password, salt, iterations)` per RFC 5802 `Hi()`.
pub fn scramHi(password: []const u8, salt: []const u8, iterations: u32): [SHA256_LEN]u8 {
    let mac = std.crypto.auth.hmac.sha2.HmacSha256.init(password);
    mac.update(salt);
    const one_be: [4]u8 = [0, 0, 0, 1];
    mac.update(&one_be);
    let u_prev: [SHA256_LEN]u8 = undefined;
    mac.final(&u_prev);

    let result = u_prev;
    let iter: u32 = 1;
    while (iter < iterations) {
        u_prev = hmacSha256(password, &u_prev);
        for (i of 0..SHA256_LEN) {
            result[i] ^= u_prev[i];
        }
        iter += 1;
    }
    return result;
}

fn xorBytes32(a: [SHA256_LEN]u8, b: [SHA256_LEN]u8): [SHA256_LEN]u8 {
    let out: [SHA256_LEN]u8 = undefined;
    for (i of 0..SHA256_LEN) {
        out[i] = a[i] ^ b[i];
    }
    return out;
}

fn constantTimeEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    for (i of 0..a.len) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

fn base64EncodeAlloc(alloc: std.mem.Allocator, src: []const u8): ![]u8 {
    const enc_len = std.base64.standard.Encoder.calcSize(src.len);
    const out = try unsafe { alloc.alloc(u8, enc_len) };
    * = std.base64.standard.Encoder.encode(out, src);
    return out;
}

fn base64DecodeAlloc(alloc: std.mem.Allocator, src: []const u8): ![]u8 {
    const dec_len = std.base64.standard.Decoder.calcSizeForSlice(src) catch return error.InvalidBase64;
    const out = try unsafe { alloc.alloc(u8, dec_len) };
    errdefer { unsafe { alloc.free(out); } }
    std.base64.standard.Decoder.decode(out, src) catch return error.InvalidBase64;
    return out;
}

/// Encrypts a password using MD5 with the username as salt for `ALTER USER ... PASSWORD`.
/// Mirrors `postgres_protocol::password::md5`.
pub fn passwordMd5(alloc: std.mem.Allocator, password: []const u8, username: []const u8): ![]u8 {
    let h = std.crypto.hash.Md5.init(.{});
    h.update(password);
    h.update(username);
    let digest: [16]u8 = undefined;
    h.final(&digest);

    let out = try unsafe { alloc.alloc(u8, 35) };
    out[0] = 'm';
    out[1] = 'd';
    out[2] = '5';
    * = writeLowerHex(out[3..35], &digest);
    return out;
}

/// Encrypts a password using SCRAM-SHA-256 with a caller-provided 16-byte salt.
/// Format: `SCRAM-SHA-256$<iterations>:<salt_b64>$<stored_key_b64>:<server_key_b64>`
/// Mirrors `postgres_protocol::password::scram_sha_256_salt`.
pub fn passwordScramSha256Salt(
    alloc: std.mem.Allocator,
    password: []const u8,
    salt: [SCRAM_DEFAULT_SALT_LEN]u8,
): ![]u8 {
    const salted_password = scramHi(password, &salt, SCRAM_DEFAULT_ITERATIONS);
    const client_key = hmacSha256(&salted_password, "Client Key");
    const stored_key = sha256(&client_key);
    const server_key = hmacSha256(&salted_password, "Server Key");

    const salt_b64 = try base64EncodeAlloc(alloc, &salt);
    defer { unsafe { alloc.free(salt_b64); } }
    const stored_b64 = try base64EncodeAlloc(alloc, &stored_key);
    defer { unsafe { alloc.free(stored_b64); } }
    const server_b64 = try base64EncodeAlloc(alloc, &server_key);
    defer { unsafe { alloc.free(server_b64); } }

    return std.fmt.allocPrint(
        alloc,
        "SCRAM-SHA-256${d}:{s}${s}:{s}",
        .{ SCRAM_DEFAULT_ITERATIONS, salt_b64, stored_b64, server_b64 },
    );
}

/// Encrypts a password using SCRAM-SHA-256 with a deterministic-seeded or OS-random salt.
/// Mirrors `postgres_protocol::password::scram_sha_256`.
pub fn passwordScramSha256(alloc: std.mem.Allocator, password: []const u8, seed: u64): ![]u8 {
    let prng = std.Random.DefaultPrng.init(seed);
    const rand = prng.random();
    let salt: [SCRAM_DEFAULT_SALT_LEN]u8 = undefined;
    rand.bytes(&salt);
    return passwordScramSha256Salt(alloc, password, salt);
}

/// Channel binding configuration for SCRAM-SHA-256 / SCRAM-SHA-256-PLUS.
/// Mirrors `postgres_protocol::authentication::sasl::ChannelBinding`.
pub const ChannelBinding = union(enum) {
    Unsupported: void,
    Unrequested: void,
    TlsServerEndPoint: []const u8,

    pub static fn unsupported(): ChannelBinding {
        return .Unsupported;
    }

    pub static fn unrequested(): ChannelBinding {
        return .Unrequested;
    }

    pub static fn tlsServerEndPoint(data: []const u8): ChannelBinding {
        return ChannelBinding { TlsServerEndPoint: data };
    }

    pub fn gs2Header(): []const u8 {
        return switch (_.*) {
            .Unsupported => "n,,",
            .Unrequested => "y,,",
            .TlsServerEndPoint => "p=tls-server-end-point,,",
        };
    }
};

/// RFC 4013 SASLprep normalization helper for SCRAM-SHA-256 passwords.
///
/// Mirrors libpq `PQencryptPasswordConn()` and `postgres_protocol::password::scram_sha_256_salt`:
/// - Rejects embedded NUL or ASCII control characters (C.2.1), falling back to raw bytes.
/// - Strips commonly mapped-to-nothing soft hyphen (U+00AD) and zero-width characters.
/// - Maps non-ASCII space characters (e.g. U+00A0 NBSP) to ASCII space (0x20).
/// - Validates UTF-8; if invalid, returns a copy of the original byte sequence.
pub fn saslPrep(alloc: std.mem.Allocator, password: []const u8): ![]u8 {
    if (!std.unicode.utf8ValidateSlice(password)) {
        return unsafe { alloc.dupe(u8, password) };
    }
    let out = OwnedBytes.init(alloc);
    try out.reserve(password.len);

    let i: usize = 0;
    while (i < password.len) {
        const b = password[i];
        if (b < 0x80) {
            // Reject ASCII control characters (RFC 4013 C.2.1) by falling back to raw bytes.
            if (b <= 0x1F or b == 0x7F) {
                out.deinit();
                return unsafe { alloc.dupe(u8, password) };
            }
            try out.appendByte(b);
            i += 1;
        } else {
            const seq_len = std.unicode.utf8ByteSequenceLength(b) catch {
                out.deinit();
                return unsafe { alloc.dupe(u8, password) };
            };
            if (i + seq_len > password.len) {
                out.deinit();
                return unsafe { alloc.dupe(u8, password) };
            }
            const cp = std.unicode.utf8Decode(password[i .. i + seq_len]) catch {
                out.deinit();
                return unsafe { alloc.dupe(u8, password) };
            };
            // RFC 4013 B.1 commonly mapped to nothing
            if (cp == 0x00AD or cp == 0x034F or cp == 0x1806 or cp == 0x200B or cp == 0x200C or cp == 0x200D or cp == 0x2060 or cp == 0xFEFF) {
                i += seq_len;
                continue;
            }
            // RFC 4013 C.1.2 non-ASCII space -> ASCII space
            if (cp == 0x00A0 or cp == 0x1680 or (cp >= 0x2000 and cp <= 0x200A) or cp == 0x202F or cp == 0x205F or cp == 0x3000) {
                try out.appendByte(' ');
                i += seq_len;
                continue;
            }
            // RFC 4013 C.2.2 non-ASCII control characters -> fallback to raw bytes
            if ((cp >= 0x0080 and cp <= 0x009F) or cp == 0x06DD or cp == 0x070F or cp == 0x180E) {
                out.deinit();
                return unsafe { alloc.dupe(u8, password) };
            }
            try out.appendSlice(password[i .. i + seq_len]);
            i += seq_len;
        }
    }
    return out.toOwnedSlice();
}

/// Internal state of `ScramSha256`.
pub enum ScramState {
    ClientFirst,
    ClientFinal,
    ServerFinal,
    Finished,
}

/// Client-side SCRAM-SHA-256 / SCRAM-SHA-256-PLUS state machine (RFC 5802 / RFC 7677).
///
/// Mirrors `postgres_protocol::authentication::sasl::ScramSha256`.
pub struct ScramSha256 {
    pub alloc: std.mem.Allocator,
    pub password: []u8,
    pub channel_binding_kind: u8, // 0=Unsupported, 1=Unrequested, 2=TlsServerEndPoint
    pub channel_binding_data: []u8,
    pub nonce: []u8,
    pub client_first_bare: []u8,
    pub current_message: []u8,
    pub expected_server_sig: [SHA256_LEN]u8,
    pub state: ScramState,

    /// Creates a new `ScramSha256` session with a caller-supplied printable ASCII nonce.
    pub static fn newWithNonce(
        alloc: std.mem.Allocator,
        password: []const u8,
        channel_binding: ChannelBinding,
        nonce: []const u8,
    ): !ScramSha256 {
        const pwd_copy = try unsafe { alloc.dupe(u8, password) };
        errdefer { unsafe { alloc.free(pwd_copy); } }

        const nonce_copy = try unsafe { alloc.dupe(u8, nonce) };
        errdefer { unsafe { alloc.free(nonce_copy); } }

        let cb_kind: u8 = 0;
        let cb_data: []u8 = try unsafe { alloc.alloc(u8, 0) };
        switch (channel_binding) {
            .Unsupported => { cb_kind = 0; },
            .Unrequested => { cb_kind = 1; },
            .TlsServerEndPoint => |d| {
                cb_kind = 2;
                unsafe { alloc.free(cb_data); }
                cb_data = try unsafe { alloc.dupe(u8, d) };
            },
        }
        errdefer { unsafe { alloc.free(cb_data); } }

        const bare = try std.fmt.allocPrint(alloc, "n=,r={s}", .{nonce_copy});
        errdefer { unsafe { alloc.free(bare); } }

        const gs2 = channel_binding.gs2Header();
        const first_msg = try std.fmt.allocPrint(alloc, "{s}{s}", .{ gs2, bare });
        errdefer { unsafe { alloc.free(first_msg); } }

        const zero_sig: [SHA256_LEN]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        return ScramSha256 {
            alloc: alloc,
            password: pwd_copy,
            channel_binding_kind: cb_kind,
            channel_binding_data: cb_data,
            nonce: nonce_copy,
            client_first_bare: bare,
            current_message: first_msg,
            expected_server_sig: zero_sig,
            state: ScramState.ClientFirst,
        };
    }

    /// Creates a new `ScramSha256` session with a generated base64 nonce.
    pub static fn new(
        alloc: std.mem.Allocator,
        password: []const u8,
        channel_binding: ChannelBinding,
        seed: u64,
    ): !ScramSha256 {
        let prng = std.Random.DefaultPrng.init(seed);
        const rand = prng.random();
        let raw_nonce: [NONCE_LEN]u8 = undefined;
        rand.bytes(&raw_nonce);
        const nonce_b64 = try base64EncodeAlloc(alloc, &raw_nonce);
        defer { unsafe { alloc.free(nonce_b64); } }
        return ScramSha256.newWithNonce(alloc, password, channel_binding, nonce_b64);
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.password); }
        unsafe { _.alloc.free(_.channel_binding_data); }
        unsafe { _.alloc.free(_.nonce); }
        unsafe { _.alloc.free(_.client_first_bare); }
        unsafe { _.alloc.free(_.current_message); }
    }

    /// Returns the message to send to the server for the current handshake step.
    pub fn message(): []const u8 {
        return _.current_message;
    }

    /// Processes the server-first message (`r=<nonce>,s=<salt_b64>,i=<iterations>`) and
    /// prepares the client-final message (`c=<cb_b64>,r=<nonce>,p=<proof_b64>`).
    pub fn update(*_, server_first: []const u8): !void {
        if (_.state != ScramState.ClientFirst) {
            return error.InvalidScramState;
        }

        let server_nonce: ([]const u8)? = null;
        let salt_b64: ([]const u8)? = null;
        let iterations: u32? = null;

        let it = std.mem.splitScalar(u8, server_first, ',');
        while (part := it.next()) {
            if (part.len < 2 or part[1] != '=') {
                return error.InvalidServerFirst;
            }
            const key = part[0];
            const val = part[2..];
            if (key == 'r') {
                server_nonce = val;
            } else if (key == 's') {
                salt_b64 = val;
            } else if (key == 'i') {
                iterations = std.fmt.parseInt(u32, val, 10) catch return error.InvalidIterations;
            } else if (key == 'm') {
                return error.UnsupportedExtension;
            }
        }

        const r_nonce = server_nonce orelse return error.InvalidServerFirst;
        const s_b64 = salt_b64 orelse return error.InvalidServerFirst;
        const iter_count = iterations orelse return error.InvalidServerFirst;

        if (iter_count == 0) {
            return error.InvalidIterations;
        }
        if (!std.mem.startsWith(u8, r_nonce, _.nonce)) {
            return error.InvalidNonce;
        }

        const salt = try base64DecodeAlloc(_.alloc, s_b64);
        defer { unsafe { _.alloc.free(salt); } }

        // Compute channel binding input: gs2-header || cb-data
        const gs2: []const u8 = if (_.channel_binding_kind == 0)
            "n,,"
        else if (_.channel_binding_kind == 1)
            "y,,"
        else
            "p=tls-server-end-point,,";

        const cb_raw = try unsafe { _.alloc.alloc(u8, gs2.len + _.channel_binding_data.len) };
        defer { unsafe { _.alloc.free(cb_raw); } }
        @memcpy(cb_raw[0..gs2.len], gs2);
        if (_.channel_binding_data.len > 0) {
            @memcpy(cb_raw[gs2.len..], _.channel_binding_data);
        }
        const cb_b64 = try base64EncodeAlloc(_.alloc, cb_raw);
        defer { unsafe { _.alloc.free(cb_b64); } }

        const client_final_without_proof = try std.fmt.allocPrint(
            _.alloc,
            "c={s},r={s}",
            .{ cb_b64, r_nonce },
        );
        defer { unsafe { _.alloc.free(client_final_without_proof); } }

        const auth_message = try std.fmt.allocPrint(
            _.alloc,
            "{s},{s},{s}",
            .{ _.client_first_bare, server_first, client_final_without_proof },
        );
        defer { unsafe { _.alloc.free(auth_message); } }

        const salted_password = scramHi(_.password, salt, iter_count);
        const client_key = hmacSha256(&salted_password, "Client Key");
        const stored_key = sha256(&client_key);
        const client_sig = hmacSha256(&stored_key, auth_message);
        const client_proof = xorBytes32(client_key, client_sig);

        const server_key = hmacSha256(&salted_password, "Server Key");
        _.expected_server_sig = hmacSha256(&server_key, auth_message);

        const proof_b64 = try base64EncodeAlloc(_.alloc, &client_proof);
        defer { unsafe { _.alloc.free(proof_b64); } }

        const next_msg = try std.fmt.allocPrint(
            _.alloc,
            "{s},p={s}",
            .{ client_final_without_proof, proof_b64 },
        );
        unsafe { _.alloc.free(_.current_message); }
        _.current_message = next_msg;
        _.state = ScramState.ClientFinal;
    }

    /// Verifies the server-final message (`v=<server_sig_b64>`).
    pub fn finish(*_, server_final: []const u8): !void {
        if (_.state != ScramState.ClientFinal) {
            return error.InvalidScramState;
        }
        if (server_final.len < 2 or server_final[0] != 'v' or server_final[1] != '=') {
            return error.InvalidServerFinal;
        }
        const v_b64 = server_final[2..];
        const decoded = try base64DecodeAlloc(_.alloc, v_b64);
        defer { unsafe { _.alloc.free(decoded); } }

        if (!constantTimeEql(decoded, &_.expected_server_sig)) {
            return error.InvalidServerSignature;
        }
        _.state = ScramState.Finished;
    }
}
