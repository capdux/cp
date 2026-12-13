// Comprehensive test suite for packages/console-api (console-api@0.9.0 pure-CP port)

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    Timestamp, Duration, zigzagEncode64, zigzagDecode64,
    Id, MetaId, SpanId, Location, FieldName, FieldValue, Field, Span,
    MetadataKind, MetadataLevel, Metadata, NewMetadata, RegisterMetadata,
    PollStats, Attribute,
    TaskKind, DurationHistogram, TaskStats, ConsoleTask, PollTimesHistogram,
    TaskDetails, TaskStatsEntry, TaskUpdate,
    KnownResourceKind, ResourceKind, ResourceStats, PollOp, Resource,
    ResourceStatsEntry, ResourceUpdate,
    AsyncOpStats, AsyncOp, AsyncOpStatsEntry, AsyncOpUpdate,
    INSTRUMENT_SERVICE_NAME, PATH_WATCH_UPDATES, Temporality,
    TaskDetailsRequest, State, Update, InstrumentMethod,
    InstrumentClientConfig, InstrumentServerConfig,
    TRACE_SERVICE_NAME, PATH_WATCH_TRACE, WatchRequest, ThreadNameEntry,
    RegisterThreads, Enter, Exit, Close, TraceEvent,
    TraceClientConfig, TraceServerConfig,
} from "../../packages/console-api/src/index.cp";

