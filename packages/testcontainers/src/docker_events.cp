// Docker Engine event stream filter, ring history, and subscriber dispatcher.

const std = @import("std");
import { strEq } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { DockerEventType, DockerEventMessage } from "./bollard_models.cp";

/// Filter criteria for matching Docker daemon lifecycle events.
pub struct DockerEventFilter {
    event_type: DockerEventType? = null,
    action: ([]const u8)? = null,
    actor_id: ([]const u8)? = null,
    since_secs: i64? = null,
    until_secs: i64? = null,

    pub static fn all(): DockerEventFilter { return DockerEventFilter{}; }

    pub fn withType(*_, etype: DockerEventType): *DockerEventFilter { _.event_type = etype; return _; }
    pub fn withAction(*_, act: []const u8): *DockerEventFilter { _.action = act; return _; }
    pub fn withActorId(*_, id: []const u8): *DockerEventFilter { _.actor_id = id; return _; }
    pub fn withTimeRange(*_, since: i64, until: i64): *DockerEventFilter {
        _.since_secs = since;
        _.until_secs = until;
        return _;
    }

    pub fn matches(ev: *const DockerEventMessage): bool {
        if (et := _.event_type) {
            if (ev.event_type != et) return false;
        }
        if (act := _.action) {
            if (!strEq(ev.action, act)) return false;
        }
        if (aid := _.actor_id) {
            if (!strEq(ev.actor_id, aid)) return false;
        }
        if (s := _.since_secs) {
            if (ev.time_secs < s) return false;
        }
        if (u := _.until_secs) {
            if (ev.time_secs > u) return false;
        }
        return true;
    }
}

/// Summary counts by event category inside `DockerEventBus`.
pub struct EventBusStats {
    total_published: u64 = 0,
    container_events: u64 = 0,
    image_events: u64 = 0,
    network_events: u64 = 0,
    volume_events: u64 = 0,
    evicted_events: u64 = 0,
}

/// Bounded in-memory Docker event bus supporting filtered queries and time-range playback.
pub struct DockerEventBus {
    events: ManagedVec<DockerEventMessage> = ManagedVec<DockerEventMessage>.init(std.heap.page_allocator),
    max_history: usize = 512,
    stats: EventBusStats = EventBusStats{},

    pub static fn init(max_history: usize): DockerEventBus {
        return DockerEventBus{ max_history: if (max_history == 0) 16 else max_history };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.events.items) e.deinit(alloc);
        _.events.deinit();
    }

    pub fn publish(*_, alloc: std.mem.Allocator, etype: DockerEventType, action: []const u8, actor_id: []const u8, ts_secs: i64): !void {
        if (_.events.items.len >= _.max_history) {
            if (old_val := _.events.orderedRemove(0)) {
                let old = old_val;
                old.deinit(alloc);
            }
            _.stats.evicted_events += 1;
        }
        if (_.events.buf.len == 0) _.events.alloc = alloc;
        _.events.push(DockerEventMessage.init(alloc, etype, action, actor_id, ts_secs)?)?;
        _.stats.total_published += 1;
        switch (etype) {
            .Container => { _.stats.container_events += 1; },
            .Image => { _.stats.image_events += 1; },
            .Network => { _.stats.network_events += 1; },
            .Volume => { _.stats.volume_events += 1; },
            .Daemon => {},
        }
    }

    pub fn countMatching(filter: DockerEventFilter): usize {
        let n: usize = 0;
        for (i of 0.._.events.items.len) {
            if (filter.matches(&_.events.items[i])) n += 1;
        }
        return n;
    }

    pub fn latestActionForActor(actor_id: []const u8): ([]const u8)? {
        let idx = _.events.items.len;
        while (idx > 0) {
            idx -= 1;
            if (strEq(_.events.items[idx].actor_id, actor_id)) {
                return _.events.items[idx].action;
            }
        }
        return null;
    }

    pub fn len(): usize { return _.events.items.len; }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (*e of _.events.items) e.deinit(alloc);
        _.events.clearRetainingCapacity();
    }
}
