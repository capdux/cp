// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 RFC 9113 wire frame inspector, strict validator, and unified frame encoder/builder.

import {
    HEADER_LEN,
    FrameError,
    Head,
    Kind,
    Reason,
    REASON_FRAME_SIZE_ERROR,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
    kindFromByte,
    kindName,
    kindToByte,
    unpackOctets2,
    unpackOctets3,
    unpackOctets4,
} from "./frame_core.cp";
import {
    DATA_FLAG_END_STREAM,
    DATA_FLAG_PADDED,
    Data,
    GoAway,
    PING_FLAG_ACK,
    PING_PAYLOAD_LEN,
    Ping,
    Priority,
    Reset,
    StreamDependency,
    WindowUpdate,
} from "./frame_control.cp";
import {
    DEFAULT_MAX_FRAME_SIZE,
    MAX_INITIAL_WINDOW_SIZE,
    MAX_MAX_FRAME_SIZE,
    SETTINGS_FLAG_ACK,
    Settings,
} from "./frame_settings.cp";
import {
    HEADERS_FLAG_END_HEADERS,
    HEADERS_FLAG_END_STREAM,
    HEADERS_FLAG_PADDED,
    HEADERS_FLAG_PRIORITY,
    Headers,
    PushPromise,
} from "./frame_headers.cp";
import { Encoder } from "./hpack_encoder.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Severity of an HTTP/2 wire frame compliance diagnostic.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum InspectionSeverity {
    /// Frame is completely valid per RFC 9113.
    Valid,
    /// Non-fatal advisory (e.g., undefined reserved flag bits set or unknown extension frame).
    Warning,
    /// Stream-level RFC 9113 violation (`RST_STREAM`).
    StreamError,
    /// Connection-level RFC 9113 violation (`GOAWAY`).
    ConnectionError,
}

/// Detailed RFC 9113 compliance report for a single raw wire frame.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FrameInspectionReport {
    /// Parsed frame type.
    pub frame_kind: Kind = Kind.Unknown;
    /// Parsed 31-bit stream identifier.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Raw flags byte.
    pub flags: u8 = 0;
    /// Declared 24-bit payload length.
    pub payload_len: usize = 0;
    /// Total wire bytes (`HEADER_LEN + payload_len`).
    pub wire_len: usize = 0;
    /// Whether the reserved MSB of the stream ID field was set on the wire.
    pub reserved_msb_set: bool = false;
    /// Whether undefined flag bits were set for this frame type.
    pub unknown_flags_set: bool = false;
    /// Compliance severity.
    pub severity: InspectionSeverity = InspectionSeverity.Valid;
    /// Recommended HTTP/2 error reason if `severity` is an error.
    pub recommended_reason: Reason = Reason{ code: 0 };
    /// Human-readable diagnostic message.
    pub message: string = "ok";
}

/// Returns the bitmask of RFC 9113 defined flags for `frame_kind`.
pub fn definedFlagsMask(frame_kind: Kind): u8 {
    match (frame_kind) {
        Kind.Data => return DATA_FLAG_END_STREAM | DATA_FLAG_PADDED;
        Kind.Headers => return HEADERS_FLAG_END_STREAM | HEADERS_FLAG_END_HEADERS | HEADERS_FLAG_PADDED | HEADERS_FLAG_PRIORITY;
        Kind.Priority => return 0;
        Kind.Reset => return 0;
        Kind.Settings => return SETTINGS_FLAG_ACK;
        Kind.PushPromise => return HEADERS_FLAG_END_HEADERS | HEADERS_FLAG_PADDED;
        Kind.Ping => return PING_FLAG_ACK;
        Kind.GoAway => return 0;
        Kind.WindowUpdate => return 0;
        Kind.Continuation => return HEADERS_FLAG_END_HEADERS;
        Kind.Unknown => return 0xFF;
    }
}

