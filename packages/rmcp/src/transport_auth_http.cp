// packages/rmcp/src/transport_auth_http.cp — OAuth 2.1 / PKCE, MCP HTTP Headers, SSE Framing & Session Manager

const std = @import("std");

pub const HEADER_MCP_SESSION_ID: []const u8 = "Mcp-Session-Id";
pub const HEADER_MCP_PROTOCOL_VERSION: []const u8 = "MCP-Protocol-Version";
pub const HEADER_LAST_EVENT_ID: []const u8 = "Last-Event-ID";
pub const HEADER_CONTENT_TYPE_JSON: []const u8 = "application/json";
pub const HEADER_CONTENT_TYPE_SSE: []const u8 = "text/event-stream";

pub enum AuthGrantType {
    AuthorizationCode,
    ClientCredentials,
    RefreshToken,
    JwtBearer,
}

pub struct OAuthMetadata {
    pub issuer: []const u8;
    pub authorization_endpoint: []const u8;
    pub token_endpoint: []const u8;
    pub registration_endpoint: ([]const u8)?;
    pub pkce_s256_supported: bool;

    pub static fn init(issuer: []const u8, auth_ep: []const u8, token_ep: []const u8): OAuthMetadata {
        return OAuthMetadata {
            issuer: issuer,
            authorization_endpoint: auth_ep,
            token_endpoint: token_ep,
            registration_endpoint: null,
            pkce_s256_supported: true,
        };
    }

    pub fn validate(): bool {
        return _.issuer.len > 0 && _.authorization_endpoint.len > 0 && _.token_endpoint.len > 0;
    }
}

pub struct OAuthToken {
    pub access_token: []const u8;
    pub token_type: []const u8;
    pub expires_in_secs: u64;
    pub issued_at_secs: u64;
    pub refresh_token: ([]const u8)?;
    pub scope: ([]const u8)?;

    pub static fn bearer(token: []const u8, expires_in: u64, now_secs: u64): OAuthToken {
        return OAuthToken {
            access_token: token,
            token_type: "Bearer",
            expires_in_secs: expires_in,
            issued_at_secs: now_secs,
            refresh_token: null,
            scope: null,
        };
    }

    pub fn isExpired(now_secs: u64, skew_secs: u64): bool {
        return now_secs + skew_secs >= _.issued_at_secs + _.expires_in_secs;
    }
}

pub struct PkceChallenge {
    pub verifier_buf: [64]u8;
    pub verifier_len: usize;
    pub challenge_hex_buf: [64]u8;
    pub challenge_len: usize;
    pub method: []const u8;

    pub static fn generate(seed: []const u8): PkceChallenge {
        let p = std.mem.zeroes(PkceChallenge);
        let vn = if (seed.len < 64) seed.len else 64;
        @memcpy(p.verifier_buf[0..vn], seed[0..vn]);
        p.verifier_len = vn;
        // SHA-256 digest of verifier for S256 PKCE
        let digest = std.mem.zeroes([32]u8);
        std.crypto.hash.sha2.Sha256.hash(seed[0..vn], &digest, .{});
        let hex_chars = "0123456789abcdef";
        let i: usize = 0;
        while (i < 32) {
            p.challenge_hex_buf[i * 2] = hex_chars[(digest[i] >> 4) & 0x0F];
            p.challenge_hex_buf[i * 2 + 1] = hex_chars[digest[i] & 0x0F];
            i += 1;
        }
        p.challenge_len = 64;
        p.method = "S256";
        return p;
    }

    pub fn verifier(*_): []const u8 { return _.verifier_buf[0.._.verifier_len]; }
    pub fn challengeHex(*_): []const u8 { return _.challenge_hex_buf[0.._.challenge_len]; }
}

pub struct SseEvent {
    pub event_type: []const u8;
    pub event_id: []const u8;
    pub data: []const u8;
    pub retry_ms: u64;

    pub static fn parse(frame: []const u8): SseEvent {
        let ev = SseEvent { event_type: "message", event_id: "", data: "", retry_ms: 0 };
        let pos: usize = 0;
        while (pos < frame.len) {
            let start = pos;
            while (pos < frame.len && frame[pos] != '\n') { pos += 1; }
            let line = std.mem.trimEnd(u8, frame[start..pos], "\r");
            if (pos < frame.len) { pos += 1; }
            if (std.mem.startsWith(u8, line, "event:")) {
                ev.event_type = std.mem.trimStart(u8, line[6..line.len], " ");
            } else if (std.mem.startsWith(u8, line, "id:")) {
                ev.event_id = std.mem.trimStart(u8, line[3..line.len], " ");
            } else if (std.mem.startsWith(u8, line, "data:")) {
                ev.data = std.mem.trimStart(u8, line[5..line.len], " ");
            } else if (std.mem.startsWith(u8, line, "retry:")) {
                let rs = std.mem.trimStart(u8, line[6..line.len], " ");
                ev.retry_ms = std.fmt.parseInt(u64, rs, 10) catch 0;
            }
        }
        return ev;
    }

    pub fn format(out: []u8): usize {
        let s = std.fmt.bufPrint(out, "id: {s}\nevent: {s}\ndata: {s}\n\n", .{ _.event_id, _.event_type, _.data }) catch return 0;
        return s.len;
    }
}

pub struct HttpSession {
    pub session_id: []const u8;
    pub protocol_version: []const u8;
    pub last_event_id: u64;
    pub active: bool;
    pub created_at: u64;

    pub static fn init(sid: []const u8, ver: []const u8, ts: u64): HttpSession {
        return HttpSession { session_id: sid, protocol_version: ver, last_event_id: 0, active: true, created_at: ts };
    }
}

pub struct LocalSessionManager {
    pub sessions: [32]HttpSession;
    pub count: usize;

    pub static fn init(): LocalSessionManager { return std.mem.zeroes(LocalSessionManager); }

    pub fn createSession(*_, sid: []const u8, ver: []const u8, ts: u64): bool {
        if (_.count >= 32) { return false; }
        _.sessions[_.count] = HttpSession.init(sid, ver, ts);
        _.count += 1;
        return true;
    }

    pub fn hasSession(sid: []const u8): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.sessions[i].active && std.mem.eql(u8, _.sessions[i].session_id, sid)) { return true; }
            i += 1;
        }
        return false;
    }

    pub fn closeSession(*_, sid: []const u8): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.sessions[i].active && std.mem.eql(u8, _.sessions[i].session_id, sid)) {
                _.sessions[i].active = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn activeCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.count) { if (_.sessions[i].active) { c += 1; } i += 1; }
        return c;
    }
}
