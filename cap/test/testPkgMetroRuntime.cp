import {
    EventEmitter3,
    HMRClient,
    HmrState,
    HmrMessageKind,
    HmrModuleItem,
    HmrUpdate,
    mergeUpdates,
    MetroRuntime,
    ModuleObject,
    InverseEdge,
    HotUpdateOutcome,
    packModuleId,
    unpackModuleId,
    topologicalSort,
    nullModule,
    RequireCycleFilter,
    RefreshRegistry,
    AsyncRequire
} from "metro-runtime";
const std = @import("std");

let g_ev_count: usize = 0;
fn onEvent(ctx: *anyopaque, payload: []const u8) {
    * = ctx;
    * = payload;
    g_ev_count += 1;
}

fn modFactory1(rt: *MetroRuntime, id: u32, mod: *ModuleObject): anyerror!void {
    * = rt;
    * = id;
    mod.exports_value = 10;
    mod.hot.accept(null);
}

fn modFactory1V2(rt: *MetroRuntime, id: u32, mod: *ModuleObject): anyerror!void {
    * = rt;
    * = id;
    mod.exports_value = 25;
    mod.hot.accept(null);
}

fn modFactory2(rt: *MetroRuntime, id: u32, mod: *ModuleObject): anyerror!void {
    * = id;
    const dep = try rt.require(1);
    mod.exports_value = dep * 2;
    mod.es_module = true;
    mod.default_export = dep * 3;
}