/// Inspects a raw HTTP/2 wire frame slice against RFC 9113 Section 4 & Section 6 rules.
///
/// Validates frame header completeness, `max_frame_size`, stream ID zero/non-zero rules,
/// exact payload sizes (PING=8, PRIORITY=5, RST_STREAM=4, WINDOW_UPDATE=4, GOAWAY>=8,
/// SETTINGS%6==0, SETTINGS ACK=0), padding bounds, and reserved flag bits.
pub fn inspectWireFrame(wire: []const u8, max_frame_size: u32): FrameInspectionReport {
    if (wire.len < HEADER_LEN) {
        return FrameInspectionReport{
            frame_kind: Kind.Unknown,
            stream_id: StreamId.zero(),
            flags: 0,
            payload_len: 0,
            wire_len: wire.len,
            reserved_msb_set: false,
            unknown_flags_set: false,
            severity: InspectionSeverity.ConnectionError,
            recommended_reason: REASON_FRAME_SIZE_ERROR,
            message: "truncated frame header (< 9 bytes)",
        };
    }

    const plen = unpackOctets3(wire, 0) as usize;
    const fkind = kindFromByte(wire[3]);
    const fl = wire[4];
    const parsed_sid = StreamId.parseAt(wire, 5);
    const defined_mask = definedFlagsMask(fkind);
    const has_unknown_flags = (fl & (0xFF ^ defined_mask)) != 0;

    let report = FrameInspectionReport{
        frame_kind: fkind,
        stream_id: parsed_sid.stream_id,
        flags: fl,
        payload_len: plen,
        wire_len: HEADER_LEN + plen,
        reserved_msb_set: parsed_sid.flag,
        unknown_flags_set: has_unknown_flags,
        severity: if (has_unknown_flags) InspectionSeverity.Warning else InspectionSeverity.Valid,
        recommended_reason: REASON_NO_ERROR,
        message: "ok",
    };

    if (plen > (max_frame_size as usize)) {
        report.severity = InspectionSeverity.ConnectionError;
        report.recommended_reason = REASON_FRAME_SIZE_ERROR;
        report.message = "frame payload exceeds SETTINGS_MAX_FRAME_SIZE";
        return report;
    }

    if (wire.len < HEADER_LEN + plen) {
        report.severity = InspectionSeverity.ConnectionError;
        report.recommended_reason = REASON_FRAME_SIZE_ERROR;
        report.message = "incomplete frame payload";
        return report;
    }

    const payload = wire[HEADER_LEN..(HEADER_LEN + plen)];

    match (fkind) {
        Kind.Data => {
            if (parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "DATA frame MUST NOT have stream ID 0";
                return report;
            }
            if ((fl & DATA_FLAG_PADDED) != 0) {
                if (plen == 0 || (payload[0] as usize) >= plen) {
                    report.severity = InspectionSeverity.ConnectionError;
                    report.recommended_reason = REASON_PROTOCOL_ERROR;
                    report.message = "DATA frame pad length >= payload length";
                    return report;
                }
            }
        }
        Kind.Headers => {
            if (parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "HEADERS frame MUST NOT have stream ID 0";
                return report;
            }
            let min_len: usize = 0;
            if ((fl & HEADERS_FLAG_PADDED) != 0) {
                if (plen == 0) {
                    report.severity = InspectionSeverity.ConnectionError;
                    report.recommended_reason = REASON_PROTOCOL_ERROR;
                    report.message = "padded HEADERS frame has empty payload";
                    return report;
                }
                min_len += 1 + (payload[0] as usize);
            }
            if ((fl & HEADERS_FLAG_PRIORITY) != 0) {
                min_len += 5;
            }
            if (min_len > plen) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "HEADERS frame padding/priority exceeds payload length";
                return report;
            }
            if ((fl & HEADERS_FLAG_PRIORITY) != 0) {
                const dep_off: usize = if ((fl & HEADERS_FLAG_PADDED) != 0) 1 else 0;
                const dep_parsed = StreamId.parseAt(payload, dep_off);
                if (dep_parsed.stream_id.eq(parsed_sid.stream_id)) {
                    report.severity = InspectionSeverity.StreamError;
                    report.recommended_reason = REASON_PROTOCOL_ERROR;
                    report.message = "HEADERS frame cannot depend on itself";
                    return report;
                }
            }
        }
        Kind.Priority => {
            if (parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "PRIORITY frame MUST NOT have stream ID 0";
                return report;
            }
            if (plen != 5) {
                report.severity = InspectionSeverity.StreamError;
                report.recommended_reason = REASON_FRAME_SIZE_ERROR;
                report.message = "PRIORITY frame payload length MUST be 5";
                return report;
            }
            const dep_parsed = StreamId.parse(payload);
            if (dep_parsed.stream_id.eq(parsed_sid.stream_id)) {
                report.severity = InspectionSeverity.StreamError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "PRIORITY frame cannot depend on itself";
                return report;
            }
        }
        Kind.Reset => {
            if (parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "RST_STREAM frame MUST NOT have stream ID 0";
                return report;
            }
            if (plen != 4) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_FRAME_SIZE_ERROR;
                report.message = "RST_STREAM frame payload length MUST be 4";
                return report;
            }
        }
        Kind.Settings => {
            if (!parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "SETTINGS frame MUST have stream ID 0";
                return report;
            }
            if ((fl & SETTINGS_FLAG_ACK) != 0) {
                if (plen != 0) {
                    report.severity = InspectionSeverity.ConnectionError;
                    report.recommended_reason = REASON_FRAME_SIZE_ERROR;
                    report.message = "SETTINGS ACK frame MUST have empty payload";
                    return report;
                }
            } else {
                if ((plen % 6) != 0) {
                    report.severity = InspectionSeverity.ConnectionError;
                    report.recommended_reason = REASON_FRAME_SIZE_ERROR;
                    report.message = "SETTINGS payload length MUST be a multiple of 6";
                    return report;
                }
                let pos: usize = 0;
                while (pos < plen) {
                    const id = unpackOctets2(payload, pos);
                    const val = unpackOctets4(payload, pos + 2);
                    if (id == 2 && val > 1) {
                        report.severity = InspectionSeverity.ConnectionError;
                        report.recommended_reason = REASON_PROTOCOL_ERROR;
                        report.message = "SETTINGS_ENABLE_PUSH MUST be 0 or 1";
                        return report;
                    }
                    if (id == 4 && (val as usize) > MAX_INITIAL_WINDOW_SIZE) {
                        report.severity = InspectionSeverity.ConnectionError;
                        report.recommended_reason = REASON_PROTOCOL_ERROR;
                        report.message = "SETTINGS_INITIAL_WINDOW_SIZE exceeds 2^31-1";
                        return report;
                    }
                    if (id == 5 && (val < DEFAULT_MAX_FRAME_SIZE || val > MAX_MAX_FRAME_SIZE)) {
                        report.severity = InspectionSeverity.ConnectionError;
                        report.recommended_reason = REASON_PROTOCOL_ERROR;
                        report.message = "SETTINGS_MAX_FRAME_SIZE out of range";
                        return report;
                    }
                    if (id == 8 && val > 1) {
                        report.severity = InspectionSeverity.ConnectionError;
                        report.recommended_reason = REASON_PROTOCOL_ERROR;
                        report.message = "SETTINGS_ENABLE_CONNECT_PROTOCOL MUST be 0 or 1";
                        return report;
                    }
                    pos += 6;
                }
            }
        }
        Kind.PushPromise => {
            if (parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "PUSH_PROMISE frame MUST NOT have stream ID 0";
                return report;
            }
            let min_len: usize = 4;
            if ((fl & HEADERS_FLAG_PADDED) != 0) {
                if (plen == 0) {
                    report.severity = InspectionSeverity.ConnectionError;
                    report.recommended_reason = REASON_PROTOCOL_ERROR;
                    report.message = "padded PUSH_PROMISE frame has empty payload";
                    return report;
                }
                min_len += 1 + (payload[0] as usize);
            }
            if (min_len > plen) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_FRAME_SIZE_ERROR;
                report.message = "PUSH_PROMISE payload too short";
                return report;
            }
        }
        Kind.Ping => {
            if (!parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "PING frame MUST have stream ID 0";
                return report;
            }
            if (plen != PING_PAYLOAD_LEN) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_FRAME_SIZE_ERROR;
                report.message = "PING frame payload length MUST be 8";
                return report;
            }
        }
        Kind.GoAway => {
            if (!parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "GOAWAY frame MUST have stream ID 0";
                return report;
            }
            if (plen < 8) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_FRAME_SIZE_ERROR;
                report.message = "GOAWAY frame payload length MUST be >= 8";
                return report;
            }
        }
        Kind.WindowUpdate => {
            if (plen != 4) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_FRAME_SIZE_ERROR;
                report.message = "WINDOW_UPDATE frame payload length MUST be 4";
                return report;
            }
            const inc = unpackOctets4(payload, 0) & 0x7FFF_FFFF;
            if (inc == 0) {
                report.severity = if (parsed_sid.stream_id.isZero()) InspectionSeverity.ConnectionError else InspectionSeverity.StreamError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "WINDOW_UPDATE increment MUST NOT be 0";
                return report;
            }
        }
        Kind.Continuation => {
            if (parsed_sid.stream_id.isZero()) {
                report.severity = InspectionSeverity.ConnectionError;
                report.recommended_reason = REASON_PROTOCOL_ERROR;
                report.message = "CONTINUATION frame MUST NOT have stream ID 0";
                return report;
            }
        }
        Kind.Unknown => {
            report.severity = InspectionSeverity.Warning;
            report.message = "unknown extension frame type (RFC 9113 requires ignoring)";
        }
    }

    return report;
}

