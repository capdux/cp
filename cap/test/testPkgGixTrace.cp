// cap/test/testPkgGixTrace.cp — Comprehensive tests for gix-trace package
import { test, expect } from "cap:test";
import {
    Level,
    EventLevel,
    MAX_LEVEL,
    Span,
    DisabledSpan,
    Field,
    FieldSet,
    CpuTime,
    formatDurationNs,
    selfPercent,
    TagBuilder,
    DefaultTagParser,
    TreeArena,
    NO_PARENT,
    PrettyConfig,
    FilteredPretty,
    LayerFilter,
    ForestLayer,
    coarse,
    detail,
    infoEvent,
    init as traceInit,
    isInitialized,
    resetGlobalInit,
    EnvFilter,
    JsonPrinter,
    JsonPrinterConfig,
} from "gix-trace";
import { CpVec } from "cap:col";

const std = @import("std");

test("gix-trace: Level, Span coarse/detail, fields, and ScopeGuard", () => {
    expect(MAX_LEVEL == Level.Detail).toBe(true);
    expect(Level.Coarse.isEnabledUnder(Level.Detail)).toBe(true);
    expect(Level.Detail.isEnabledUnder(Level.Coarse)).toBe(false);
    expect(Level.fromStr("COARSE") == Level.Coarse).toBe(true);
    expect(EventLevel.fromStr("warn") == EventLevel.Warn).toBe(true);

    let sp = coarse("pack.traverse");
    {
        let guard = sp.intoScope();
        defer guard.deinit();
        sp.record("pack", "pack-abc.idx");
        sp.recordU64("objects", 1024);
        sp.recordBool("thin", false);
        expect(sp.isEnabled()).toBe(true);
        expect(sp.fieldCount() == 3).toBe(true);
    }
    expect(sp.isClosed()).toBe(true);

    let d = detail("decode.delta");
    d.close();
    expect(d.isClosed()).toBe(true);

    const noop = DisabledSpan.coarse("ignored");
    expect(noop.isEnabled()).toBe(false);

    const ev = infoEvent("index loaded");
    expect(ev.level == EventLevel.Info).toBe(true);
});

test("gix-trace: CpuTime, duration formatting, FieldSet, and TagBuilder", () => {
    const c1 = CpuTime.fromUserSystem(500_000, 100_000);
    const c2 = CpuTime.fromUserSystem(200_000, 50_000);
    const diff = c1.saturatingSub(c2);
    expect(diff.total_ns == 350_000).toBe(true);

    let buf: [32]u8 = undefined;
    expect(std.mem.eql(u8, formatDurationNs(500, &buf), "500ns")).toBe(true);
    expect(std.mem.eql(u8, formatDurationNs(2_500_000, &buf), "2.50ms")).toBe(true);
    expect(selfPercent(25, 100) == 25.0).toBe(true);

    let fs = FieldSet.init();
    * = fs.set(Field.fromStr("repo", "gitoxide"));
    * = fs.set(Field.fromI64("depth", 3));
    expect(fs.len() == 2 && fs.contains("repo")).toBe(true);
    let fbuf: [128]u8 = undefined;
    const fstr = fs.formatAll(&fbuf, ", ");
    expect(std.mem.indexOf(u8, fstr, "repo=gitoxide") != null).toBe(true);
    expect(std.mem.indexOf(u8, fstr, "depth=3") != null).toBe(true);

    let tb = TagBuilder.init();
    * = tb.withPrefix("gix").withSuffix("INFO").withIcon("i");
    const tag = tb.build();
    let tbuf: [64]u8 = undefined;
    const badge = tag.formatBadge(&tbuf, true, false);
    expect(std.mem.eql(u8, badge, "i gix.INFO")).toBe(true);

    const parser = DefaultTagParser.init();
    const err_tag = parser.parseEvent(EventLevel.Error, "gix");
    expect(std.mem.eql(u8, err_tag.suffix, "ERROR")).toBe(true);
});

