// packages/chromium-bidi/src/network_interceptor_engine.cp
// Deep port of `NetworkProcessor.js` + `NetworkStorage.js` interception & extra-headers engine:
// ExtraHeadersRegistry (context > userContext > global), redirect chain correlation,
// auth continuation builders, and synthetic response validation.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { NetworkHeader, InterceptPhase } from "./network_core.cp";
import { HeaderBag } from "./network_request_fsm.cp";
import { isValidHttpHeaderName, isValidHttpHeaderValue } from "./network_headers_cookies.cp";
import { BidiException } from "./protocol_errors.cp";

/// Scoped extra HTTP headers entry (`network.setExtraHeaders`).
pub struct ScopedExtraHeaders {
    pub scopeKey: string = "global"; // "global" | "uc:<id>" | "ctx:<id>"
    pub headers: ManagedVec<NetworkHeader> = ManagedVec<NetworkHeader>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.headers.deinit();
    }
}

/// Manages `network.setExtraHeaders` across global, userContext, and browsingContext scopes.
pub struct ExtraHeadersRegistry {
    pub scopes: ManagedVec<ScopedExtraHeaders>;

    pub static fn init(): ExtraHeadersRegistry {
        return ExtraHeadersRegistry{ scopes: ManagedVec<ScopedExtraHeaders>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.scopes.items.len) {
            _.scopes.items[i].deinit(alloc);
            i += 1;
        }
        _.scopes.deinit();
    }

    /// Replace extra headers for `scopeKey`, validating RFC 7230 header names & values.
    pub fn setHeaders(*_, alloc: std.mem.Allocator, scopeKey: string, headers: []const NetworkHeader): BidiException?! {
        let vi: usize = 0;
        while (vi < headers.len) {
            if (!isValidHttpHeaderName(headers[vi].name) || !isValidHttpHeaderValue(headers[vi].value)) {
                return BidiException.invalidArgument("Invalid HTTP header name or value");
            }
            vi += 1;
        }

        let i: usize = 0;
        while (i < _.scopes.items.len) {
            if (std.mem.eql(u8, _.scopes.items[i].scopeKey, scopeKey)) {
                _.scopes.items[i].headers.clearRetainingCapacity();
                if (_.scopes.items[i].headers.capacity() == 0) _.scopes.items[i].headers.alloc = alloc;
                try _.scopes.items[i].headers.appendSlice(headers);
                return null;
            }
            i += 1;
        }

        let entry = ScopedExtraHeaders{
            scopeKey: scopeKey,
            headers: ManagedVec<NetworkHeader>.init(alloc),
        };
        errdefer entry.deinit(alloc);
        try entry.headers.appendSlice(headers);
        if (_.scopes.capacity() == 0) _.scopes.alloc = alloc;
        try _.scopes.push(entry);
        return null;
    }

    /// Resolve merged effective headers (`global` -> `userContext` -> `browsingContext`).
    pub fn resolveMerged(alloc: std.mem.Allocator, ctxKey: string, ucKey: string): HeaderBag! {
        let bag = HeaderBag.init();
        errdefer bag.deinit(alloc);

        if (g := _.findScope("global")) {
            try bag.mergeOverrides(alloc, g.headers.items);
        }
        if (ucKey.len > 0) {
            if (u := _.findScope(ucKey)) {
                try bag.mergeOverrides(alloc, u.headers.items);
            }
        }
        if (ctxKey.len > 0) {
            if (c := _.findScope(ctxKey)) {
                try bag.mergeOverrides(alloc, c.headers.items);
            }
        }
        return bag;
    }

    fn findScope(scopeKey: string): ScopedExtraHeaders? {
        let i: usize = 0;
        while (i < _.scopes.items.len) {
            if (std.mem.eql(u8, _.scopes.items[i].scopeKey, scopeKey)) return _.scopes.items[i];
            i += 1;
        }
        return null;
    }
}

/// Single HTTP redirect hop tracked for a network request.
pub struct RedirectHop {
    pub requestId: string = "";
    pub fromUrl: string = "";
    pub toUrl: string = "";
    pub statusCode: u16 = 302;
}

/// Tracks redirect chains across `Network.requestWillBeSent` events (`NetworkRequest.js`).
pub struct RedirectChainTracker {
    pub hops: ManagedVec<RedirectHop>;

    pub static fn init(): RedirectChainTracker {
        return RedirectChainTracker{ hops: ManagedVec<RedirectHop>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.hops.deinit();
    }

    pub fn recordRedirect(*_, alloc: std.mem.Allocator, requestId: string, fromUrl: string, toUrl: string, status: u16): void! {
        if (_.hops.capacity() == 0) _.hops.alloc = alloc;
        try _.hops.push(RedirectHop{
            requestId: requestId,
            fromUrl: fromUrl,
            toUrl: toUrl,
            statusCode: status,
        });
    }

    pub fn redirectCountFor(requestId: string): u32 {
        let cnt: u32 = 0;
        let i: usize = 0;
        while (i < _.hops.items.len) {
            if (std.mem.eql(u8, _.hops.items[i].requestId, requestId)) cnt += 1;
            i += 1;
        }
        return cnt;
    }

    pub fn finalUrlFor(requestId: string): string? {
        let last: string? = null;
        let i: usize = 0;
        while (i < _.hops.items.len) {
            if (std.mem.eql(u8, _.hops.items[i].requestId, requestId)) {
                last = _.hops.items[i].toUrl;
            }
            i += 1;
        }
        return last;
    }
}

/// Build CDP `Fetch.continueWithAuth` params JSON for `provideCredentials`, `default`, or `cancel`.
pub fn buildCdpContinueWithAuthParams(
    alloc: std.mem.Allocator,
    fetchId: string,
    responseAction: string,
    username: string,
    password: string,
): []u8! {
    if (eqIgnoreCase(responseAction, "ProvideCredentials")) {
        return std.fmt.allocPrint(
            alloc,
            "{{\"requestId\":\"{s}\",\"authChallengeResponse\":{{\"response\":\"ProvideCredentials\",\"username\":\"{s}\",\"password\":\"{s}\"}}}}",
            .{ fetchId, username, password },
        );
    }
    return std.fmt.allocPrint(
        alloc,
        "{{\"requestId\":\"{s}\",\"authChallengeResponse\":{{\"response\":\"{s}\"}}}}",
        .{ fetchId, responseAction },
    );
}