/// Summary record of a single wire frame captured in a [`FrameTranscript`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FrameTranscriptEntry {
    /// Frame type.
    pub frame_kind: Kind = Kind.Unknown;
    /// Associated stream identifier.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Flags byte.
    pub flags: u8 = 0;
    /// Payload length in bytes.
    pub payload_len: usize = 0;
}

/// Fixed-capacity wire transcript capturing up to 64 consecutive frames from a byte stream.
@[Copy, Clone, Debug]
pub struct FrameTranscript {
    /// Captured frame headers.
    pub entries: [64]FrameTranscriptEntry;
    /// Number of valid entries.
    pub count: usize = 0;
    /// Total wire bytes scanned.
    pub total_bytes: usize = 0;
    /// Number of frames that reported errors during inspection.
    pub error_count: usize = 0;

    /// Creates an empty `FrameTranscript`.
    pub static fn new(): FrameTranscript {
        const empty = FrameTranscriptEntry{
            frame_kind: Kind.Unknown,
            stream_id: StreamId.zero(),
            flags: 0,
            payload_len: 0,
        };
        const arr: [64]FrameTranscriptEntry = [empty; 64];
        return FrameTranscript{
            entries: arr,
            count: 0,
            total_bytes: 0,
            error_count: 0,
        };
    }

