// Comprehensive test suite for packages/console-subscriber (console-subscriber@0.5.0 pure-CP port)

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    Timestamp, FieldValue, Temporality, MetadataKind, MetadataLevel,
    PATH_WATCH_UPDATES,
} from "../../packages/console-api/src/index.cp";
import {
    SpanStack, Callsites, Attributes, AttributeUpdate, UpdateOp,
    ShrinkPolicy, ShrinkVec, ShrinkMap, Histogram, TimeAnchor, WakeOp,
    VisitField, ServerAddr, Builder, ConsoleLayer, Server, CallsiteMeta,
    IdDataEntry, IdDataTable, IdDataInclude, SyncMutex, SyncRwLock,
    FlushSignal, CommandQueue, AggregatorCommand, LevelFilter, ConsoleFilter,
    EventRingBuffer, BufferedEvent, WatchRegistry, MetadataRegistry, MetadataInput,
} from "../../packages/console-subscriber/src/index.cp";

fn assertEq(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. SpanStack push/duplicate/pop
    let stack = SpanStack.init();
    defer stack.deinit(alloc);
    assertEq(stack.push(alloc, 10)?, "first push 10 is fresh");
    const dup_res = stack.push(alloc, 10)?;
    assertEq(!dup_res, "second push 10 is duplicate");
    assertEq(stack.push(alloc, 20)?, "push 20 is fresh");
    assertEq(stack.current().? == 20, "current is 20");
    assertEq(stack.uniqueDepth() == 2, "uniqueDepth is 2");
    assertEq(stack.pop(20), "pop 20 is non-duplicate");
    assertEq(!stack.pop(10), "pop duplicate 10 returns false");
    assertEq(stack.pop(10), "pop original 10 returns true");
    assertEq(stack.isEmpty(), "stack empty");

    // 2. Callsites inline + spill
    let cs = Callsites.init();
    defer cs.deinit(alloc);
    for (i of 1..40) {
        assertEq(cs.insert(alloc, @intCast(i))?, "insert callsite");
    }
    assertEq(cs.didSpill(), "callsites spilled past 32");
    assertEq(cs.contains(1) && cs.contains(39), "contains inline & spilled");
    assertEq(!cs.contains(999), "does not contain 999");

    // 3. Attributes add/sub/override
    let attrs = Attributes.init();
    defer attrs.deinit(alloc);
    attrs.update(alloc, AttributeUpdate{ name: "permits", value: FieldValue.fromU64(10), meta_id: 1, op: .Override })?;
    attrs.update(alloc, AttributeUpdate{ name: "permits", value: FieldValue.fromU64(5), meta_id: 1, op: .Add })?;
    attrs.update(alloc, AttributeUpdate{ name: "permits", value: FieldValue.fromU64(3), meta_id: 1, op: .Sub })?;
    const stored = attrs.get(1, "permits").?;
    assertEq(stored.value.u64_val == 12, "attributes 10 + 5 - 3 == 12");

    // 4. Histogram & outliers
    let hist = Histogram.init(1000);
    hist.recordDuration(100);
    hist.recordDuration(500);
    hist.recordDuration(2500);
    assertEq(hist.total_samples == 3, "hist samples == 3");
    assertEq(hist.high_outliers == 1, "hist high_outliers == 1");
    assertEq(hist.highest_outlier.? == 2500, "hist highest_outlier == 2500");

    // 5. ConsoleFilter parsing & matching
    let filter = ConsoleFilter.parse(alloc, "warn,tokio=trace,runtime=trace,hyper=info")?;
    defer filter.deinit(alloc);
    assertEq(filter.isEnabled("tokio::task", .Trace), "tokio::task trace enabled");
    assertEq(filter.isEnabled("hyper::proto", .Info), "hyper info enabled");
    assertEq(!filter.isEnabled("hyper::proto", .Debug), "hyper debug disabled");
    assertEq(filter.isEnabled("other::mod", .Warn), "default warn enabled");
    assertEq(!filter.isEnabled("other::mod", .Info), "default info disabled");

    // 6. ServerAddr & Builder env overrides
    const addr = ServerAddr.parse("127.0.0.1:7777").?;
    assertEq(addr.port == 7777, "ServerAddr port");
    let builder = Builder.init();
    * = builder.withRetentionMs(10000).withGrpcWeb(true).withRecordingPath("/tmp/rec.jsonl");
    assertEq(builder.applyEnvOverride("TOKIO_CONSOLE_BIND", "[::1]:6670"), "env bind override");
    assertEq(builder.server_addr.port == 6670, "builder overridden port");
    assertEq(builder.validate(), "builder valid");

    // 7. Full ConsoleLayer + Aggregator + Server lifecycle
    const anchor = TimeAnchor.init(1_000_000, Timestamp.fromMillis(1700000000000));
    let layer = ConsoleLayer.init(alloc, builder, anchor)?;
    defer layer.deinit(alloc);
    const server = Server.init(builder);
    assertEq(server.routeRpc(PATH_WATCH_UPDATES).? == .WatchUpdates, "server RPC route");

    assertEq(layer.registerCallsite(alloc, CallsiteMeta{ meta_id: 100, name: "runtime.spawn", target: "tokio::task", is_span: true })?, "reg spawn");
    assertEq(layer.registerCallsite(alloc, CallsiteMeta{ meta_id: 101, name: "runtime.waker", target: "tokio::task::waker", is_span: false })?, "reg waker");
    assertEq(layer.registerCallsite(alloc, CallsiteMeta{ meta_id: 102, name: "runtime.resource", target: "tokio::time", is_span: true })?, "reg resource");

    const task_fields: [4]VisitField = [
        VisitField{ name: "task.name", value: FieldValue.fromStr("worker-a") },
        VisitField{ name: "kind", value: FieldValue.fromStr("task") },
        VisitField{ name: "loc.file", value: FieldValue.fromStr("src/worker.rs") },
        VisitField{ name: "loc.line", value: FieldValue.fromU64(42) },
    ];
    const tid = layer.onNewSpan(alloc, 100, 1_100_000, &task_fields)?;
    layer.onEnter(alloc, tid, 1_200_000)?;
    const wake_fields: [2]VisitField = [
        VisitField{ name: "task.id", value: FieldValue.fromU64(tid) },
        VisitField{ name: "op", value: FieldValue.fromStr("waker.wake") },
    ];
    layer.onEvent(alloc, 101, 1_250_000, &wake_fields)?;
    layer.onExit(alloc, tid, 1_500_000)?;

    let upd = server.handleWatchUpdates(&layer, alloc, 2_000_000, false)?;
    defer upd.deinit(alloc);
    assertEq(upd.task_update.?.new_tasks.items.len == 1, "1 new task in update");
    assertEq(upd.task_update.?.stats_update.items[0].value.wakes == 1, "1 wake recorded");
    assertEq(upd.task_update.?.stats_update.items[0].value.self_wakes == 1, "1 self-wake recorded");
    assertEq(upd.task_update.?.stats_update.items[0].value.poll_stats.?.polls == 1, "1 poll recorded");

    let det = (server.handleWatchTaskDetails(&layer, alloc, tid, 2_000_000)?).?;
    defer det.deinit(alloc);
    assertEq(det.task_id.?.id == tid, "task details id matches");

    // Pause / Resume & retention cleanup
    assertEq(server.handlePause(&layer).temporalityEnum() == .Paused, "server paused");
    assertEq(server.handleResume(&layer).temporalityEnum() == .Live, "server resumed");
    layer.onClose(alloc, tid, 2_000_000)?;
    const purged = layer.aggregator.cleanupClosed(alloc, 20_000_000_000);
    assertEq(purged == 1, "closed task purged after retention");

    // 8. IdDataTable, EventRingBuffer, WatchRegistry, MetadataRegistry
    let idt = IdDataTable.init();
    defer idt.deinit(alloc);
    idt.insert(alloc, IdDataEntry.init(1, 100, 1000, 0))?;
    assertEq(idt.contains(1), "IdDataTable contains 1");
    const dirty_ids = idt.sinceLastUpdate(alloc)?;
    defer alloc.free(dirty_ids);
    assertEq(dirty_ids.len == 1, "1 dirty id");

    let ring = EventRingBuffer.init(alloc, 4)?;
    defer ring.deinit(alloc);
    assertEq(ring.push(BufferedEvent{ kind: .Spawn, entity_id: 1 }), "ring push 1");
    assertEq(ring.pop().?.entity_id == 1, "ring pop 1");

    let watches = WatchRegistry.init();
    defer watches.deinit(alloc);
    const s1 = watches.subscribeState(alloc, .Live)?;
    assertEq(watches.broadcastState(.Paused) == 1, "state broadcast notified 1");
    assertEq(watches.unsubscribe(s1), "unsubscribe s1");
    assertEq(watches.pruneClosed() == 1, "pruned 1 closed sub");

    let mreg = MetadataRegistry.init();
    defer mreg.deinit(alloc);
    assertEq(mreg.register(alloc, MetadataInput{
        id: 100,
        name: "runtime.spawn",
        target: "tokio::task",
        kind: .Span,
        level: .Trace,
    })?, "register metadata 100");
    let reg_proto = mreg.takePendingProto(alloc)?;
    defer reg_proto.deinit(alloc);
    assertEq(reg_proto.metadata.items.len == 1, "pending metadata proto len == 1");
    assertEq(mreg.pendingCount() == 0, "pending metadata cleared");

    // Sync primitives smoke check
    let mu = SyncMutex.init();
    assertEq(mu.tryLock(), "mutex lock");
    assertEq(!mu.tryLock(), "mutex contention");
    mu.unlock();

    let rw = SyncRwLock.init();
    assertEq(rw.tryRead(), "rw read");
    assertEq(!rw.tryWrite(), "rw write blocked");
    rw.releaseRead();
    assertEq(rw.tryWrite(), "rw write acquired");
    rw.releaseWrite();

    let cq = CommandQueue.init(4);
    defer cq.deinit(alloc);
    assertEq(cq.push(alloc, AggregatorCommand.pause())?, "cq push");
    assertEq(cq.pop().?.tag == .Pause, "cq pop");

    std.debug.print("PASS: testPkgConsoleSubscriber (all assertions passed)\n", .{});
}
