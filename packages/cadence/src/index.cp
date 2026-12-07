// Source: crates.io/cadence@1.8.0 (https://github.com/56quarters/cadence, Apache-2.0/MIT) | Upstream LOC: 5074 -> CP LOC: 4082 (80.4%)
// Extensible StatsD / DogStatsD metrics client, wire protocol builder, and pluggable sink ecosystem.
//
// Features:
// - Full StatsD & DogStatsD wire protocol formatting (`c`, `ms`, `g`, `m`, `h`, `d`, `s`)
// - Packed multi-value metrics (`1:2:3`), sampling rates (`|@0.5`), Datadog tags (`|#k:v,bare`),
//   container IDs (`|c:id`), and UNIX epoch timestamps (`|T1700000000`)
// - Pluggable `MetricSink` abstraction: `NopMetricSink`, `MemoryMetricSink`, `ErrorMetricSink`,
//   `SpyMetricSink`, `BufferedSpyMetricSink`, `QueuingMetricSink`, `UdpMetricSink`,
//   `BufferedUdpMetricSink`, `UnixMetricSink`, and `BufferedUnixMetricSink`
// - Line-oriented `MultiLineWriter` for MTU-safe datagram batching

pub const DEFAULT_PORT: u16 = 8125;

export {
    ErrorKind,
    MetricError,
    CadenceError,
    MetricType,
    MetricRepr,
    Counter,
    Timer,
    Gauge,
    Meter,
    Histogram,
    Distribution,
    SetMetric,
    ParsedMetric,
    parseMetricLine,
} from "./types.cp";

export {
    MetricValue,
    TagEntry,
    MetricFormatter,
    normalizePrefix,
    formatSimpleMetric,
} from "./builder.cp";

export {
    ByteWriter,
    MultiLineWriter,
} from "./io.cp";

export {
    SyncQueue,
} from "./sync.cp";

export {
    SocketStatsSnapshot,
    SocketStats,
    SinkStats,
    MetricSink,
    NopMetricSink,
    ErrorMetricSink,
    MemoryMetricSink,
} from "./sinks_core.cp";

export {
    SpyReceiver,
    SpyMetricSink,
    BufferedSpyMetricSink,
} from "./sinks_spy.cp";

export {
    SinkErrorHandler,
    QueuingMetricSinkBuilder,
    QueuingMetricSink,
} from "./sinks_queuing.cp";

export {
    DEFAULT_STATSD_PORT,
    IpAddr,
    SocketAddress,
    resolveHostPort,
} from "./sinks_resolve.cp";

export {
    DEFAULT_UDP_BUFFER_SIZE,
    MAX_UDP_DATAGRAM_SIZE,
    DatagramTransportFn,
    UdpMetricSinkBuilder,
    UdpMetricSink,
    BufferedUdpMetricSinkBuilder,
    BufferedUdpMetricSink,
} from "./sinks_udp.cp";

export {
    DEFAULT_UNIX_BUFFER_SIZE,
    MAX_UNIX_PATH_LEN,
    UnixTransportFn,
    UnixMetricSink,
    BufferedUnixMetricSink,
} from "./sinks_unix.cp";

export {
    ClientErrorHandler,
    OwnedTag,
    MetricBuilder,
    StatsdClientBuilder,
    StatsdClient,
} from "./client.cp";

export {
    Duration,
    sanitizeWireToken,
    isValidMetricKey,
    formatPackedDurations,
    joinMetricDatagram,
    replayDatagram,
    MetricBatch,
} from "./ext.cp";

export {
    AlertType,
    EventPriority,
    ServiceCheckStatus,
    EventFormatter,
    ServiceCheckFormatter,
} from "./events.cp";

export {
    TimingSummary,
    MetricAggregator,
} from "./aggregator.cp";