    /// Scans all complete HTTP/2 wire frames in `wire_stream` and records their summaries.
    pub fn scanStream(*_, wire_stream: []const u8, max_frame_size: u32): usize {
        let pos: usize = 0;
        while (pos + HEADER_LEN <= wire_stream.len) {
            const rep = inspectWireFrame(wire_stream[pos..wire_stream.len], max_frame_size);
            if (rep.wire_len == 0 || pos + rep.wire_len > wire_stream.len) {
                break;
            }
            match (rep.severity) {
                InspectionSeverity.StreamError => { _.error_count += 1; }
                InspectionSeverity.ConnectionError => { _.error_count += 1; }
                else => {}
            }
            if (_.count < 64) {
                _.entries[_.count] = FrameTranscriptEntry{
                    frame_kind: rep.frame_kind,
                    stream_id: rep.stream_id,
                    flags: rep.flags,
                    payload_len: rep.payload_len,
                };
                _.count += 1;
            }
            pos += rep.wire_len;
        }
        _.total_bytes += pos;
        return pos;
    }

    /// Counts how many captured frames match `target_kind`.
    pub fn countByKind(target_kind: Kind): usize {
        let matched: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            if (kindToByte(_.entries[i].frame_kind) == kindToByte(target_kind)) {
                matched += 1;
            }
            i += 1;
        }
        return matched;
    }
}

/// High-level sequential wire frame builder writing multiple HTTP/2 frames into a single buffer.
@[Copy, Clone, Debug]
pub struct FrameBatchBuilder {
    /// Output wire buffer (`32 KiB`).
    pub buf: [32768]u8;
    /// Current write cursor.
    pub len: usize = 0;
    /// Number of frames encoded into `buf`.
    pub frame_count: usize = 0;

    /// Creates a new empty `FrameBatchBuilder`.
    pub static fn new(): FrameBatchBuilder {
        const empty_buf: [32768]u8 = [0; 32768];
        return FrameBatchBuilder{
            buf: empty_buf,
            len: 0,
            frame_count: 0,
        };
    }

    /// Appends a `SETTINGS` frame.
    pub fn writeSettings(*_, frame: Settings): bool {
        const w = frame.encode(_.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Appends a `PING` or `PONG` frame.
    pub fn writePing(*_, frame: Ping): bool {
        const w = frame.encode(_.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Appends a `WINDOW_UPDATE` frame.
    pub fn writeWindowUpdate(*_, frame: WindowUpdate): bool {
        const w = frame.encode(_.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Appends a `RST_STREAM` frame.
    pub fn writeReset(*_, frame: Reset): bool {
        const w = frame.encode(_.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Appends a `GOAWAY` frame.
    pub fn writeGoAway(*_, frame: GoAway): bool {
        const w = frame.encode(_.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Appends a `DATA` frame.
    pub fn writeData(*_, frame: Data): bool {
        const w = frame.encodeChunk(_.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Appends a `HEADERS` frame encoded via `enc`.
    pub fn writeHeaders(*_, enc: *Encoder, frame: Headers, max_frame_size: usize): bool {
        const w = frame.encode(enc, max_frame_size, _.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Appends a `PRIORITY` frame.
    pub fn writePriority(*_, frame: Priority): bool {
        const w = frame.encode(_.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Appends a `PUSH_PROMISE` frame encoded via `enc`.
    pub fn writePushPromise(*_, enc: *Encoder, frame: PushPromise): bool {
        const w = frame.encode(enc, _.buf[0..32768], _.len);
        if (w == 0) { return false; }
        _.len += w;
        _.frame_count += 1;
        return true;
    }

    /// Returns a slice view of all encoded wire bytes.
    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }
}
