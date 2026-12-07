// Tests for cadence (crates.io/cadence@1.8.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_PORT,
    CadenceError,
    ErrorKind,
    MetricType,
    MetricValue,
    MetricFormatter,
    parseMetricLine,
    NopMetricSink,
    ErrorMetricSink,
    MemoryMetricSink,
    SpyMetricSink,
    BufferedSpyMetricSink,
    QueuingMetricSink,
    SocketAddress,
    UdpMetricSink,
    BufferedUdpMetricSink,
    UnixMetricSink,
    BufferedUnixMetricSink,
    StatsdClient,
    Duration,
    AlertType,
    EventPriority,
    ServiceCheckStatus,
    EventFormatter,
    ServiceCheckFormatter,
    MetricAggregator,
    sanitizeWireToken,
    isValidMetricKey,
} from "cadence";

fn countErrors(ctx: *anyopaque?, _: CadenceError) {
    if (p := ctx) {
        unsafe {
            let n: *usize = @ptrCast(@alignCast(p));
            n.* += 1;
        }
    }
}

test("cadence: StatsdClient core metric types and DogStatsD wire format", () => {
    const alloc = std.testing.allocator;
    expect(DEFAULT_PORT).toBe(8125);

    let mem = MemoryMetricSink.init(alloc);
    defer mem.deinit();

    let client = try StatsdClient.fromSink(alloc, "my.app", mem.asSink());
    defer client.deinit();

    let c = try client.count("requests", 5);
    defer c.deinit();
    expect(std.mem.eql(u8, c.asMetricStr(), "my.app.requests:5|c")).toBe(true);

    let t = try client.time("latency", 42);
    defer t.deinit();
    expect(std.mem.eql(u8, t.asMetricStr(), "my.app.latency:42|ms")).toBe(true);

    let g = try client.gauge("mem.used", 1024);
    defer g.deinit();
    expect(std.mem.eql(u8, g.asMetricStr(), "my.app.mem.used:1024|g")).toBe(true);

    let m = try client.mark("events");
    defer m.deinit();
    expect(std.mem.eql(u8, m.asMetricStr(), "my.app.events:1|m")).toBe(true);

    const packed_vals: [3]u64 = [10, 20, 30];
    let h = try client.histogramPacked("sizes", &packed_vals);
    defer h.deinit();
    expect(std.mem.eql(u8, h.asMetricStr(), "my.app.sizes:10:20:30|h")).toBe(true);

    let d = try client.distribution("dist.val", 99);
    defer d.deinit();
    expect(std.mem.eql(u8, d.asMetricStr(), "my.app.dist.val:99|d")).toBe(true);

    let s = try client.set("users.unique", 777);
    defer s.deinit();
    expect(std.mem.eql(u8, s.asMetricStr(), "my.app.users.unique:777|s")).toBe(true);

    expect(mem.len()).toBe(7);
});

test("cadence: StatsdClientBuilder default tags, container ID, sampling rate, timestamp, and parser", () => {
    const alloc = std.testing.allocator;
    let mem = MemoryMetricSink.init(alloc);
    defer mem.deinit();

    let cb = StatsdClient.builder(alloc, "svc.", mem.asSink());
    defer cb.deinit();
    * = try cb.withTag("env", "prod");
    * = try cb.withContainerId("cid-99");
    let client = try cb.build();
    defer client.deinit();

    let mb = client.countWithTags("hits", 3);
    defer mb.deinit();
    * = mb.withTag("region", "us-east").withTagValue("canary").withSamplingRate(0.5).withTimestamp(1700000000);
    try mb.trySend();

    const wire = mem.last().?;
    expect(std.mem.eql(u8, wire, "svc.hits:3|c|@0.5|#env:prod,region:us-east,canary|c:cid-99|T1700000000")).toBe(true);

    const parsed = parseMetricLine(wire).?;
    expect(std.mem.eql(u8, parsed.name, "svc.hits")).toBe(true);
    expect(std.mem.eql(u8, parsed.raw_value, "3")).toBe(true);
    expect(parsed.metric_type == MetricType.Counter).toBe(true);
    expect(std.mem.eql(u8, parsed.sampling_rate.?, "0.5")).toBe(true);
    expect(std.mem.eql(u8, parsed.container_id.?, "cid-99")).toBe(true);
    expect(parsed.timestamp.?).toBe(1700000000);
});