test("gix-trace: ForestLayer nested spans, events, pretty tree output, and filtering", () => {
    let layer = ForestLayer.initCapture();
    defer layer.deinit();

    const root_id = layer.enterCoarse("git.fetch");
    layer.recordCurrentField(Field.fromStr("remote", "origin"));
    expect(layer.activeDepth() == 1).toBe(true);

    const child_id = layer.enterDetail("pack.receive");
    * = layer.emitInfo("receiving objects");
    layer.exitSpanWithDuration(child_id, 4_000_000, CpuTime.fromTotalNs(2_000_000));

    layer.exitSpanWithDuration(root_id, 10_000_000, CpuTime.fromTotalNs(5_000_000));
    expect(layer.activeDepth() == 0).toBe(true);

    const st = layer.stats();
    expect(st.span_count == 2 && st.event_count == 1 && st.root_count == 1).toBe(true);

    const res = layer.flush();
    expect(res.ok && res.processed_nodes == 3).toBe(true);
    const out = layer.capturedOutput();
    expect(std.mem.indexOf(u8, out, "git.fetch") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "pack.receive") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "receiving objects") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "remote=origin") != null).toBe(true);

    // FilteredPretty hides fast spans under threshold
    let arena = TreeArena.init();
    defer arena.deinit();
    const fast = arena.openSpan(NO_PARENT, Level.Detail, "gix::fast", "tiny", null);
    arena.closeSpanWithDuration(fast, 100, CpuTime.zero());
    const slow = arena.openSpan(NO_PARENT, Level.Coarse, "gix::slow", "heavy", null);
    arena.closeSpanWithDuration(slow, 5_000_000, CpuTime.zero());

    const fp = FilteredPretty.init(1_000_000, "gix::");
    let fbuf = CpVec<u8>.new();
    defer fbuf.deinit();
    fp.formatArena(&arena, &fbuf);
    expect(std.mem.indexOf(u8, fbuf.asSlice(), "heavy") != null).toBe(true);
    expect(std.mem.indexOf(u8, fbuf.asSlice(), "tiny") == null).toBe(true);

    // Coarse-only filter rejects Detail spans
    let coarse_layer = ForestLayer.initWithConfig(PrettyConfig.compactAscii(), LayerFilter.coarseOnly());
    defer coarse_layer.deinit();
    expect(coarse_layer.enterDetail("skipped") == NO_PARENT).toBe(true);
    expect(coarse_layer.enterCoarse("kept") != NO_PARENT).toBe(true);

    // Global init idempotency
    resetGlobalInit();
    expect(!isInitialized()).toBe(true);
    expect(traceInit()).toBe(true);
    expect(traceInit()).toBe(false);
    expect(isInitialized()).toBe(true);

    // EnvFilter parsing & target specificity
    const ef = EnvFilter.parse("coarse,gix::pack=detail,gix::secret=off");
    expect(ef.allowsSpan(Level.Coarse, "gix::odb")).toBe(true);
    expect(ef.allowsSpan(Level.Detail, "gix::odb")).toBe(false);
    expect(ef.allowsSpan(Level.Detail, "gix::pack::index")).toBe(true);
    expect(ef.allowsSpan(Level.Coarse, "gix::secret::key")).toBe(false);

    // JsonPrinter tree & Chrome Trace output
    let jbuf = CpVec<u8>.new();
    defer jbuf.deinit();
    JsonPrinter.init().formatArena(&arena, &jbuf);
    expect(std.mem.indexOf(u8, jbuf.asSlice(), "\"kind\":\"span\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, jbuf.asSlice(), "\"heavy\"") != null).toBe(true);

    let cbuf = CpVec<u8>.new();
    defer cbuf.deinit();
    JsonPrinter.withConfig(JsonPrinterConfig.chromeTrace(10, 20)).formatArena(&arena, &cbuf);
    expect(std.mem.indexOf(u8, cbuf.asSlice(), "\"traceEvents\"") != null).toBe(true);
});
