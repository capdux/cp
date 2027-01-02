// packages/chromium-bidi/src/cdp_fetch_router.cp
// Synthesizes deduplicated CDP `Fetch.enable` patterns from active BiDi `NetworkIntercept`s (`CdpTarget.js`).

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { NetworkIntercept, InterceptPhase } from "./network_core.cp";
import { CdpFetchPattern, bidiPatternToCdpFetchPattern } from "./cdp_target_bridge.cp";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// Synthesized `Fetch.enable` configuration for a CDP target.
pub struct FetchEnablePlan {
    pub shouldEnable: bool = false;
    pub handleAuthRequests: bool = false;
    pub patterns: ManagedVec<CdpFetchPattern> = ManagedVec<CdpFetchPattern>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.patterns.items.len) {
            _.patterns.items[i].deinit(alloc);
            i += 1;
        }
        _.patterns.deinit();
    }

    /// Format as CDP `Fetch.enable` JSON params.
    pub fn formatCdpParamsJson(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        try out.appendSlice("{\"handleAuthRequests\":");
        try out.appendSlice(if (_.handleAuthRequests) "true" else "false");
        try out.appendSlice(",\"patterns\":[");
        let i: usize = 0;
        while (i < _.patterns.items.len) {
            if (i > 0) try out.appendByte(',');
            try out.appendSlice("{\"urlPattern\":");
            try appendJsonQuoted(alloc, &out, _.patterns.items[i].urlPattern);
            try out.appendSlice(",\"requestStage\":");
            try appendJsonQuoted(alloc, &out, _.patterns.items[i].requestStage);
            try out.appendByte('}');
            i += 1;
        }
        try out.appendSlice("]}");
        return out.toOwnedSlice();
    }
}

/// Build a deduplicated `FetchEnablePlan` for `contextId` from all active `NetworkIntercept`s.
pub fn synthesizeFetchEnablePlan(
    alloc: std.mem.Allocator,
    intercepts: []const NetworkIntercept,
    contextId: string,
): FetchEnablePlan! {
    let plan = FetchEnablePlan{ patterns: ManagedVec<CdpFetchPattern>.init(alloc) };
    errdefer plan.deinit(alloc);

    let i: usize = 0;
    while (i < intercepts.len) {
        const ic = intercepts[i];
        if (ic.removed) {
            i += 1;
            continue;
        }
        if (ic.contextId.len > 0 && !std.mem.eql(u8, ic.contextId, contextId)) {
            i += 1;
            continue;
        }
        plan.shouldEnable = true;
        if (ic.onAuthRequired) plan.handleAuthRequests = true;
        if (ic.onBeforeRequestSent) {
            const p = try bidiPatternToCdpFetchPattern(alloc, ic.pattern, InterceptPhase.BeforeRequestSent);
            if (!containsFetchPattern(plan.patterns.items, p.urlPattern, p.requestStage)) {
                try plan.patterns.push(p);
            } else {
                let tmp = p;
                tmp.deinit(alloc);
            }
        }
        if (ic.onResponseStarted) {
            const p = try bidiPatternToCdpFetchPattern(alloc, ic.pattern, InterceptPhase.ResponseStarted);
            if (!containsFetchPattern(plan.patterns.items, p.urlPattern, p.requestStage)) {
                try plan.patterns.push(p);
            } else {
                let tmp = p;
                tmp.deinit(alloc);
            }
        }
        i += 1;
    }
    return plan;
}

fn containsFetchPattern(list: []const CdpFetchPattern, urlPat: string, stage: string): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i].urlPattern, urlPat) && std.mem.eql(u8, list[i].requestStage, stage)) {
            return true;
        }
        i += 1;
    }
    return false;
}
