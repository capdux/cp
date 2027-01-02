// packages/chromium-bidi/src/bidi_event_filter.cp
// Context-tree aware BiDi event subscription matcher (`SubscriptionManager.js`):
// resolves top-level browsing context subscriptions for nested child iframes and userContexts.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BrowsingContextStorage } from "./browsing_context.cp";
import { SubscriptionManager, matchesEventName } from "./session_manager.cp";

/// Evaluate whether `eventName` occurring in `contextId` (which may be a nested iframe)
/// should be delivered according to `subs` and the `contexts` tree (`SubscriptionManager.js`).
pub fn isEventSubscribedInTree(
    subs: *SubscriptionManager,
    contexts: *BrowsingContextStorage,
    eventName: string,
    contextId: string,
): bool {
    const topLevelId = if (contextId.len > 0) contexts.getTopLevelId(contextId) else "";
    let userContextId: string = "default";
    if (ctx := contexts.getContext(topLevelId)) {
        userContextId = ctx.userContextId;
    }

    let i: usize = 0;
    while (i < subs.subscriptions.items.len) {
        const s = subs.subscriptions.items[i];
        if (!s.active) {
            i += 1;
            continue;
        }
        if (!matchesEventName(s.eventName, eventName)) {
            i += 1;
            continue;
        }
        // Global subscription
        if (s.contextId.len == 0 && s.userContextId.len == 0) return true;
        // Direct or top-level context subscription (W3C BiDi: top-level subscription covers child frames)
        if (s.contextId.len > 0 && (std.mem.eql(u8, s.contextId, contextId) || std.mem.eql(u8, s.contextId, topLevelId))) {
            return true;
        }
        // User-context scoped subscription
        if (s.userContextId.len > 0 && std.mem.eql(u8, s.userContextId, userContextId)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Collect all active subscription IDs matching `(eventName, contextId)` in priority order.
pub fn collectMatchingSubscriptionIds(
    alloc: std.mem.Allocator,
    subs: SubscriptionManager,
    contexts: BrowsingContextStorage,
    eventName: string,
    contextId: string,
): ManagedVec<string>! {
    let out = ManagedVec<string>.init(alloc);
    errdefer out.deinit();

    const topLevelId = if (contextId.len > 0) contexts.getTopLevelId(contextId) else "";
    let userContextId: string = "default";
    if (ctx := contexts.getContext(topLevelId)) {
        userContextId = ctx.userContextId;
    }

    let i: usize = 0;
    while (i < subs.subscriptions.items.len) {
        const s = subs.subscriptions.items[i];
        if (s.active && matchesEventName(s.eventName, eventName)) {
            const globalOk = s.contextId.len == 0 && s.userContextId.len == 0;
            const ctxOk = s.contextId.len > 0 && (std.mem.eql(u8, s.contextId, contextId) || std.mem.eql(u8, s.contextId, topLevelId));
            const ucOk = s.userContextId.len > 0 && std.mem.eql(u8, s.userContextId, userContextId);
            if (globalOk || ctxOk || ucOk) {
                try out.push(s.id);
            }
        }
        i += 1;
    }
    return out;
}