fn lazySegDefiner(rt: *MetroRuntime, id: u32): anyerror!void {
    try rt.define(&modFactory1, id, &.{}, "lazy.js");
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    if (nullModule() != null) return error.ExpectedNullModule;

    // 1. EventEmitter3
    g_ev_count = 0;
    let dummy: u8 = 0;
    let ee = EventEmitter3.init(allocator);
    defer ee.deinit();
    const id1 = try ee.on("update", &dummy, &onEvent);
    * = try ee.once("update", &dummy, &onEvent);
    if (ee.listenerCount("update") != 2) return error.BadListenerCount;
    if (!ee.emit("update", "p1")) return error.ExpectedEmit;
    if (g_ev_count != 2 || ee.listenerCount("update") != 1) return error.OnceDidNotUnregister;
    if (!ee.off(id1) || ee.listenerCount("update") != 0) return error.OffFailed;

    // 2. HMRClient + mergeUpdates
    let client = HMRClient.init(allocator, "ws://localhost:8081/hot");
    defer client.deinit();
    try client.send("queued-before-open");
    if (client.queuedCount() != 1 || client.sentCount() != 0) return error.ExpectedQueued;
    try client.onOpen();
    if (client.state != HmrState.Open || client.queuedCount() != 0 || client.sentCount() != 1) {
        return error.FlushOnOpenFailed;
    }
    if (!(try client.sendHeartbeat()) || client.sentCount() != 2) return error.HeartbeatFailed;
    if (client.onMessage("{\"type\":\"update-start\"}") != HmrMessageKind.UpdateStart) {
        return error.BadMessageKind;
    }

    // Merge updates: add 10, modify 20 -> then delete 10, add 30
    let upd1 = HmrUpdate.init("rev1", false);
    defer upd1.deinit(allocator);
    try upd1.added.append(allocator, HmrModuleItem { id: 10, code: "a", source_url: "a.js" });
    try upd1.modified.append(allocator, HmrModuleItem { id: 20, code: "b1", source_url: "b.js" });

    let upd2 = HmrUpdate.init("rev2", false);
    defer upd2.deinit(allocator);
    try upd2.deleted.append(allocator, 10);
    try upd2.added.append(allocator, HmrModuleItem { id: 30, code: "c", source_url: "c.js" });

    let merged = try mergeUpdates(allocator, &upd1, &upd2);
    defer merged.deinit(allocator);
    // Module 10 was added in upd1 and deleted in upd2 -> cancels out (neither added nor deleted)
    if (merged.deleted.items.len != 0) return error.MergeDeleteCancelFailed;
    if (merged.added.items.len != 1 || merged.added.items[0].id != 30) return error.MergeAddedFailed;
    if (merged.modified.items.len != 1 || merged.modified.items[0].id != 20) return error.MergeModifiedFailed;

    try client.receiveUpdate(&upd1);
    try client.receiveUpdate(&upd2);
    if (!client.hasPendingUpdates()) return error.ExpectedPendingUpdates;
    client.enable();
    if (!client.isEnabled() || client.hasPendingUpdates() || client.injected_count != 2) {
        return error.EnableFlushFailed;
    }

    // 3. packModuleId / unpackModuleId
    const packed_id = packModuleId(3, 42);
    const unpacked = unpackModuleId(packed_id);
    if (unpacked.segment_id != 3 || unpacked.local_id != 42) return error.PackUnpackFailed;

    // 4. MetroRuntime define, require, importDefault, segments, hotUpdateModule, prefetch
    let rt = MetroRuntime.init(allocator, true);
    defer rt.deinit();
    try rt.define(&modFactory1, 1, &.{}, "a.js");
    const deps2: [1]u32 = [ 1 ];
    try rt.define(&modFactory2, 2, &deps2, "b.js");

    if ((try rt.require(2)) != 20) return error.RequireDepFailed;
    if ((try rt.requireByName("a.js")) != 10) return error.RequireByNameFailed;
    if ((try rt.importDefault(2)) != 30) return error.ImportDefaultFailed;

    // Hot update module 1 -> re-runs module 1 with new factory
    const parents1: [1]u32 = [ 2 ];
    const edges: [1]InverseEdge = [ InverseEdge { module_id: 1, parents: &parents1 } ];
    const outcome = try rt.hotUpdateModule(1, &modFactory1V2, &.{}, &edges);
    if (outcome != HotUpdateOutcome.Updated) return error.HotUpdateFailed;
    if ((try rt.require(1)) != 25 || (try rt.require(2)) != 50) return error.HotUpdateValueMismatch;

    // Segment lazy registration
    const segIds: [1]u32 = [ 100 ];
    try rt.registerSegment(1, &lazySegDefiner, &segIds);
    if ((try rt.require(100)) != 10) return error.LazySegmentFailed;

    // AsyncRequire bundle path prefetch
    try rt.registerBundlePath(200, "/bundles/chunk-200.js");
    if (!(try rt.prefetch(200))) return error.PrefetchFailed;

    // Topological sort cycle detection
    const cyc1: [1]u32 = [ 2 ];
    const cyc2: [1]u32 = [ 1 ];
    const cycEdges: [2]InverseEdge = [
        InverseEdge { module_id: 1, parents: &cyc1 },
        InverseEdge { module_id: 2, parents: &cyc2 },
    ];
    const roots: [1]u32 = [ 1 ];
    let gotCycle = false;
    * = topologicalSort(allocator, &roots, &cycEdges) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "CycleDetected")) gotCycle = true;
    };
    if (!gotCycle) return error.ExpectedCycleDetected;

    // 5. RequireCycleFilter + RefreshRegistry + AsyncRequire
    let filter = RequireCycleFilter.init(allocator);
    defer filter.deinit();
    try filter.addIgnorePattern("node_modules");
    const cycNames: [2][]const u8 = [ "src/a.js", "src/b.js" ];
    const ignoredNames: [2][]const u8 = [ "node_modules/x.js", "src/b.js" ];
    if (!filter.shouldPrintCycle(&cycNames)) return error.ShouldPrintAppCycle;
    if (filter.shouldPrintCycle(&ignoredNames)) return error.ShouldIgnoreVendorCycle;
    const formatted = try RequireCycleFilter.formatCycle(allocator, &cycNames);
    defer allocator.free(formatted);
    if (!std.mem.eql(u8, formatted, "Require cycle: src/a.js -> src/b.js -> src/a.js")) {
        return error.BadCycleFormat;
    }

    let refresh = RefreshRegistry.init(allocator, "app");
    defer refresh.deinit();
    try refresh.register(1, "default", 0x1234);
    if (!(try refresh.isRegistered(1, "default"))) return error.RefreshRegFailed;
    if ((try refresh.getTypeHash(1, "default")).? != 0x1234) return error.RefreshHashMismatch;
    if (refresh.performReactRefresh() != 1) return error.RefreshCountFailed;

    let ar = AsyncRequire.init(allocator, null);
    defer ar.deinit();
    try ar.setBundlePath(1, "/chunks/1.js");
    if ((try ar.asyncRequire(&rt, 1)) != 25) return error.AsyncRequireFailed;
}
