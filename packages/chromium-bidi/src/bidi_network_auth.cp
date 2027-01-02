// packages/chromium-bidi/src/bidi_network_auth.cp
// HTTP `WWW-Authenticate` / `Proxy-Authenticate` challenge parser and `network.authRequired` loop guard.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { trim, eqIgnoreCase } from "cap:ascii";
import { AuthChallengeInfo } from "./network_request_fsm.cp";

/// Parse an HTTP `WWW-Authenticate` or `Proxy-Authenticate` header (`Basic realm="Admin Area"`).
pub fn parseAuthenticateHeader(header: string, isProxy: bool, origin: string): AuthChallengeInfo? {
    const s = trim(header);
    if (s.len == 0) return null;

    let schemeEnd: usize = 0;
    while (schemeEnd < s.len && s[schemeEnd] != ' ' && s[schemeEnd] != '\t') {
        schemeEnd += 1;
    }
    const scheme = s[0..schemeEnd];
    if (scheme.len == 0) return null;

    let realm: string = "";
    const rest = trim(s[schemeEnd..]);
    if (rPos := findRealmPos(rest)) {
        const afterEq = trim(rest[rPos..]);
        if (afterEq.len >= 2 && afterEq[0] == '"') {
            if (closeQ := std.mem.indexOfScalarPos(u8, afterEq, 1, '"')) {
                realm = afterEq[1..closeQ];
            }
        } else {
            let end: usize = 0;
            while (end < afterEq.len && afterEq[end] != ',' && afterEq[end] != ' ') end += 1;
            realm = afterEq[0..end];
        }
    }

    return AuthChallengeInfo{
        scheme: scheme,
        realm: realm,
        isProxy: isProxy,
        origin: origin,
    };
}

fn findRealmPos(s: string): usize? {
    let i: usize = 0;
    while (i + 6 <= s.len) {
        if (eqIgnoreCase(s[i .. i + 6], "realm=")) return i + 6;
        i += 1;
    }
    return null;
}

/// Tracks per-request auth challenge attempts to prevent infinite 401/407 credential retry loops.
pub struct AuthAttemptRecord {
    pub requestId: string = "";
    pub attempts: u32 = 0;
    pub lastScheme: string = "";
}

pub struct AuthAttemptTracker {
    pub records: ManagedVec<AuthAttemptRecord>;
    pub maxAttemptsPerRequest: u32;

    pub static fn init(maxAttempts: u32): AuthAttemptTracker {
        return AuthAttemptTracker{
            records: ManagedVec<AuthAttemptRecord>.init(std.heap.page_allocator),
            maxAttemptsPerRequest: if (maxAttempts > 0) maxAttempts else 3,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.records.deinit();
    }

    /// Record an auth attempt; returns `true` if within limit, `false` if loop threshold exceeded.
    pub fn recordAttempt(*_, alloc: std.mem.Allocator, requestId: string, scheme: string): bool! {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (std.mem.eql(u8, _.records.items[i].requestId, requestId)) {
                _.records.items[i].attempts += 1;
                _.records.items[i].lastScheme = scheme;
                return _.records.items[i].attempts <= _.maxAttemptsPerRequest;
            }
            i += 1;
        }
        if (_.records.capacity() == 0) _.records.alloc = alloc;
        try _.records.push(AuthAttemptRecord{
            requestId: requestId,
            attempts: 1,
            lastScheme: scheme,
        });
        return true;
    }

    pub fn attemptsFor(requestId: string): u32 {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (std.mem.eql(u8, _.records.items[i].requestId, requestId)) return _.records.items[i].attempts;
            i += 1;
        }
        return 0;
    }
}
