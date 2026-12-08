// Tests for prodash (crates.io/prodash@31.0.1)
const std = @import("std");
import {
    List,
    Duration,
    formatTimeForMessages,
    formatDatetimeSeconds,
    MessageLevel,
    LogMessage,
    MessageCopyState,
    MessageRingBuffer,
    Key,
    SiblingLocation,
    Unit,
    DisplayMode,
    ThroughputDisplay,
    formatBytesSingle,
    formatDurationSecs,
    formatHumanNumber,
    DynamicUnit,
    EtaEstimator,
    BarStyle,
    formatPrecisePercentage,
    StepCounter,
    LogProgress,
    Throughput,
    TreeOptions,
    TreeRoot,
    SnapshotItem,
    DoOrDiscard,
    ThroughputOnDrop,
    ProgressReader,
    ProgressWriter,
    ProgressSummary,
    LineOptions,
    LineEngine,
    LineStepOutcome,
    stripAnsiCodes,
    visibleWidth,
    TuiOptions,
    TuiEvent,
    TuiEventKind,
    TuiEngine,
} from "prodash";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Time & Duration formatting
    let tbuf: [16]u8 = @splat(0);
    const hms = formatTimeForMessages(3661_000, &tbuf);
    if (!std.mem.eql(u8, hms, "01:01:01")) return error.TimeFormatFailed;
    let dtbuf: [24]u8 = @splat(0);
    const dt = formatDatetimeSeconds(0, &dtbuf);
    if (!std.mem.eql(u8, dt, "1970-01-01 00:00:00")) return error.DatetimeFormatFailed;

    // 2. MessageRingBuffer overwrite + incremental copyNew
    let ring = MessageRingBuffer.withCapacity(allocator, 2);
    defer ring.deinit();
    try ring.pushOverwrite(1000, MessageLevel.Info, "fetch", "started");
    try ring.pushOverwrite(2000, MessageLevel.Success, "fetch", "objects ok");
    let out_msgs = List<LogMessage>.new();
    defer out_msgs.deinit();
    let copy_state = ring.copyNew(&out_msgs, null);
    if (out_msgs.len != 2) return error.RingInitialCopyFailed;

    try ring.pushOverwrite(3000, MessageLevel.Failure, "fetch", "timeout");
    copy_state = ring.copyNew(&out_msgs, copy_state);
    if (out_msgs.len != 1 || !std.mem.eql(u8, out_msgs.ptr[0].text, "timeout")) {
        return error.RingIncrementalCopyFailed;
    }

    // 3. Key hierarchy & Adjacency
    const k1 = Key.root().addChild(1);
    const k1_1 = k1.addChild(1);
    const k1_2 = k1.addChild(2);
    const k2 = Key.root().addChild(2);
    if (!k1.isAncestorOf(k1_1) || !k1_1.sharesParentWith(k1_2, 1)) return error.KeyHierarchyFailed;
    if (!k1.lessThan(k1_1) || !k1_1.lessThan(k2)) return error.KeyOrderFailed;
    const sorted_keys: [4]Key = [k1, k1_1, k1_2, k2];
    const adj_1_1 = Key.adjacency(&sorted_keys, 1);
    if (adj_1_1.get(2) != SiblingLocation.Below) return error.AdjacencyFailed;

    // 4. Units, Bytes, Duration, Human, ETA, BarStyle
    let ubuf = List<u8>.new();
    defer ubuf.deinit();
    const u_bytes = Unit.bytes();
    u_bytes.formatValue(&ubuf, 2048, 4096, ThroughputDisplay.perSecond(1024));
    if (std.mem.indexOf(u8, ubuf.asSlice(), "2.00 KiB") == null) return error.UnitBytesFailed;
    if (std.mem.indexOf(u8, ubuf.asSlice(), "50%") == null) return error.UnitPctFailed;

    ubuf.clear();
    formatDurationSecs(&ubuf, 125);
    if (!std.mem.eql(u8, ubuf.asSlice(), "2m05s")) return error.UnitDurationFailed;

    ubuf.clear();
    formatHumanNumber(&ubuf, 1_500_000);
    if (!std.mem.eql(u8, ubuf.asSlice(), "1.5M")) return error.UnitHumanFailed;

    let eta = EtaEstimator.default();
    eta.observe(50, Duration.fromSecs(1));
    const rem_dur = eta.estimate(100) ?? return error.EtaMissing;
    if (rem_dur.asSecs() != 2) return error.EtaWrong;

    ubuf.clear();
    BarStyle.ascii().render(&ubuf, 0.5, 4);
    if (!std.mem.eql(u8, ubuf.asSlice(), "[##>-]")) return error.BarStyleFailed;

    // 5. TreeRoot, TreeItem, DoOrDiscard, ProgressReader/Writer
    let root = TreeOptions.default().withMessageBufferCapacity(16).create(allocator);
    defer root.deinit();
    root.setCurrentTimeMs(5000);

    let parent = try root.addChild("clone");
    parent.init(100, Unit.bytes());
    parent.set(25);
    let child = try parent.addChild("unpack");
    child.init(10, Unit.human("objs"));
    child.incBy(5);
    try child.info("unpacking packfile");

    let snap = List<SnapshotItem>.new();
    defer snap.deinit();
    root.sortedSnapshot(&snap);
    if (snap.len != 2) return error.SnapshotLenFailed;
    if (!std.mem.eql(u8, snap.ptr[0].task.name, "clone")) return error.SnapshotOrderFailed;

    let dod = DoOrDiscard.discard();
    dod.incBy(10);
    if (dod.step() != 0) return error.DiscardFailed;

    let counter = StepCounter.new(0);
    let reader = ProgressReader.withCounter("abcdef", &counter);
    let rbuf: [4]u8 = @splat(0);
    const nread = reader.read(&rbuf);
    if (nread != 4 || counter.load() != 4) return error.ReaderProgressFailed;

    // 6. LineEngine rendering & ANSI stripping
    let line_engine = LineEngine.start(LineOptions.default().withWidth(80).withColor(true));
    defer line_engine.deinit();
    let frame_out = List<u8>.new();
    defer frame_out.deinit();
    const outcome = line_engine.step(&root, Duration.fromMillis(500), &frame_out);
    if (outcome != LineStepOutcome.Rendered) return error.LineEngineFailed;
    let plain = List<u8>.new();
    defer plain.deinit();
    stripAnsiCodes(frame_out.asSlice(), &plain);
    if (std.mem.indexOf(u8, plain.asSlice(), "clone") == null) return error.LineOutputMissingTask;
    if (visibleWidth(frame_out.asSlice()) != plain.len) return error.VisibleWidthMismatch;

    // 7. TuiEngine rendering, input parsing, diff encoding
    let tui = TuiEngine.start(TuiOptions.default().withTitle("Build").withSize(80, 20));
    defer tui.deinit();
    let ansi_diff = List<u8>.new();
    defer ansi_diff.deinit();
    const changed1 = tui.renderTick(&root, Duration.fromMillis(200), &ansi_diff);
    if (changed1 == 0 || ansi_diff.len == 0) return error.TuiFirstFrameEmpty;

    let tui_text = List<u8>.new();
    defer tui_text.deinit();
    tui.renderer.dumpText(&tui_text);
    if (std.mem.indexOf(u8, tui_text.asSlice(), "Build") == null) return error.TuiTitleMissing;
    if (std.mem.indexOf(u8, tui_text.asSlice(), "Messages") == null) return error.TuiMessagesMissing;

    if (!tui.feedInput("h")) return error.TuiHelpKeyFailed;
    if (!tui.renderer.state.show_help) return error.TuiHelpNotToggled;
    if (!tui.feedInput("q")) return error.TuiQuitKeyFailed;
    if (!tui.shouldQuit()) return error.TuiQuitNotSet;
}
