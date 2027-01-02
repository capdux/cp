// packages/chromium-bidi/src/navigation_tracker.cp
// Pure-CP port of `src/bidiMapper/modules/context/NavigationTracker.js`:
// Frame navigation lifecycle, loaderId <-> navigationId correlation, and BiDi navigation event deduplication.

const std = @import("std");
import { ManagedVec } from "cap:col";

/// Lifecycle phase of a frame navigation (`NavigationTracker.js`).
pub enum NavigationPhase {
    Pending = 0,
    Started = 1,
    Committed = 2,
    DomContentLoaded = 3,
    Loaded = 4,
    FragmentNavigated = 5,
    Aborted = 6,
    Failed = 7,
}

/// Emitted BiDi navigation event descriptor.
pub struct NavigationEvent {
    pub eventName: string = "";
    pub contextId: string = "";
    pub navigationId: string = "";
    pub url: string = "";
    pub timestampMs: u64 = 0;
}

/// Active or completed navigation record tracked per browsing context.
pub struct NavigationRecord {
    pub navigationId: string = "";
    pub loaderId: string = "";
    pub contextId: string = "";
    pub url: string = "";
    pub phase: NavigationPhase = NavigationPhase.Pending;
    pub isSameDocument: bool = false;
    pub startedEmitted: bool = false;
    pub committedEmitted: bool = false;
    pub domContentLoadedEmitted: bool = false;
    pub loadEmitted: bool = false;
    pub terminalEmitted: bool = false;
    pub startedAtMs: u64 = 0;
    pub finishedAtMs: u64 = 0;
}

/// Tracks frame navigations and ensures W3C WebDriver BiDi navigation events are emitted in order
/// and never duplicated (`NavigationTracker.js`).
pub struct NavigationTracker {
    pub contextId: string;
    pub currentUrl: string;
    pub records: ManagedVec<NavigationRecord>;
    pub emittedEvents: ManagedVec<NavigationEvent>;

    pub static fn init(contextId: string, initialUrl: string): NavigationTracker {
        return NavigationTracker{
            contextId: contextId,
            currentUrl: if (initialUrl.len > 0) initialUrl else "about:blank",
            records: ManagedVec<NavigationRecord>.init(std.heap.page_allocator),
            emittedEvents: ManagedVec<NavigationEvent>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.records.deinit();
        _.emittedEvents.deinit();
    }

    fn findByNavId(navId: string): usize? {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (std.mem.eql(u8, _.records.items[i].navigationId, navId)) return i;
            i += 1;
        }
        return null;
    }

