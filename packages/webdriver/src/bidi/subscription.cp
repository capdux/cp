// Source: Pure-CP W3C WebDriver BiDi event subscription manager, frame context index & buffered replay.
// packages/webdriver-bidi/src/subscription.cp

import { JsonValue } from "cap:json";
import {
    BidiError,
    BidiErrorCode,
    BidiProtocolRegistry,
    DEFAULT_USER_CONTEXT,
    bidiUserContextFromBrowserContextId,
} from "./types.cp";
import { bidiMessageWithChannel } from "./codec.cp";

/// Tracks browsing context parent/top-level relationships and user context ownership.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiFrameRecord {
    context: []const u8 = "",
    parent: ([]const u8)? = null,
    top_level_context: []const u8 = "",
    user_context: []const u8 = DEFAULT_USER_CONTEXT,
}

/// Lightweight frame index supporting top-level context resolution for subscription matching.
pub struct BidiFrameIndex {
    allocator: std.mem.Allocator,
    records: std.ArrayListUnmanaged(BidiFrameRecord) = .empty,

    pub static fn init(allocator: std.mem.Allocator): BidiFrameIndex {
        return BidiFrameIndex{
            allocator: allocator,
            records: .empty,
        };
    }

    pub fn deinit(*_) {
        _.records.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.records.clearRetainingCapacity();
    }

    pub fn upsert(
        *_,
        context: []const u8,
        parent: ([]const u8)?,
        top_level_context: []const u8,
        user_context: ([]const u8)?,
    ): void! {
        const uctx = bidiUserContextFromBrowserContextId(user_context);
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.records.items[i].context, context)) {
                _.records.items[i].parent = parent;
                _.records.items[i].top_level_context = top_level_context;
                _.records.items[i].user_context = uctx;
                return;
            }
        }
        try _.records.append(_.allocator, BidiFrameRecord{
            context: context,
            parent: parent,
            top_level_context: top_level_context,
            user_context: uctx,
        });
    }

    pub fn get(context: []const u8): BidiFrameRecord? {
        for (rec of _.records.items) {
            if (std.mem.eql(u8, rec.context, context)) return rec;
        }
        return null;
    }

    pub fn contains(context: []const u8): bool {
        return _.get(context) != null;
    }

    pub fn topLevelContext(context: []const u8): []const u8 {
        if (rec := _.get(context)) {
            if (rec.top_level_context.len > 0) return rec.top_level_context;
        }
        return context;
    }

    pub fn remove(*_, context: []const u8) {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (std.mem.eql(u8, _.records.items[i].context, context)) {
                * = _.records.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }
}

/// Active event subscription entry created by `session.subscribe`.
pub struct BidiSubscription {
    id: []const u8 = "",
    events: std.ArrayListUnmanaged([]const u8) = .empty,
    contexts: std.ArrayListUnmanaged([]const u8) = .empty,
    user_contexts: std.ArrayListUnmanaged([]const u8) = .empty,
    channel: ([]const u8)? = null,

    pub fn hasEvent(event_name: []const u8): bool {
        for (ev of _.events.items) {
            if (std.mem.eql(u8, ev, event_name)) return true;
        }
        return false;
    }

    pub fn hasContext(ctx: []const u8): bool {
        for (c of _.contexts.items) {
            if (std.mem.eql(u8, c, ctx)) return true;
        }
        return false;
    }

    pub fn hasUserContext(uctx: []const u8): bool {
        for (u of _.user_contexts.items) {
            if (std.mem.eql(u8, u, uctx)) return true;
        }
        return false;
    }

