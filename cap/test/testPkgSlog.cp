import {
    Level,
    FilterLevel,
    SlogError,
    Key,
    LogValue,
    BytesKind,
    SingleKV,
    BorrowedKV,
    OwnedKVList,
    ErrorValue,
    RecordLocation,
    RecordStatic,
    Record,
    TextSerializer,
    JsonSerializer,
    CollectingSerializer,
    Discard,
    BufferDrain,
    MemoryDrain,
    LevelFilter,
    Filter,
    Duplicate,
    Fuse,
    IgnoreResult,
    MutexDrain,
    Logger,
    RuntimeLevelFilter,
    SamplingDrain,
    TagFilterDrain,
    RingBufferDrain,
    FanoutDrain,
    PushFnValueSerializer,
    PushFnValue,
    formatCompact,
    formatJsonPretty,
    EnvFilterSpec,
    ModuleLevelFilter,
    StatsDrain,
    kvStr,
} from "../../packages/slog/src/index.cp";
const std = @import("std");

fn onlyAuthTag(rec: Record): bool {
    return std.mem.eql(u8, rec.tag(), "auth");
}

fn pushLazyUser(_rec: Record, ser: *PushFnValueSerializer, ctx: usize): !void {
    try ser.emitU64(@intCast(ctx));
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Level & FilterLevel parsing and ordering
    try std.testing.expectEqual(@as(usize, 1), Level.critical.asUsize());
    try std.testing.expectEqual(@as(usize, 6), Level.trace.asUsize());
    try std.testing.expect(Level.err.isAtLeast(Level.info));
    try std.testing.expect(!Level.debug.isAtLeast(Level.info));
    try std.testing.expectEqual(Level.warning, Level.fromStr("warn") orelse Level.trace);
    try std.testing.expectEqual(FilterLevel.off, FilterLevel.fromStr("OFF") orelse FilterLevel.trace);
    try std.testing.expect(FilterLevel.info.accepts(Level.warning));
    try std.testing.expect(!FilterLevel.info.accepts(Level.debug));
    try std.testing.expect(!FilterLevel.off.accepts(Level.critical));

    // 2. Hierarchical Logger + BufferDrain (text & JSON)
    let text_buf = BufferDrain.text();
    defer text_buf.deinit(alloc);
    let json_buf = BufferDrain.json();
    defer json_buf.deinit(alloc);

    let dup = Duplicate.init(text_buf.asDrain(), json_buf.asDrain());
    let lvl_filter = LevelFilter.init(dup.asDrain(), Level.info);

    const root_kvs: [2]SingleKV = [
        SingleKV.str("app", "cap-server"),
        SingleKV.int("pid", 4242),
    ];
    let root_log = try Logger.root(alloc, lvl_filter.asDrain(), root_kvs[0..2]);
    defer root_log.deinit(alloc);

    const req_kvs: [1]SingleKV = [SingleKV.str("req_id", "abc-123")];
    let child_log = try root_log.newChild(alloc, req_kvs[0..1]);
    defer child_log.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 3), child_log.kvCount());
    try std.testing.expect(child_log.isInfoEnabled());
    try std.testing.expect(!child_log.isDebugEnabled());

    // Info passes filter, debug is filtered out
    const msg_kvs: [1]SingleKV = [SingleKV.uint("status", 200)];
    try child_log.info(alloc, "request handled", msg_kvs[0..1]);
    try child_log.debugMsg(alloc, "this should be filtered out");

    try std.testing.expectEqual(@as(usize, 1), text_buf.count());
    try std.testing.expectEqual(@as(usize, 1), json_buf.count());
    try std.testing.expect(std.mem.indexOf(u8, text_buf.asSlice(), "INFO request handled") != null);
    try std.testing.expect(std.mem.indexOf(u8, text_buf.asSlice(), "app=cap-server") != null);
    try std.testing.expect(std.mem.indexOf(u8, text_buf.asSlice(), "req_id=abc-123") != null);
    try std.testing.expect(std.mem.indexOf(u8, text_buf.asSlice(), "status=200") != null);
    try std.testing.expect(std.mem.indexOf(u8, json_buf.asSlice(), "\"level\":\"INFO\"") != null);
    try std.testing.expect(std.mem.indexOf(u8, json_buf.asSlice(), "\"status\":200") != null);

    // 3. Fuse & IgnoreResult & MutexDrain
    let cap_mem = MemoryDrain.withCapacityLimit(1);
    defer cap_mem.deinit(alloc);
    let fused = Fuse.init(cap_mem.asDrain());
    let log_fused = Logger.rootEmpty(fused.asDrain());
    try log_fused.infoMsg(alloc, "first ok");
    try std.testing.expectError(SlogError.DrainFused, log_fused.infoMsg(alloc, "second trips fuse"));
    try std.testing.expect(fused.isTripped());

    let ign = IgnoreResult.init(fused.asDrain());
    let log_ign = Logger.rootEmpty(ign.asDrain());
    try log_ign.infoMsg(alloc, "ignored error");
    try std.testing.expectEqual(@as(usize, 1), ign.ignoredErrorCount());

    let mtx = MutexDrain.init(Discard.init().asDrain());
    mtx.markPoisoned();
    let log_mtx = Logger.rootEmpty(mtx.asDrain());
    try std.testing.expectError(SlogError.MutexPoisoned, log_mtx.infoMsg(alloc, "poisoned"));

    // 4. RuntimeLevelFilter, SamplingDrain, RingBufferDrain, TagFilterDrain, FanoutDrain
    let mem_rt = MemoryDrain.init();
    defer mem_rt.deinit(alloc);
    let rlf = RuntimeLevelFilter.init(mem_rt.asDrain(), FilterLevel.warning);
    let log_rt = Logger.rootEmpty(rlf.asDrain());
    try log_rt.infoMsg(alloc, "dropped info");
    try std.testing.expectEqual(@as(usize, 0), mem_rt.len());
    rlf.setLevel(FilterLevel.debug);
    try log_rt.infoMsg(alloc, "accepted info");
    try std.testing.expectEqual(@as(usize, 1), mem_rt.len());

    let ring = try RingBufferDrain.init(alloc, 2);
    defer ring.deinit(alloc);
    let log_ring = Logger.rootEmpty(ring.asDrain());
    try log_ring.infoMsg(alloc, "m1");
    try log_ring.infoMsg(alloc, "m2");
    try log_ring.infoMsg(alloc, "m3");
    try std.testing.expectEqual(@as(usize, 2), ring.len());
    if (oldest := ring.getOldest(0)) {
        try std.testing.expect(std.mem.eql(u8, oldest.msg, "m2"));
    }

    // 5. EnvFilterSpec + ModuleLevelFilter + PushFnValue + Compact/Pretty formatters
    let spec = try EnvFilterSpec.parse(alloc, "warn,app::http=debug,app::http::noise=off");
    defer spec.deinit(alloc);
    try std.testing.expect(spec.accepts("app::http::handler", Level.debug));
    try std.testing.expect(!spec.accepts("app::http::noise", Level.critical));
    try std.testing.expect(!spec.accepts("other::mod", Level.info));
    try std.testing.expect(spec.accepts("other::mod", Level.warning));

    const pfv = PushFnValue.init(pushLazyUser, 777);
    const dummy_rec = Record.simple(Level.info, "lazy", &.{});
    const eval_v = try pfv.evaluate(dummy_rec);
    try std.testing.expect(eval_v.eql(LogValue.fromU64(777)));

    const compact = try formatCompact(alloc, dummy_rec, child_log.list(), false);
    defer alloc.free(compact);
    try std.testing.expect(std.mem.indexOf(u8, compact, "[INFO] lazy") != null);

    const pretty = try formatJsonPretty(alloc, dummy_rec, child_log.list());
    defer alloc.free(pretty);
    try std.testing.expect(std.mem.indexOf(u8, pretty, "\"level\": \"INFO\"") != null);

    // 6. ErrorValue & CollectingSerializer
    const ev = ErrorValue.withCause("db query failed", "connection reset");
    const chain = try ev.formatChain(alloc);
    defer alloc.free(chain);
    try std.testing.expect(std.mem.eql(u8, chain, "db query failed: connection reset"));

    let cs = CollectingSerializer.init();
    defer cs.deinit(alloc);
    try cs.emitAll(alloc, child_log.list(), BorrowedKV.fromSlice(msg_kvs[0..1]));
    try std.testing.expect(std.mem.eql(u8, cs.findLast("req_id") orelse "", "abc-123"));

    // 7. StatsDrain & prelude helpers
    let stats_d = StatsDrain.init(Discard.init().asDrain());
    let log_stats = Logger.rootEmpty(stats_d.asDrain());
    const pkv: [1]SingleKV = [kvStr("env", "prod")];
    try log_stats.warn(alloc, "high latency", pkv[0..1]);
    try log_stats.errMsg(alloc, "timeout");
    try std.testing.expectEqual(@as(u64, 2), stats_d.snapshot().total());
    try std.testing.expectEqual(@as(u64, 1), stats_d.snapshot().errorSeverityCount());
}
