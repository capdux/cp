// packages/chromium-bidi/src/cdp_security_domain.cp
// TLS/Certificate override policy & Security domain state (`acceptInsecureCerts`).

const std = @import("std");
import { ManagedVec } from "cap:col";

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
    pub userContextIds: ManagedVec<string>;
    pub userContextFlags: ManagedVec<bool>;
    pub certErrors: ManagedVec<CertificateErrorEvent>;

    pub static fn init(globalAcceptInsecure: bool): SecurityPolicyManager {
        return SecurityPolicyManager{
            globalAcceptInsecure: globalAcceptInsecure,
            userContextIds: ManagedVec<string>.init(std.heap.page_allocator),
            userContextFlags: ManagedVec<bool>.init(std.heap.page_allocator),
            certErrors: ManagedVec<CertificateErrorEvent>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.userContextIds.deinit();
        _.userContextFlags.deinit();
        _.certErrors.deinit();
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
        if (_.userContextIds.capacity() == 0) _.userContextIds.alloc = alloc;
        if (_.userContextFlags.capacity() == 0) _.userContextFlags.alloc = alloc;
        try _.userContextIds.push(ucId);
        try _.userContextFlags.push(accept);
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
        if (_.certErrors.capacity() == 0) _.certErrors.alloc = alloc;
        try _.certErrors.push(CertificateErrorEvent{
            eventId: eventId,
            errorType: errType,
            requestUrl: url,
            autoContinued: cont,
        });
        return cont;
    }
}
