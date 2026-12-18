// packages/chromium-bidi/src/cdp_security_domain.cp
// TLS/Certificate override policy & Security domain state (`acceptInsecureCerts`).

const std = @import("std");

/// Browser security state reported by CDP `Security.securityStateChanged`.
pub enum SecurityState {
    Unknown = 0,
    Neutral = 1,
    Insecure = 2,
    Secure = 3,
    Info = 4,
    InsecureBroken = 5,
}

/// Recorded certificate warning/error during navigation.
pub struct CertificateErrorEvent {
    pub eventId: i64 = 0;
    pub errorType: string = "";
    pub requestUrl: string = "";
    pub autoContinued: bool = false;
}

/// Per-user-context `acceptInsecureCerts` policy manager.
pub struct SecurityPolicyManager {
    pub globalAcceptInsecure: bool;
    pub userContextIds: std.ArrayListUnmanaged(string);
    pub userContextFlags: std.ArrayListUnmanaged(bool);
    pub certErrors: std.ArrayListUnmanaged(CertificateErrorEvent);

    pub static fn init(globalAcceptInsecure: bool): SecurityPolicyManager {
        return SecurityPolicyManager{
            globalAcceptInsecure: globalAcceptInsecure,
            userContextIds: .empty,
            userContextFlags: .empty,
            certErrors: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.userContextIds.deinit(alloc);
        _.userContextFlags.deinit(alloc);
        _.certErrors.deinit(alloc);
    }

    pub fn setForUserContext(*_, alloc: std.mem.Allocator, ucId: string, accept: bool): void! {
        let i: usize = 0;
        while (i < _.userContextIds.items.len) {
            if (std.mem.eql(u8, _.userContextIds.items[i], ucId)) {
                _.userContextFlags.items[i] = accept;
                return;
            }
            i += 1;
        }
        try _.userContextIds.append(alloc, ucId);
        try _.userContextFlags.append(alloc, accept);
    }

    pub fn shouldAcceptInsecure(ucId: string): bool {
        let i: usize = 0;
        while (i < _.userContextIds.items.len) {
            if (std.mem.eql(u8, _.userContextIds.items[i], ucId)) {
                return _.userContextFlags.items[i];
            }
            i += 1;
        }
        return _.globalAcceptInsecure;
    }

    /// Record a certificate error and decide whether to auto-continue based on policy.
    pub fn onCertificateError(*_, alloc: std.mem.Allocator, ucId: string, eventId: i64, errType: string, url: string): bool! {
        const cont = _.shouldAcceptInsecure(ucId);
        try _.certErrors.append(alloc, CertificateErrorEvent{
            eventId: eventId,
            errorType: errType,
            requestUrl: url,
            autoContinued: cont,
        });
        return cont;
    }
}