    pub fn isGlobal(): bool {
        return _.contexts.items.len == 0 && _.user_contexts.items.len == 0;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.events.deinit(allocator);
        _.contexts.deinit(allocator);
        _.user_contexts.deinit(allocator);
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SubscribeOutcome {
    ok: bool = false,
    subscription_id: []const u8 = "",
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnsubscribeOutcome {
    ok: bool = false,
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BufferedEventEntry {
    id: u64 = 0,
    event: JsonValue = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SentChannelMarker {
    method: []const u8 = "",
    context: ([]const u8)? = null,
    channel: ([]const u8)? = null,
    last_sent_id: u64 = 0,
}

fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    return std.mem.eql(u8, a.?, b.?);
}

/// Extracts `params.context` or `params.source.context` from a BiDi event frame.
pub fn extractEventContext(event: JsonValue): ([]const u8)? {
    const params = event.get("params") orelse return null;
    if (cv := params.get("context")) {
        if (cs := cv.asString()) {
            if (cs.len > 0) return cs;
        }
    }
    if (src := params.get("source")) {
        if (cv := src.get("context")) {
            if (cs := cv.asString()) {
                if (cs.len > 0) return cs;
            }
        }
    }
    return null;
}

/// Extracts `params.userContext` or derives it from the frame index.
pub fn extractEventUserContext(event: JsonValue, frame_index: BidiFrameIndex): ([]const u8)? {
    const params = event.get("params") orelse return null;
    if (uv := params.get("userContext")) {
        if (us := uv.asString()) {
            if (us.len > 0) return us;
        }
    }
    if (ctx := extractEventContext(event)) {
        if (rec := frame_index.get(ctx)) {
            return rec.user_context;
        }
    }
    return null;
}

/// Manages W3C WebDriver BiDi event subscriptions, filtering, routing, and buffered event replay.
pub struct BidiSubscriptionManager {
    allocator: std.mem.Allocator,
    next_subscription_number: u64 = 0,
    subscriptions: std.ArrayListUnmanaged(BidiSubscription) = .empty,
    next_buffer_id: u64 = 0,
    buffer_capacity: usize = 256,
    buffered_events: std.ArrayListUnmanaged(BufferedEventEntry) = .empty,
    sent_markers: std.ArrayListUnmanaged(SentChannelMarker) = .empty,

    pub static fn init(allocator: std.mem.Allocator): BidiSubscriptionManager {
        return BidiSubscriptionManager{
            allocator: allocator,
            next_subscription_number: 0,
            subscriptions: .empty,
            next_buffer_id: 0,
            buffer_capacity: 256,
            buffered_events: .empty,
            sent_markers: .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.subscriptions.items.len) : (i += 1) {
            _.subscriptions.items[i].deinit(_.allocator);
        }
        _.subscriptions.deinit(_.allocator);
        _.buffered_events.deinit(_.allocator);
        _.sent_markers.deinit(_.allocator);
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.subscriptions.items.len) : (i += 1) {
            _.subscriptions.items[i].deinit(_.allocator);
        }
        _.subscriptions.clearRetainingCapacity();
        _.buffered_events.clearRetainingCapacity();
        _.sent_markers.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.subscriptions.items.len;
    }

    fn nextSubscriptionId(*_): ([]u8)! {
        _.next_subscription_number += 1;
        return try std.fmt.allocPrint(_.allocator, "00000000-0000-4000-8000-{x:0>12}", .{_.next_subscription_number});
    }

    /// Registers a new subscription with module-level event unrolling and optional context/userContext/channel filters.
    pub fn subscribe(
        *_,
        events: []const []const u8,
        contexts: []const []const u8,
        user_contexts: []const []const u8,
        channel: ([]const u8)?,
    ): SubscribeOutcome! {
        if (events.len == 0) {
            return SubscribeOutcome{ ok: false, err: BidiError.init(.InvalidArgument, "events must not be empty") };
        }
        if (contexts.len > 0 && user_contexts.len > 0) {
            return SubscribeOutcome{ ok: false, err: BidiError.init(.InvalidArgument, "contexts and userContexts cannot both be specified") };
        }
        let sub = BidiSubscription{
            id: try _.nextSubscriptionId(),
            channel: channel,
        };
        for (ev of events) {
            if (!BidiProtocolRegistry.isSupportedEventName(ev)) {
                sub.deinit(_.allocator);
                return SubscribeOutcome{ ok: false, err: BidiError.init(.InvalidArgument, "unknown event name") };
            }
            const expanded = try BidiProtocolRegistry.unrollEventName(_.allocator, ev);
            for (concrete of expanded) {
                if (!sub.hasEvent(concrete)) {
                    try sub.events.append(_.allocator, concrete);
                }
            }
        }
        for (c of contexts) {
            if (!sub.hasContext(c)) {
                try sub.contexts.append(_.allocator, c);
            }
        }
        for (u of user_contexts) {
            if (!sub.hasUserContext(u)) {
                try sub.user_contexts.append(_.allocator, u);
            }
        }
        const id = sub.id;
        try _.subscriptions.append(_.allocator, sub);
        return SubscribeOutcome{ ok: true, subscription_id: id };
    }

    /// Removes subscriptions by subscription IDs (atomic: fails with InvalidArgument if any ID is unknown).
    pub fn unsubscribeByIds(*_, ids: []const []const u8): UnsubscribeOutcome {
        if (ids.len == 0) {
            return UnsubscribeOutcome{ ok: false, err: BidiError.init(.InvalidArgument, "subscriptions must not be empty") };
        }
        for (req_id of ids) {
            let found = false;
            for (sub of _.subscriptions.items) {
                if (std.mem.eql(u8, sub.id, req_id)) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                return UnsubscribeOutcome{ ok: false, err: BidiError.init(.InvalidArgument, "No subscription found") };
            }
        }
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            let remove_it = false;
            for (req_id of ids) {
                if (std.mem.eql(u8, _.subscriptions.items[i].id, req_id)) {
                    remove_it = true;
                    break;
                }
            }
            if (remove_it) {
                _.subscriptions.items[i].deinit(_.allocator);
                * = _.subscriptions.orderedRemove(i);
            } else {
                i += 1;
            }
        }
        return UnsubscribeOutcome{ ok: true };
    }

    /// Removes matching global events for the given channel (fails if any requested event wasn't subscribed).
    pub fn unsubscribeByEvents(*_, events: []const []const u8, channel: ([]const u8)?): UnsubscribeOutcome! {
        if (events.len == 0) {
            return UnsubscribeOutcome{ ok: false, err: BidiError.init(.InvalidArgument, "events must not be empty") };
        }
        let target_events: std.ArrayListUnmanaged([]const u8) = .empty;
        defer target_events.deinit(_.allocator);
        for (ev of events) {
            if (!BidiProtocolRegistry.isSupportedEventName(ev)) {
                return UnsubscribeOutcome{ ok: false, err: BidiError.init(.InvalidArgument, "unknown event name") };
            }
            const expanded = try BidiProtocolRegistry.unrollEventName(_.allocator, ev);
            for (concrete of expanded) {
                let exists = false;
                for (te of target_events.items) {
                    if (std.mem.eql(u8, te, concrete)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) try target_events.append(_.allocator, concrete);
            }
        }

        // Verify every target event is currently matched by at least one global subscription on this channel
        for (te of target_events.items) {
            let matched = false;
            for (sub of _.subscriptions.items) {
                if (sub.isGlobal() && optStrEql(sub.channel, channel) && sub.hasEvent(te)) {
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                return UnsubscribeOutcome{ ok: false, err: BidiError.init(.InvalidArgument, "No subscription found") };
            }
        }

        // Remove matched events and prune empty subscriptions
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            if (_.subscriptions.items[i].isGlobal() && optStrEql(_.subscriptions.items[i].channel, channel)) {
                let j: usize = 0;
                while (j < _.subscriptions.items[i].events.items.len) {
                    let drop = false;
                    for (te of target_events.items) {
                        if (std.mem.eql(u8, _.subscriptions.items[i].events.items[j], te)) {
                            drop = true;
                            break;
                        }
                    }
                    if (drop) {
                        * = _.subscriptions.items[i].events.orderedRemove(j);
                    } else {
                        j += 1;
                    }
                }
            }
            if (_.subscriptions.items[i].events.items.len == 0) {
                _.subscriptions.items[i].deinit(_.allocator);
                * = _.subscriptions.orderedRemove(i);
            } else {
                i += 1;
            }
        }
        return UnsubscribeOutcome{ ok: true };
    }

    fn contextMatches(event_ctx: []const u8, sub: BidiSubscription, frame_index: BidiFrameIndex): bool {
        if (sub.hasContext(event_ctx)) return true;
        const event_top = frame_index.topLevelContext(event_ctx);
        for (sc of sub.contexts.items) {
            if (std.mem.eql(u8, frame_index.topLevelContext(sc), event_top)) return true;
        }
        return false;
    }

    fn subscriptionMatchesEvent(sub: BidiSubscription, event: JsonValue, frame_index: BidiFrameIndex): bool {
        const method_val = event.get("method") orelse return false;
        const method = method_val.asString() orelse return false;
        if (!sub.hasEvent(method)) return false;
        if (sub.contexts.items.len > 0) {
            const ev_ctx = extractEventContext(event) orelse return false;
            return _.contextMatches(ev_ctx, sub, frame_index);
        }
        if (sub.user_contexts.items.len > 0) {
            const ev_uctx = extractEventUserContext(event, frame_index) orelse return false;
            return sub.hasUserContext(ev_uctx);
        }
        return true;
    }

    /// Returns whether any active subscription matches the event.
    pub fn isSubscribed(event: JsonValue, frame_index: BidiFrameIndex): bool {
        for (sub of _.subscriptions.items) {
            if (_.subscriptionMatchesEvent(sub, event, frame_index)) return true;
        }
        return false;
    }

    /// Routes an event to all distinct matching channels, returning channel-tagged event copies.
    pub fn routeEvent(allocator: std.mem.Allocator, event: JsonValue, frame_index: BidiFrameIndex): ([]JsonValue)! {
        let channels: std.ArrayListUnmanaged(([]const u8)?) = .empty;
        defer channels.deinit(allocator);
        for (sub of _.subscriptions.items) {
            if (!_.subscriptionMatchesEvent(sub, event, frame_index)) continue;
            let seen = false;
            for (ch of channels.items) {
                if (optStrEql(ch, sub.channel)) {
                    seen = true;
                    break;
                }
            }
            if (!seen) try channels.append(allocator, sub.channel);
        }
        let out = try allocator.alloc(JsonValue, channels.items.len);
        let i: usize = 0;
        while (i < channels.items.len) : (i += 1) {
            out[i] = try bidiMessageWithChannel(allocator, event, channels.items[i]);
        }
        return out;
    }

    /// Buffers an event (e.g., `log.entryAdded`) for late-subscriber replay up to `buffer_capacity`.
    pub fn bufferEvent(*_, event: JsonValue): u64! {
        _.next_buffer_id += 1;
        const id = _.next_buffer_id;
        if (_.buffered_events.items.len >= _.buffer_capacity && _.buffered_events.items.len > 0) {
            * = _.buffered_events.orderedRemove(0);
        }
        try _.buffered_events.append(_.allocator, BufferedEventEntry{ id: id, event: event });
        return id;
    }

    fn isNewForChannel(entry: BufferedEventEntry, channel: ([]const u8)?): bool {
        const method_val = entry.event.get("method") orelse return false;
        const method = method_val.asString() orelse return false;
        const ctx = extractEventContext(entry.event);
        for (m of _.sent_markers.items) {
            if (std.mem.eql(u8, m.method, method) && optStrEql(m.context, ctx) && optStrEql(m.channel, channel)) {
                return entry.id > m.last_sent_id;
            }
        }
        return true;
    }

    pub fn markBufferedEventSent(*_, event_id: u64, channel: ([]const u8)?): void! {
        for (entry of _.buffered_events.items) {
            if (entry.id != event_id) continue;
            const method_val = entry.event.get("method") orelse return;
            const method = method_val.asString() orelse return;
            const ctx = extractEventContext(entry.event);
            let i: usize = 0;
            while (i < _.sent_markers.items.len) : (i += 1) {
                if (std.mem.eql(u8, _.sent_markers.items[i].method, method)
                    && optStrEql(_.sent_markers.items[i].context, ctx)
                    && optStrEql(_.sent_markers.items[i].channel, channel))
                {
                    if (event_id > _.sent_markers.items[i].last_sent_id) {
                        _.sent_markers.items[i].last_sent_id = event_id;
                    }
                    return;
                }
            }
            try _.sent_markers.append(_.allocator, SentChannelMarker{
                method: method,
                context: ctx,
                channel: channel,
                last_sent_id: event_id,
            });
            return;
        }
    }

    /// Replays buffered events matching current subscriptions that have not yet been sent to each channel.
    pub fn replayBufferedEvents(*_, allocator: std.mem.Allocator, frame_index: BidiFrameIndex): ([]JsonValue)! {
        let out: std.ArrayListUnmanaged(JsonValue) = .empty;
        for (entry of _.buffered_events.items) {
            let channels: std.ArrayListUnmanaged(([]const u8)?) = .empty;
            defer channels.deinit(allocator);
            for (sub of _.subscriptions.items) {
                if (!_.subscriptionMatchesEvent(sub, entry.event, frame_index)) continue;
                let seen = false;
                for (ch of channels.items) {
                    if (optStrEql(ch, sub.channel)) {
                        seen = true;
                        break;
                    }
                }
                if (!seen) try channels.append(allocator, sub.channel);
            }
            for (ch of channels.items) {
                if (_.isNewForChannel(entry, ch)) {
                    try _.markBufferedEventSent(entry.id, ch);
                    try out.append(allocator, try bidiMessageWithChannel(allocator, entry.event, ch));
                }
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}
