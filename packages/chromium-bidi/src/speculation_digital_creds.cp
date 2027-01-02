// packages/chromium-bidi/src/speculation_digital_creds.cp
// Pure-CP port of `SpeculationProcessor.js`, `DigitalCredentialsProcessor.js`, and `AutofillProcessor.js`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { AutofillAddress } from "./extensions_domains.cp";

/// `speculation.PreloadingStatus` (`pending` | `ready` | `success` | `failure`).
pub enum PreloadingStatus {
    Pending = 0,
    Ready = 1,
    Success = 2,
    Failure = 3,
}

pub fn preloadingStatusStr(s: PreloadingStatus): string {
    return switch (s) {
        PreloadingStatus.Pending => "pending",
        PreloadingStatus.Ready => "ready",
        PreloadingStatus.Success => "success",
        PreloadingStatus.Failure => "failure",
    };
}

/// Tracked speculation prefetch record (`SpeculationProcessor.js`).
pub struct PrefetchRecord {
    pub contextId: string = "";
    pub url: string = "";
    pub status: PreloadingStatus = PreloadingStatus.Pending;
    pub updatedAtMs: u64 = 0;
}

/// Manages Speculation Rules prefetch lifecycle events (`speculation.prefetchStatusUpdated`).
pub struct SpeculationProcessor {
    pub prefetches: ManagedVec<PrefetchRecord>;

    pub static fn init(): SpeculationProcessor {
        return SpeculationProcessor{ prefetches: ManagedVec<PrefetchRecord>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.prefetches.deinit();
    }

    pub fn updateStatus(*_, alloc: std.mem.Allocator, contextId: string, url: string, status: PreloadingStatus, nowMs: u64): void! {
        let i: usize = 0;
        while (i < _.prefetches.items.len) {
            if (std.mem.eql(u8, _.prefetches.items[i].contextId, contextId) &&
                std.mem.eql(u8, _.prefetches.items[i].url, url)) {
                _.prefetches.items[i].status = status;
                _.prefetches.items[i].updatedAtMs = nowMs;
                return;
            }
            i += 1;
        }
        if (_.prefetches.capacity() == 0) _.prefetches.alloc = alloc;
        try _.prefetches.push(PrefetchRecord{
            contextId: contextId,
            url: url,
            status: status,
            updatedAtMs: nowMs,
        });
    }

    pub fn getStatus(contextId: string, url: string): PreloadingStatus? {
        let i: usize = 0;
        while (i < _.prefetches.items.len) {
            if (std.mem.eql(u8, _.prefetches.items[i].contextId, contextId) &&
                std.mem.eql(u8, _.prefetches.items[i].url, url)) {
                return _.prefetches.items[i].status;
            }
            i += 1;
        }
        return null;
    }
}

/// Digital Credentials simulated provider (`DigitalCredentialsProcessor.js`).
pub struct DigitalCredentialRecord {
    pub protocol: string = "openid4vp";
    pub dataJson: string = "{}";
    pub origin: string = "";
}

pub struct DigitalCredentialsProcessor {
    pub credentials: ManagedVec<DigitalCredentialRecord>;
    pub dialogOpen: bool;

    pub static fn init(): DigitalCredentialsProcessor {
        return DigitalCredentialsProcessor{
            credentials: ManagedVec<DigitalCredentialRecord>.init(std.heap.page_allocator),
            dialogOpen: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.credentials.deinit();
    }

    pub fn registerCredential(*_, alloc: std.mem.Allocator, protocol: string, origin: string, dataJson: string): void! {
        if (_.credentials.capacity() == 0) _.credentials.alloc = alloc;
        try _.credentials.push(DigitalCredentialRecord{
            protocol: protocol,
            origin: origin,
            dataJson: dataJson,
        });
    }

    pub fn findForProtocol(protocol: string, origin: string): DigitalCredentialRecord? {
        let i: usize = 0;
        while (i < _.credentials.items.len) {
            const c = _.credentials.items[i];
            if (eqIgnoreCase(c.protocol, protocol) && (c.origin.len == 0 || std.mem.eql(u8, c.origin, origin))) {
                return c;
            }
            i += 1;
        }
        return null;
    }
}

/// Autofill credit card fixture (`AutofillProcessor.js`).
pub struct AutofillCreditCard {
    pub number: string = "";
    pub name: string = "";
    pub expiryMonth: string = "";
    pub expiryYear: string = "";
    pub cvc: string = "";
}

/// Autofill processor managing saved addresses & payment cards (`AutofillProcessor.js`).
pub struct AutofillProcessor {
    pub addresses: ManagedVec<AutofillAddress>;
    pub cards: ManagedVec<AutofillCreditCard>;
    pub triggerCount: u64;

    pub static fn init(): AutofillProcessor {
        return AutofillProcessor{
            addresses: ManagedVec<AutofillAddress>.init(std.heap.page_allocator),
            cards: ManagedVec<AutofillCreditCard>.init(std.heap.page_allocator),
            triggerCount: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.addresses.deinit();
        _.cards.deinit();
    }

    pub fn setAddresses(*_, alloc: std.mem.Allocator, addrs: []const AutofillAddress): void! {
        _.addresses.clearRetainingCapacity();
        if (_.addresses.capacity() == 0) _.addresses.alloc = alloc;
        try _.addresses.appendSlice(addrs);
    }

    pub fn triggerCardFill(*_, alloc: std.mem.Allocator, card: AutofillCreditCard): BidiException?! {
        if (card.number.len < 12) {
            return BidiException.invalidArgument("Invalid credit card number length");
        }
        if (_.cards.capacity() == 0) _.cards.alloc = alloc;
        try _.cards.push(card);
        _.triggerCount += 1;
        return null;
    }
}
