// Source: crates.io/yamux@0.14.1 (https://github.com/paritytech/yamux, Apache-2.0 OR MIT) | Upstream LOC: 3319 -> CP LOC: 2698 (81.3%)
//
// Yamux stream multiplexer over reliable, ordered connections with BDP auto-tuning
// flow control, RTT measurement, and full wire framing.
// Ported 1:1 from crates.io/yamux@0.14.1 to pure CP.

export {
    HeaderDecodeError,
    FrameDecodeError,
    GoAwayCode,
    ConnectionError,
} from "./error.cp";

export {
    Chunk,
    Chunks,
} from "./chunks.cp";

export {
    HEADER_SIZE,
    PROTOCOL_VERSION,
    Tag,
    CONNECTION_ID,
    StreamId,
    Flags,
    SYN,
    ACK,
    FIN,
    RST,
    Header,
    HeaderDecodeResult,
    Frame,
    DecodeFrameResult,
    DEFAULT_MAX_FRAME_SIZE,
    FrameCodec,
} from "./frame.cp";

export {
    KIB,
    MIB,
    GIB,
    DEFAULT_CREDIT,
    MAX_ACK_BACKLOG,
    DEFAULT_SPLIT_SEND_SIZE,
    PING_INTERVAL_NS,
    Config,
    RttAction,
    Rtt,
    FlowController,
} from "./flow_control.cp";

export {
    StreamState,
    HandshakeFlag,
    Stream,
    StreamReadResult,
    StreamWriteResult,
} from "./stream.cp";

export {
    Mode,
    ConnectionState,
    ConnectionEvent,
    OpenStreamResult,
    ConnReadResult,
    ConnWriteResult,
    Connection,
} from "./connection.cp";

export {
    ReadState,
    WriteState,
    FrameIo,
    ReadStepResult,
    TaggedStream,
} from "./io.cp";

export {
    ClosingPhase,
    Closing,
    CleanupPhase,
    Cleanup,
    ConnectionMetrics,
    Packet,
    LoopbackPair,
    StreamHandle,
    frameTagName,
    formatHeaderSummary,
    collectActiveStreamIds,
} from "./closing.cp";