fn assertEq(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. ZigZag & Timestamp / Duration roundtrip
    assertEq(zigzagDecode64(zigzagEncode64(0)) == 0, "zigzag 0");
    assertEq(zigzagDecode64(zigzagEncode64(-1)) == -1, "zigzag -1");
    assertEq(zigzagDecode64(zigzagEncode64(42)) == 42, "zigzag 42");
    assertEq(zigzagDecode64(zigzagEncode64(-123456789)) == -123456789, "zigzag neg");

    const ts = Timestamp.fromMillis(1700000123456);
    let ts_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer ts_buf.deinit(alloc);
    ts.encode(&ts_buf, alloc)?;
    const ts_dec = Timestamp.decode(ts_buf.items)?;
    assertEq(ts.eql(ts_dec), "Timestamp roundtrip");

    const dur = Duration.fromNanos(3_500_000_000);
    let dur_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer dur_buf.deinit(alloc);
    dur.encode(&dur_buf, alloc)?;
    const dur_dec = Duration.decode(dur_buf.items)?;
    assertEq(dur.eql(dur_dec), "Duration roundtrip");

    // 2. Common types: Location, Field, Metadata
    const loc = Location.init("src/main.rs", "app::worker", 42, 8);
    const loc_disp = loc.formatDisplay(alloc)?;
    defer alloc.free(loc_disp);
    assertEq(strEq(loc_disp, "app::worker:42:8"), "Location display");

    const f = Field{
        name: FieldName.fromStr("task.name"),
        value: FieldValue.fromStr("worker-1"),
        metadata_id: MetaId.fromU64(7),
    };
    const f_disp = f.formatDisplay(alloc)?;
    defer alloc.free(f_disp);
    assertEq(strEq(f_disp, "task.name=worker-1"), "Field display");

    let f_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer f_buf.deinit(alloc);
    f.encode(&f_buf, alloc)?;
    let f_dec = Field.decode(alloc, f_buf.items)?;
    defer f_dec.deinit(alloc);
    assertEq(f_dec.metadata_id.?.id == 7, "Field metadata_id roundtrip");
    assertEq(strEq(f_dec.name.?.str_name, "task.name"), "Field name roundtrip");
    assertEq(strEq(f_dec.value.?.str_val, "worker-1"), "Field value roundtrip");

    // Enum name conversions
    assertEq(MetadataKind.fromStrName("SPAN").? == .Span, "MetadataKind SPAN");
    assertEq(MetadataKind.fromStrName("EVENT").? == .Event, "MetadataKind EVENT");
    assertEq(MetadataLevel.fromStrName("WARN").? == .Warn, "MetadataLevel WARN");
    assertEq(strEq(MetadataLevel.Debug.asStrName(), "DEBUG"), "MetadataLevel DEBUG");
    assertEq(TaskKind.fromStrName("BLOCKING").? == .Blocking, "TaskKind BLOCKING");
    assertEq(KnownResourceKind.fromStrName("TIMER").? == .Timer, "KnownResourceKind TIMER");
    assertEq(Temporality.fromStrName("PAUSED").? == .Paused, "Temporality PAUSED");

    // 3. Full Update message roundtrip (Tasks + Resources + AsyncOps + Metadata)
    let update = Update{
        now: ts,
        task_update: TaskUpdate{ dropped_events: 2 },
        resource_update: ResourceUpdate{ dropped_events: 1 },
        async_op_update: AsyncOpUpdate{ dropped_events: 3 },
        new_metadata: RegisterMetadata{},
    };
    const task = ConsoleTask{
        id: Id.fromU64(101),
        metadata: MetaId.fromU64(5),
        kind: @intFromEnum(TaskKind.Spawn),
    };
    update.task_update.?.new_tasks.append(alloc, task)?;
    update.task_update.?.stats_update.append(alloc, TaskStatsEntry{
        key: 101,
        value: TaskStats{
            created_at: ts,
            wakes: 12,
            self_wakes: 3,
            poll_stats: PollStats{ polls: 15, busy_time: dur },
        },
    })?;
    const res = Resource{
        id: Id.fromU64(201),
        metadata: MetaId.fromU64(6),
        concrete_type: "tokio::time::Sleep",
        kind: ResourceKind.fromKnown(.Timer),
        is_internal: false,
    };
    update.resource_update.?.new_resources.append(alloc, res)?;
    const op = AsyncOp{
        id: Id.fromU64(301),
        metadata: MetaId.fromU64(7),
        source: "Mutex::lock",
        resource_id: Id.fromU64(201),
    };
    update.async_op_update.?.new_async_ops.append(alloc, op)?;

    let upd_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer upd_buf.deinit(alloc);
    update.encode(&upd_buf, alloc)?;

    let upd_dec = Update.decode(alloc, upd_buf.items)?;
    defer upd_dec.deinit(alloc);
    assertEq(upd_dec.now.?.eql(ts), "Update.now");
    assertEq(upd_dec.task_update.?.dropped_events == 2, "TaskUpdate.dropped_events");
    assertEq(upd_dec.task_update.?.new_tasks.items.len == 1, "TaskUpdate.new_tasks len");
    assertEq(upd_dec.task_update.?.new_tasks.items[0].id.?.id == 101, "Task.id");
    assertEq(upd_dec.task_update.?.stats_update.items[0].value.wakes == 12, "TaskStats.wakes");
    assertEq(upd_dec.resource_update.?.new_resources.items.len == 1, "ResourceUpdate len");
    assertEq(strEq(upd_dec.resource_update.?.new_resources.items[0].concrete_type, "tokio::time::Sleep"), "Resource.concrete_type");
    assertEq(upd_dec.async_op_update.?.new_async_ops.items.len == 1, "AsyncOpUpdate len");
    assertEq(strEq(upd_dec.async_op_update.?.new_async_ops.items[0].source, "Mutex::lock"), "AsyncOp.source");

    // 4. TaskDetails roundtrip
    const details = TaskDetails{
        task_id: Id.fromU64(101),
        now: ts,
        poll_times_histogram: PollTimesHistogram{
            tag: .Histogram,
            histogram: DurationHistogram{
                raw_histogram: "HIST",
                max_value: 5000,
                high_outliers: 2,
                highest_outlier: 9000,
            },
        },
    };
    let det_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer det_buf.deinit(alloc);
    details.encode(&det_buf, alloc)?;
    let det_dec = TaskDetails.decode(alloc, det_buf.items)?;
    defer det_dec.deinit(alloc);
    assertEq(det_dec.task_id.?.id == 101, "TaskDetails.task_id");
    assertEq(det_dec.poll_times_histogram.?.histogram.max_value == 5000, "DurationHistogram.max_value");
    assertEq(det_dec.poll_times_histogram.?.histogram.highest_outlier.? == 9000, "DurationHistogram.highest_outlier");

    // 5. TraceEvent & gRPC routing
    const te = TraceEvent{
        tag: .EnterSpan,
        enter_span: Enter{ span_id: SpanId.fromU64(55), thread_id: 9, at: ts },
    };
    let te_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer te_buf.deinit(alloc);
    te.encode(&te_buf, alloc)?;
    let te_dec = TraceEvent.decode(alloc, te_buf.items)?;
    defer te_dec.deinit(alloc);
    assertEq(te_dec.tag == .EnterSpan, "TraceEvent tag");
    assertEq(te_dec.enter_span.span_id.?.id == 55, "Enter.span_id");
    assertEq(te_dec.enter_span.thread_id == 9, "Enter.thread_id");

    const srv = InstrumentServerConfig.init();
    assertEq(srv.routePath(PATH_WATCH_UPDATES).? == .WatchUpdates, "InstrumentServer route");
    assertEq(strEq(INSTRUMENT_SERVICE_NAME, "rs.tokio.console.instrument.Instrument"), "Instrument service name");
    const tsrv = TraceServerConfig.init();
    assertEq(tsrv.isWatchPath(PATH_WATCH_TRACE), "TraceServer route");
    assertEq(strEq(TRACE_SERVICE_NAME, "rs.tokio.console.trace.Trace"), "Trace service name");

    // Clean up stack-built arrays
    update.task_update.?.new_tasks.deinit(alloc);
    update.task_update.?.stats_update.deinit(alloc);
    update.resource_update.?.new_resources.deinit(alloc);
    update.async_op_update.?.new_async_ops.deinit(alloc);

    std.debug.print("PASS: testPkgConsoleApi (all assertions passed)\n", .{});
}