test("cadence: SpyMetricSink, BufferedSpyMetricSink, and QueuingMetricSink", () => {
    const alloc = std.testing.allocator;

    // BufferedSpyMetricSink batches metrics separated by '\n'
    let bspy = try BufferedSpyMetricSink.init(alloc, null, 64);
    defer bspy.deinit();
    let rx = bspy.receiver();

    * = try bspy.emit("a:1|c");
    * = try bspy.emit("b:2|g");
    expect(rx.isEmpty()).toBe(true);
    try bspy.flush();

    const batch = rx.tryRecv().?;
    defer rx.freePayload(batch);
    expect(std.mem.eql(u8, batch, "a:1|c\nb:2|g")).toBe(true);

    // QueuingMetricSink with bounded capacity + error handler
    let err_sink = ErrorMetricSink.alwaysIoError();
    let err_count: usize = 0;
    let qb = QueuingMetricSink.builder(err_sink.asSink());
    * = qb.withCapacity(2).withErrorHandler(countErrors, &err_count);
    let qsink = try qb.build(alloc);
    defer qsink.deinit();

    * = try qsink.emit("k1:1|c");
    * = try qsink.emit("k2:2|c");
    expect(qsink.queuedCount()).toBe(2);
    const drained = qsink.drainAll();
    expect(drained).toBe(2);
    expect(err_count >= 2).toBe(true);
});

test("cadence: SocketAddress resolution, UDP/Unix sinks, Events, ServiceChecks, and Aggregator", () => {
    const alloc = std.testing.allocator;

    const addr4 = try SocketAddress.parse("127.0.0.1:8125");
    expect(addr4.port).toBe(8125);
    expect(addr4.ip.isLoopback()).toBe(true);

    const addr6 = try SocketAddress.parse("[::1]:9125");
    expect(addr6.port).toBe(9125);
    expect(addr6.ip.isLoopback()).toBe(true);

    let budp = try BufferedUdpMetricSink.withCapacity(alloc, addr4, 128);
    defer budp.deinit();
    * = try budp.emit("udp.m:1|c");
    try budp.flush();
    expect(budp.stats().socket.packets_sent).toBe(1);

    let bunix = try BufferedUnixMetricSink.init(alloc, "/tmp/dogstatsd.sock");
    defer bunix.deinit();
    * = try bunix.emit("unix.m:1|c");
    try bunix.flush();
    expect(bunix.stats().socket.packets_sent).toBe(1);

    // DogStatsD Event & Service Check
    let ev = EventFormatter.init(alloc, "Deploy", "v1.2.3 ok");
    defer ev.deinit();
    * = ev.withPriority(EventPriority.Normal).withAlertType(AlertType.Success);
    const ev_wire = try ev.format();
    defer alloc.free(ev_wire);
    expect(std.mem.eql(u8, ev_wire, "_e{6,9}:Deploy|v1.2.3 ok|p:normal|t:success")).toBe(true);

    let sc = ServiceCheckFormatter.init(alloc, "db.ping", ServiceCheckStatus.Ok);
    defer sc.deinit();
    * = sc.withMessage("healthy");
    const sc_wire = try sc.format();
    defer alloc.free(sc_wire);
    expect(std.mem.eql(u8, sc_wire, "_sc|db.ping|0|m:healthy")).toBe(true);

    // Aggregator
    let agg = try MetricAggregator.init(alloc, "agg");
    defer agg.deinit();
    try agg.count("reqs", 3);
    try agg.count("reqs", 7);
    try agg.gauge("cpu", 42.5);
    try agg.timing("lat", 10.0);
    try agg.timing("lat", 20.0);
    try agg.set("uid", 101);
    try agg.set("uid", 101);
    try agg.set("uid", 202);
    expect(agg.getCounter("reqs").?).toBe(10);
    expect(agg.getSetCardinality("uid").?).toBe(2);

    let mem = MemoryMetricSink.init(alloc);
    defer mem.deinit();
    const n = try agg.flushTo(mem.asSink());
    expect(n).toBe(5);
    expect(agg.flushCount()).toBe(1);

    // Duration & key sanitization
    expect(Duration.fromMillis(1500).asMillis()).toBe(1500);
    expect(isValidMetricKey("good.key")).toBe(true);
    expect(isValidMetricKey("bad:key")).toBe(false);
    const clean = try sanitizeWireToken(alloc, "a:b|c", '_');
    defer alloc.free(clean);
    expect(std.mem.eql(u8, clean, "a_b_c")).toBe(true);
});
