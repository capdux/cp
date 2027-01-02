// packages/chromium-bidi/src/acl_security.cp
// Pure-CP port of `src/bidiMapper/modules/session/AclManager.js`:
// Access control policy for WebDriver BiDi commands/events, domain allow/deny rules, and audit trail.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { extractBidiDomain } from "./protocol_errors.cp";

/// ACL rule action.
pub enum AclEffect {
    Allow = 0,
    Deny = 1,
}

/// Single ACL policy rule matching either an exact method or an entire domain (`"network.*"` / `"*"`).
pub struct AclRule {
    pub pattern: string = "*";
    pub effect: AclEffect = AclEffect.Allow;
    pub reason: string = "";
}

/// Audit log record emitted on ACL checks.
pub struct AclAuditEntry {
    pub method: string = "";
    pub clientId: string = "";
    pub allowed: bool = true;
    pub matchedPattern: string = "";
}

/// WebDriver BiDi command/event Access Control Manager (`AclManager.js`).
pub struct AclManager {
    pub defaultEffect: AclEffect;
    pub rules: ManagedVec<AclRule>;
    pub auditLog: ManagedVec<AclAuditEntry>;
    pub deniedCount: u64;

    pub static fn init(defaultEffect: AclEffect): AclManager {
        return AclManager{
            defaultEffect: defaultEffect,
            rules: ManagedVec<AclRule>.init(std.heap.page_allocator),
            auditLog: ManagedVec<AclAuditEntry>.init(std.heap.page_allocator),
            deniedCount: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.rules.deinit();
        _.auditLog.deinit();
    }

    pub fn addRule(*_, alloc: std.mem.Allocator, pattern: string, effect: AclEffect, reason: string): void! {
        if (_.rules.capacity() == 0) _.rules.alloc = alloc;
        try _.rules.push(AclRule{
            pattern: pattern,
            effect: effect,
            reason: reason,
        });
    }

    /// Evaluate whether `method` is permitted for `clientId` (explicit deny wins over allow).
    pub fn checkAccess(*_, alloc: std.mem.Allocator, clientId: string, method: string): bool! {
        let matchedAllow = false;
        let matchedPat: string = "";

        let i: usize = 0;
        while (i < _.rules.items.len) {
            const r = _.rules.items[i];
            if (aclPatternMatches(r.pattern, method)) {
                if (r.effect == AclEffect.Deny) {
                    _.deniedCount += 1;
                    if (_.auditLog.capacity() == 0) _.auditLog.alloc = alloc;
                    try _.auditLog.push(AclAuditEntry{
                        method: method,
                        clientId: clientId,
                        allowed: false,
                        matchedPattern: r.pattern,
                    });
                    return false;
                }
                matchedAllow = true;
                matchedPat = r.pattern;
            }
            i += 1;
        }

        const allowed = if (matchedAllow) true else (_.defaultEffect == AclEffect.Allow);
        if (!allowed) _.deniedCount += 1;
        if (_.auditLog.capacity() == 0) _.auditLog.alloc = alloc;
        try _.auditLog.push(AclAuditEntry{
            method: method,
            clientId: clientId,
            allowed: allowed,
            matchedPattern: matchedPat,
        });
        return allowed;
    }
}

/// Match ACL pattern (`"*"`, `"network.*"`, `"cdp.*"`, or exact `"browser.close"`).
pub fn aclPatternMatches(pattern: string, method: string): bool {
    if (std.mem.eql(u8, pattern, "*")) return true;
    if (std.mem.eql(u8, pattern, method)) return true;
    if (std.mem.endsWith(u8, pattern, ".*")) {
        const domain = pattern[0 .. pattern.len - 2];
        return std.mem.eql(u8, extractBidiDomain(method), domain);
    }
    return false;
}