    fn findByLoaderId(loaderId: string): usize? {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (std.mem.eql(u8, _.records.items[i].loaderId, loaderId)) return i;
            i += 1;
        }
        return null;
    }

    /// Handle `Page.frameRequestedNavigation` -> emit `browsingContext.navigationStarted`.
    pub fn onNavigationStarted(*_, alloc: std.mem.Allocator, navId: string, loaderId: string, url: string, nowMs: u64): void! {
        // Abort any prior non-terminal navigation
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (!_.records.items[i].terminalEmitted && !_.records.items[i].loadEmitted) {
                _.records.items[i].phase = NavigationPhase.Aborted;
                _.records.items[i].terminalEmitted = true;
                _.records.items[i].finishedAtMs = nowMs;
                if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
                try _.emittedEvents.push(NavigationEvent{
                    eventName: "browsingContext.navigationAborted",
                    contextId: _.contextId,
                    navigationId: _.records.items[i].navigationId,
                    url: _.records.items[i].url,
                    timestampMs: nowMs,
                });
            }
            i += 1;
        }

        if (_.records.capacity() == 0) _.records.alloc = alloc;
        try _.records.push(NavigationRecord{
            navigationId: navId,
            loaderId: loaderId,
            contextId: _.contextId,
            url: url,
            phase: NavigationPhase.Started,
            startedEmitted: true,
            startedAtMs: nowMs,
        });
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push(NavigationEvent{
            eventName: "browsingContext.navigationStarted",
            contextId: _.contextId,
            navigationId: navId,
            url: url,
            timestampMs: nowMs,
        });
    }

    /// Handle `Page.frameNavigated` -> emit `browsingContext.navigationCommitted`.
    pub fn onNavigationCommitted(*_, alloc: std.mem.Allocator, loaderId: string, finalUrl: string, nowMs: u64): bool! {
        const idx = _.findByLoaderId(loaderId) orelse return false;
        if (_.records.items[idx].committedEmitted) return false;
        _.records.items[idx].committedEmitted = true;
        _.records.items[idx].url = finalUrl;
        _.records.items[idx].phase = NavigationPhase.Committed;
        _.currentUrl = finalUrl;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push(NavigationEvent{
            eventName: "browsingContext.navigationCommitted",
            contextId: _.contextId,
            navigationId: _.records.items[idx].navigationId,
            url: finalUrl,
            timestampMs: nowMs,
        });
        return true;
    }

    /// Handle `Page.lifecycleEvent("DOMContentLoaded")` -> emit `browsingContext.domContentLoaded`.
    pub fn onDomContentLoaded(*_, alloc: std.mem.Allocator, loaderId: string, nowMs: u64): bool! {
        const idx = _.findByLoaderId(loaderId) orelse return false;
        if (_.records.items[idx].domContentLoadedEmitted) return false;
        _.records.items[idx].domContentLoadedEmitted = true;
        _.records.items[idx].phase = NavigationPhase.DomContentLoaded;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push(NavigationEvent{
            eventName: "browsingContext.domContentLoaded",
            contextId: _.contextId,
            navigationId: _.records.items[idx].navigationId,
            url: _.records.items[idx].url,
            timestampMs: nowMs,
        });
        return true;
    }

    /// Handle `Page.lifecycleEvent("load")` -> emit `browsingContext.load`.
    pub fn onLoad(*_, alloc: std.mem.Allocator, loaderId: string, nowMs: u64): bool! {
        const idx = _.findByLoaderId(loaderId) orelse return false;
        if (_.records.items[idx].loadEmitted) return false;
        _.records.items[idx].loadEmitted = true;
        _.records.items[idx].terminalEmitted = true;
        _.records.items[idx].phase = NavigationPhase.Loaded;
        _.records.items[idx].finishedAtMs = nowMs;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push(NavigationEvent{
            eventName: "browsingContext.load",
            contextId: _.contextId,
            navigationId: _.records.items[idx].navigationId,
            url: _.records.items[idx].url,
            timestampMs: nowMs,
        });
        return true;
    }

    /// Handle `Page.navigatedWithinDocument` -> emit `browsingContext.fragmentNavigated` or `historyUpdated`.
    pub fn onSameDocumentNavigation(*_, alloc: std.mem.Allocator, navId: string, url: string, isFragment: bool, nowMs: u64): void! {
        _.currentUrl = url;
        if (_.records.capacity() == 0) _.records.alloc = alloc;
        try _.records.push(NavigationRecord{
            navigationId: navId,
            contextId: _.contextId,
            url: url,
            phase: NavigationPhase.FragmentNavigated,
            isSameDocument: true,
            terminalEmitted: true,
            startedAtMs: nowMs,
            finishedAtMs: nowMs,
        });
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push(NavigationEvent{
            eventName: if (isFragment) "browsingContext.fragmentNavigated" else "browsingContext.historyUpdated",
            contextId: _.contextId,
            navigationId: navId,
            url: url,
            timestampMs: nowMs,
        });
    }

    /// Handle navigation failure -> emit `browsingContext.navigationFailed`.
    pub fn onNavigationFailed(*_, alloc: std.mem.Allocator, navId: string, nowMs: u64): bool! {
        const idx = _.findByNavId(navId) orelse return false;
        if (_.records.items[idx].terminalEmitted) return false;
        _.records.items[idx].terminalEmitted = true;
        _.records.items[idx].phase = NavigationPhase.Failed;
        _.records.items[idx].finishedAtMs = nowMs;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push(NavigationEvent{
            eventName: "browsingContext.navigationFailed",
            contextId: _.contextId,
            navigationId: navId,
            url: _.records.items[idx].url,
            timestampMs: nowMs,
        });
        return true;
    }
}
