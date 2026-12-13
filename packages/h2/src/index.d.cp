// Type definitions for CP

export trait From {
    fn from(value: T): Self;
}

export trait IntoWireU32 {
    fn intoWireU32(): u32;
}

export trait Describe {
    fn description(): string;
}

export trait FrameEncode {
    fn encodedLen(): usize;
    fn encodeTo(dst: []u8, offset: usize): usize;
}

export fn unpackOctets4(buf: &[]u8, offset: usize): u32;
export fn unpackOctets4Usize(buf: &[]u8, offset: usize): usize;
export fn unpackOctets2(buf: &[]u8, offset: usize): u16;
export fn unpackOctets3(buf: &[]u8, offset: usize): u32;
export fn putBeU16(dst: []u8, offset: usize, val: u16): usize;
export fn putBeU24(dst: []u8, offset: usize, val: u32): usize;
export fn putBeU32(dst: []u8, offset: usize, val: u32): usize;
export class StreamIdOverflow {
    overflowed: bool,
}

export class ParsedStreamId {
    stream_id: StreamId,
    flag: bool,
}

export class NextStreamIdResult {
    stream_id: StreamId,
    ok: bool,
}

export class StreamId {
    raw: u32,
    fn zero(): StreamId;
    fn max(): StreamId;
    fn fromU32(src: u32): StreamId;
    fn tryFromU32(src: u32): StreamId?;
    fn parse(buf: &[]u8): ParsedStreamId;
    fn parseAt(buf: &[]u8, offset: usize): ParsedStreamId;
    fn asU32(): u32;
    fn isClientInitiated(): bool;
    fn isServerInitiated(): bool;
    fn isZero(): bool;
    fn nextId(): NextStreamIdResult;
    fn cmp(other: StreamId): i32;
    fn eq(other: StreamId): bool;
    fn eqU32(other: u32): bool;
    fn lt(other: StreamId): bool;
    fn le(other: StreamId): bool;
    fn gt(other: StreamId): bool;
    fn ge(other: StreamId): bool;
}

export class Reason {
    code: u32,
    fn fromU32(src: u32): Reason;
    fn asU32(): u32;
    fn isNoError(): bool;
    fn eq(other: Reason): bool;
    fn name(): string;
    fn description(): string;
}

export enum Kind {
    Data = 0,
    Headers = 1,
    Priority = 2,
    Reset = 3,
    Settings = 4,
    PushPromise = 5,
    Ping = 6,
    GoAway = 7,
    WindowUpdate = 8,
    Continuation = 9,
    Unknown = 255
}

export fn kindFromByte(byte: u8): Kind;
export fn kindToByte(k: Kind): u8;
export fn kindName(k: Kind): string;
export class Head {
    frame_kind: Kind,
    flag_bits: u8,
    stream_id: StreamId,
    fn new(frame_kind: Kind, flag_bits: u8, sid: StreamId): Head;
    fn parse(header: &[]u8): Head;
    fn parsePayloadLen(header: &[]u8): usize;
    fn streamId(): StreamId;
    fn kind(): Kind;
    fn flag(): u8;
    fn encodeLen(): usize;
    fn encode(payload_len: usize, dst: []u8, offset: usize): usize;
}

export enum FrameError {
    BadFrameSize,
    TooMuchPadding,
    InvalidSettingValue,
    InvalidWindowUpdateValue,
    InvalidPayloadLength,
    InvalidPayloadAckSettings,
    InvalidStreamId,
    MalformedMessage,
    HeaderListWayTooLarge,
    InvalidDependencyId,
    HpackError
}

export fn frameErrorReason(err: FrameError): Reason;
export class StripPaddingResult {
    data_start: usize,
    data_end: usize,
    pad_len: u8,
    ok: bool,
    err: FrameError,
}

export fn stripPadding(payload: &[]u8): StripPaddingResult;
export class DebugFlags {
    bits: u8,
    count: u8,
    fn new(bits: u8): DebugFlags;
    fn flagIf(_: auto, enabled: bool): bool;
    fn hasFlags(): bool;
}

export fn isUnstableEnabled(): bool;
export fn isStreamFeatureEnabled(): bool;
import { HEADER_LEN, FrameError, Head, Kind, Reason, StreamId, putBeU32, stripPadding, unpackOctets4 } from "./frame_core.cp";
export class DataFlags {
    bits: u8,
    fn empty(): DataFlags;
    fn load(raw: u8): DataFlags;
    fn isEmpty(): bool;
    fn isEndStream(): bool;
    fn setEndStream(_: auto);
    fn unsetEndStream(_: auto);
    fn isPadded(): bool;
    fn setPadded(_: auto);
    fn asU8(): u8;
}

export class Data {
    stream_id: StreamId,
    data_payload: &[]u8,
    flags: DataFlags,
    pad_len: u8?,
    fn new(sid: StreamId, body: &[]u8): Data;
    fn load(frame_head: Head, raw_payload: &[]u8): DataLoadResult;
    fn streamId(): StreamId;
    fn isEndStream(): bool;
    fn setEndStream(_: auto, val: bool);
    fn isPadded(): bool;
    fn setPadded(_: auto);
    fn payload(): &[]u8;
    fn flowControlledLen(): usize;
    fn head(): Head;
    fn encodedLen(): usize;
    fn encodeChunk(dst: []u8, offset: usize): usize;
}

export class DataLoadResult {
    frame: Data,
    ok: bool,
    err: FrameError,
}

export class StreamDependency {
    dep_id: StreamId,
    weight_val: u8,
    exclusive_flag: bool,
    fn new(dep_id: StreamId, weight_val: u8, exclusive_flag: bool): StreamDependency;
    fn load(src: &[]u8): StreamDependencyLoadResult;
    fn dependencyId(): StreamId;
    fn weight(): u8;
    fn isExclusive(): bool;
    fn encode(dst: []u8, offset: usize): usize;
}

export class StreamDependencyLoadResult {
    dep: StreamDependency,
    ok: bool,
    err: FrameError,
}

export class Priority {
    stream_id: StreamId,
    dependency: StreamDependency,
    fn new(sid: StreamId, dep: StreamDependency): Priority;
    fn load(frame_head: Head, payload: &[]u8): PriorityLoadResult;
    fn streamId(): StreamId;
    fn encode(dst: []u8, offset: usize): usize;
}

export class PriorityLoadResult {
    frame: Priority,
    ok: bool,
    err: FrameError,
}

export class Reset {
    stream_id: StreamId,
    error_code: Reason,
    fn new(sid: StreamId, err_code: Reason): Reset;
    fn load(frame_head: Head, payload: &[]u8): ResetLoadResult;
    fn streamId(): StreamId;
    fn reason(): Reason;
    fn encode(dst: []u8, offset: usize): usize;
}

export class ResetLoadResult {
    frame: Reset,
    ok: bool,
    err: FrameError,
}

export class Ping {
    ack_flag: bool,
    opaque_data: [8]u8,
    fn new(data: [8]u8): Ping;
    fn pong(data: [8]u8): Ping;
    fn shutdown(): Ping;
    fn user(): Ping;
    fn isAck(): bool;
    fn payload(): [8]u8;
    fn load(frame_head: Head, bytes: &[]u8): PingLoadResult;
    fn encode(dst: []u8, offset: usize): usize;
}

export class PingLoadResult {
    frame: Ping,
    ok: bool,
    err: FrameError,
}

export class GoAway {
    last_id: StreamId,
    error_code: Reason,
    debug_bytes: &[]u8,
    fn new(last_id: StreamId, err_code: Reason): GoAway;
    fn withDebugData(last_id: StreamId, err_code: Reason, debug_bytes: &[]u8): GoAway;
    fn lastStreamId(): StreamId;
    fn reason(): Reason;
    fn debugData(): &[]u8;
    fn load(frame_head: Head, payload: &[]u8): GoAwayLoadResult;
    fn encodedLen(): usize;
    fn encode(dst: []u8, offset: usize): usize;
}

export class GoAwayLoadResult {
    frame: GoAway,
    ok: bool,
    err: FrameError,
}

export class WindowUpdate {
    stream_id: StreamId,
    increment: u32,
    fn new(sid: StreamId, inc: u32): WindowUpdate;
    fn streamId(): StreamId;
    fn sizeIncrement(): u32;
    fn load(frame_head: Head, payload: &[]u8): WindowUpdateLoadResult;
    fn encode(dst: []u8, offset: usize): usize;
}

export class WindowUpdateLoadResult {
    frame: WindowUpdate,
    ok: bool,
    err: FrameError,
}

import { HEADER_LEN, FrameError, FrameSize, Head, Kind, StreamId, putBeU16, putBeU32, unpackOctets2, unpackOctets4 } from "./frame_core.cp";
export class SettingsFlags {
    bits: u8,
    fn empty(): SettingsFlags;
    fn load(raw: u8): SettingsFlags;
    fn ack(): SettingsFlags;
    fn isAck(): bool;
    fn asU8(): u8;
}

export enum SettingKind {
    HeaderTableSize = 1,
    EnablePush = 2,
    MaxConcurrentStreams = 3,
    InitialWindowSize = 4,
    MaxFrameSize = 5,
    MaxHeaderListSize = 6,
    EnableConnectProtocol = 8
}

export class Setting {
    param_kind: SettingKind,
    val: u32,
    fn fromId(id: u16, v: u32): Setting?;
    fn loadAt(raw: &[]u8, offset: usize): Setting?;
    fn wireId(): u16;
    fn encode(dst: []u8, offset: usize): usize;
}

export class Settings {
    flags: SettingsFlags,
    opt_header_table_size: u32?,
    opt_enable_push: u32?,
    opt_max_concurrent_streams: u32?,
    opt_initial_window_size: u32?,
    opt_max_frame_size: u32?,
    opt_max_header_list_size: u32?,
    opt_enable_connect_protocol: u32?,
    fn default(): Settings;
    fn ack(): Settings;
    fn isAck(): bool;
    fn initialWindowSize(): u32?;
    fn setInitialWindowSize(_: auto, size: u32?);
    fn maxConcurrentStreams(): u32?;
    fn setMaxConcurrentStreams(_: auto, max_val: u32?);
    fn maxFrameSize(): u32?;
    fn setMaxFrameSize(_: auto, size: u32?): bool;
    fn maxHeaderListSize(): u32?;
    fn setMaxHeaderListSize(_: auto, size: u32?);
    fn isPushEnabled(): bool?;
    fn setEnablePush(_: auto, enable: bool);
    fn isExtendedConnectProtocolEnabled(): bool?;
    fn setEnableConnectProtocol(_: auto, val: u32?);
    fn headerTableSize(): u32?;
    fn setHeaderTableSize(_: auto, size: u32?);
    fn settingCount(): usize;
    fn payloadLen(): usize;
    fn encodedLen(): usize;
    fn load(frame_head: Head, payload: &[]u8): SettingsLoadResult;
    fn encode(dst: []u8, offset: usize): usize;
}

export class SettingsLoadResult {
    frame: Settings,
    ok: bool,
    err: FrameError,
}

import { HEADER_LEN, FrameError, Head, Kind, StreamId, putBeU32, stripPadding, unpackOctets4 } from "./frame_core.cp";
import { StreamDependency } from "./frame_control.cp";
import { Protocol } from "./error.cp";
import { HPACK_ENTRY_OVERHEAD, Header, HeaderKind, HeaderMap, hpackEqBytes } from "./hpack_header.cp";
import { Decoder, DecoderError, decoderDecodeBlock } from "./hpack_decoder.cp";
import { Encoder, encoderEncodeBlock } from "./hpack_encoder.cp";
export fn parseU64(src: &[]u8): u64?;
export fn parseStatusCode(src: &[]u8): u16?;
export class Pseudo {
    method: string?,
    scheme: string?,
    authority: string?,
    path: string?,
    protocol: Protocol?,
    status: u16?,
    fn empty(): Pseudo;
    fn request(method: string, scheme: string?, authority: string?, path: string?, protocol: Protocol?): Pseudo;
    fn response(code: u16): Pseudo;
    fn isInformational(): bool;
    fn isHeadMethod(): bool;
    fn isConnectMethod(): bool;
    fn isEmpty(): bool;
    fn headerListSize(): usize;
}

export fn pseudoFieldSize(name: string, val: string): usize;
export enum HeaderListSizeCheck {
    Ok,
    TooLarge,
    WayTooLarge
}

export fn checkHeaderListSize(current_size: &mut usize, added: usize, max_size: usize): HeaderListSizeCheck;
export fn setPseudoField(pseudo: &mut Pseudo, kind: HeaderKind, val: string, is_regular_seen: bool): bool;
export class HeadersFlag {
    bits: u8,
    fn default(): HeadersFlag;
    fn empty(): HeadersFlag;
    fn load(raw: u8): HeadersFlag;
    fn isEndStream(): bool;
    fn setEndStream(_: auto);
    fn unsetEndStream(_: auto);
    fn isEndHeaders(): bool;
    fn setEndHeaders(_: auto);
    fn unsetEndHeaders(_: auto);
    fn isPadded(): bool;
    fn isPriority(): bool;
    fn setPriority(_: auto);
    fn asU8(): u8;
}

export class PushPromiseFlag {
    bits: u8,
    fn default(): PushPromiseFlag;
    fn load(raw: u8): PushPromiseFlag;
    fn isEndHeaders(): bool;
    fn setEndHeaders(_: auto);
    fn isPadded(): bool;
    fn asU8(): u8;
}

export class ContinuationFlag {
    bits: u8,
    fn load(raw: u8): ContinuationFlag;
    fn isEndHeaders(): bool;
    fn setEndHeaders(_: auto);
    fn asU8(): u8;
}

export class HeaderBlock {
    pseudo: Pseudo,
    fields: HeaderMap,
    is_over_size: bool,
    header_list_size: usize,
    fn empty(): HeaderBlock;
    fn load(src: &[]u8, max_header_list_size: usize, decoder: &mut Decoder): HeaderBlockLoadResult;
    fn encodeInto(enc: &mut Encoder, dst: []u8): usize;
}

export class HeaderBlockLoadResult {
    block: HeaderBlock,
    ok: bool,
    err: FrameError,
}

export class Headers {
    stream_id: StreamId,
    header_block: HeaderBlock,
    stream_dep: StreamDependency?,
    flags: HeadersFlag,
    fn new(sid: StreamId, pseudo: Pseudo, fields: HeaderMap): Headers;
    fn trailers(sid: StreamId, fields: HeaderMap): Headers;
    fn load(frame_head: Head, payload: &[]u8, max_header_list_size: usize, decoder: &mut Decoder): HeadersLoadResult;
    fn streamId(): StreamId;
    fn isEndStream(): bool;
    fn setEndStream(_: auto);
    fn isEndHeaders(): bool;
    fn setEndHeaders(_: auto);
    fn isOverSize(): bool;
    fn isInformational(): bool;
    fn encode(enc: &mut Encoder, max_frame_size: usize, dst: []u8, offset: usize): usize;
}

export class HeadersLoadResult {
    frame: Headers,
    ok: bool,
    err: FrameError,
}

export enum PushPromiseHeaderError {
    NotSafeAndCacheable,
    InvalidPromisedId
}

export class PushPromise {
    stream_id: StreamId,
    promised_id: StreamId,
    header_block: HeaderBlock,
    flags: PushPromiseFlag,
    fn new(sid: StreamId, promised: StreamId, pseudo: Pseudo, fields: HeaderMap): PushPromise;
    fn validateMethod(method: string): bool;
    fn load(frame_head: Head, payload: &[]u8, max_header_list_size: usize, decoder: &mut Decoder): PushPromiseLoadResult;
    fn streamId(): StreamId;
    fn promisedId(): StreamId;
    fn encode(enc: &mut Encoder, dst: []u8, offset: usize): usize;
}

export class PushPromiseLoadResult {
    frame: PushPromise,
    ok: bool,
    err: FrameError,
}

export class Continuation {
    stream_id: StreamId,
    fragment: &[]u8,
    flags: ContinuationFlag,
    fn new(sid: StreamId, frag: &[]u8, end_headers: bool): Continuation;
    fn isEndHeaders(): bool;
    fn streamId(): StreamId;
}

import { HEADER_LEN, FrameError, Head, Kind, Reason, REASON_FRAME_SIZE_ERROR, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, StreamId, kindFromByte, kindName, kindToByte, unpackOctets2, unpackOctets3, unpackOctets4 } from "./frame_core.cp";
import { DATA_FLAG_END_STREAM, DATA_FLAG_PADDED, Data, GoAway, PING_FLAG_ACK, PING_PAYLOAD_LEN, Ping, Priority, Reset, StreamDependency, WindowUpdate } from "./frame_control.cp";
import { DEFAULT_MAX_FRAME_SIZE, MAX_INITIAL_WINDOW_SIZE, MAX_MAX_FRAME_SIZE, SETTINGS_FLAG_ACK, Settings } from "./frame_settings.cp";
import { HEADERS_FLAG_END_HEADERS, HEADERS_FLAG_END_STREAM, HEADERS_FLAG_PADDED, HEADERS_FLAG_PRIORITY, Headers, PushPromise } from "./frame_headers.cp";
import { Encoder } from "./hpack_encoder.cp";
export enum InspectionSeverity {
    Valid,
    Warning,
    StreamError,
    ConnectionError
}

export class FrameInspectionReport {
    frame_kind: Kind,
    stream_id: StreamId,
    flags: u8,
    payload_len: usize,
    wire_len: usize,
    reserved_msb_set: bool,
    unknown_flags_set: bool,
    severity: InspectionSeverity,
    recommended_reason: Reason,
    message: string,
}

export fn definedFlagsMask(frame_kind: Kind): u8;
export fn inspectWireFrame(wire: &[]u8, max_frame_size: u32): FrameInspectionReport;
export class FrameTranscriptEntry {
    frame_kind: Kind,
    stream_id: StreamId,
    flags: u8,
    payload_len: usize,
}

export class FrameTranscript {
    entries: [64]FrameTranscriptEntry,
    count: usize,
    total_bytes: usize,
    error_count: usize,
    fn new(): FrameTranscript;
    fn scanStream(_: auto, wire_stream: &[]u8, max_frame_size: u32): usize;
    fn countByKind(target_kind: Kind): usize;
}

export class FrameBatchBuilder {
    buf: [32768]u8,
    len: usize,
    frame_count: usize,
    fn new(): FrameBatchBuilder;
    fn writeSettings(_: auto, frame: Settings): bool;
    fn writePing(_: auto, frame: Ping): bool;
    fn writeWindowUpdate(_: auto, frame: WindowUpdate): bool;
    fn writeReset(_: auto, frame: Reset): bool;
    fn writeGoAway(_: auto, frame: GoAway): bool;
    fn writeData(_: auto, frame: Data): bool;
    fn writeHeaders(_: auto, enc: &mut Encoder, frame: Headers, max_frame_size: usize): bool;
    fn writePriority(_: auto, frame: Priority): bool;
    fn writePushPromise(_: auto, enc: &mut Encoder, frame: PushPromise): bool;
    fn asBytes(): &[]u8;
}

import { Reason, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, StreamId } from "./frame_core.cp";
export class Protocol {
    value: string,
    fn fromStatic(val: string): Protocol;
    fn fromStr(val: string): Protocol;
    fn asStr(): string;
    fn isEmpty(): bool;
    fn eq(other: Protocol): bool;
}

export enum Initiator {
    User,
    Library,
    Remote
}

export enum UserError {
    InactiveStreamId,
    UnexpectedFrameType,
    PayloadTooBig,
    Rejected,
    ReleaseCapacityTooBig,
    OverflowedStreamId,
    MalformedHeaders,
    MissingUriSchemeAndAuthority,
    PollResetAfterSendResponse,
    SendPingWhilePending,
    SendSettingsWhilePending,
    PeerDisabledServerPush,
    InvalidInput
}

export fn userErrorDescription(err: UserError): string;
export enum IoErrorKind {
    None,
    ConnectionReset,
    ConnectionAborted,
    BrokenPipe,
    WouldBlock,
    UnexpectedEof,
    TimedOut,
    InvalidData,
    Other
}

export enum ProtoErrorKind {
    Reset,
    GoAway,
    Io
}

export class ProtoError {
    err_kind: ProtoErrorKind,
    stream_id: StreamId,
    err_reason: Reason,
    initiator: Initiator,
    debug_data: string,
    io_kind: IoErrorKind,
    fn goAway(debug: string, r: Reason, init: Initiator): ProtoError;
    fn reset(sid: StreamId, r: Reason, init: Initiator): ProtoError;
    fn libraryGoAway(r: Reason): ProtoError;
    fn libraryGoAwayData(r: Reason, debug: string): ProtoError;
    fn libraryReset(sid: StreamId, r: Reason): ProtoError;
    fn remoteGoAway(debug: string, r: Reason): ProtoError;
    fn remoteReset(sid: StreamId, r: Reason): ProtoError;
    fn userReset(sid: StreamId, r: Reason): ProtoError;
    fn fromIo(kind: IoErrorKind, msg: string): ProtoError;
    fn isGoAway(): bool;
    fn isReset(): bool;
    fn isIo(): bool;
    fn isLibrary(): bool;
    fn reason(): Reason?;
}

export enum SendErrorKind {
    Connection,
    User
}

export class SendError {
    err_kind: SendErrorKind,
    conn_err: ProtoError,
    user_err: UserError,
    fn connection(e: ProtoError): SendError;
    fn user(e: UserError): SendError;
    fn isConnection(): bool;
    fn isUser(): bool;
}

export enum H2ErrorKind {
    Reset,
    GoAway,
    Reason,
    User,
    Io
}

export class H2Error {
    err_kind: H2ErrorKind,
    stream_id: StreamId,
    err_reason: Reason,
    initiator: Initiator,
    debug_data: string,
    user_err: UserError,
    io_kind: IoErrorKind,
    fn fromProto(src: ProtoError): H2Error;
    fn fromReason(r: Reason): H2Error;
    fn fromUser(u: UserError): H2Error;
    fn fromSend(s: SendError): H2Error;
    fn fromIo(kind: IoErrorKind, msg: string): H2Error;
    fn reason(): Reason?;
    fn isIo(): bool;
    fn getIo(): IoErrorKind?;
    fn isGoAway(): bool;
    fn isReset(): bool;
    fn isRemote(): bool;
    fn isLibrary(): bool;
    fn message(): string;
}

export enum PollState {
    Ready,
    Pending
}

export class PollUnit {
    state: PollState,
    err: ProtoError?,
    fn pending(): PollUnit;
    fn readyOk(): PollUnit;
    fn readyErr(e: ProtoError): PollUnit;
    fn isReady(): bool;
    fn isPending(): bool;
}

export fn protoErrConn(reason: Reason, msg: string): ProtoError;
export fn protoErrStream(sid: StreamId, reason: Reason, msg: string): ProtoError;
export fn protoErrProtocol(msg: string): ProtoError;
export fn readyPoll(p: PollUnit): bool;
export fn huffmanEncodeCode(byte: u8): u32;
export fn huffmanEncodeLen(byte: u8): u8;
export fn huffmanDecodeLookup(table_idx: usize, byte_val: u8): u16;
export fn huffmanIsBranch(entry: u16): bool;
export fn huffmanBranchTable(entry: u16): usize;
export fn huffmanLeafBits(entry: u16): usize;
export fn huffmanLeafByte(entry: u16): u8;
import { DECODE_TABLE, ENCODE_CODES, ENCODE_CODE_LENGTHS, HUFFMAN_BRANCH_FLAG, HUFFMAN_TABLE_INDEX_MASK, HUFFMAN_TABLE_WIDTH } from "./hpack_huffman_table.cp";
export enum HuffmanDecodeError {
    None,
    InvalidHuffmanCode,
    InvalidPadding,
    OutputBufferTooSmall
}

export class HuffmanDecodeResult {
    written: usize,
    ok: bool,
    err: HuffmanDecodeError,
}

export class HuffmanEncodeResult {
    written: usize,
    ok: bool,
}

export fn huffmanEncodedLen(src: &[]u8): usize;
export fn huffmanMaxDecodedLen(encoded_len: usize): usize;
export fn huffmanEncode(src: &[]u8, dst: []u8): HuffmanEncodeResult;
export class HuffmanBitReader {
    acc: u64,
    bits: usize,
    pos: usize,
    fn new(): HuffmanBitReader;
    fn refill(_: auto, src: &[]u8);
    fn consume(_: auto, n: usize);
    fn peekByte(): u8;
    fn isRemainingAllOnes(): bool;
}

export fn decodeCodeSlow(reader: &mut HuffmanBitReader, dst: []u8, out_pos: usize): HuffmanDecodeResult;
export fn huffmanDecode(src: &[]u8, dst: []u8): HuffmanDecodeResult;
export fn huffmanValidate(src: &[]u8): bool;
export trait HuffmanCodec {
    fn encodedSize(src: &[]u8): usize;
    fn encodeBytes(src: &[]u8, dst: []u8): HuffmanEncodeResult;
    fn decodeBytes(src: &[]u8, dst: []u8): HuffmanDecodeResult;
}

export class StaticHuffmanCodec {
    rfc7541: bool,
}

import { Protocol } from "./error.cp";
export fn hpackEqBytes(a: &[]u8, b: &[]u8): bool;
export fn hpackEqAsciiIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn fnv1aHashBytes(data: &[]u8): u64;
export fn fnv1aHashHeaderPair(name: &[]u8, value: &[]u8): u64;
export fn isValidHeaderName(name: &[]u8): bool;
export fn isValidHeaderValue(value: &[]u8): bool;
export class BytesStr {
    inner: string,
    fn fromStatic(val: string): BytesStr;
    fn fromStr(val: string): BytesStr;
    fn asStr(): string;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eq(other: BytesStr): bool;
}

export class StaticEntry {
    name: string,
    value: string,
    valid: bool,
}

export class IntDecodeResult {
    value: u64,
    consumed: usize,
    valid: bool,
}

export fn makeStaticEntry(n: string, v: string): StaticEntry;
export fn staticTableGet(index: usize): StaticEntry;
export fn staticTableFind(name: string, value: string): usize;
export fn staticTableFindName(name: string): usize;
export fn encodePrefixedInt(val: u64, prefix_bits: u8, first_byte_mask: u8, out: []u8): usize;
export fn decodePrefixedInt(data: &[]u8, prefix_bits: u8): IntDecodeResult;
export fn encodeIndexedHeader(index: usize, out: []u8): usize;
export enum HeaderKind {
    Field,
    Authority,
    Scheme,
    Method,
    Path,
    Status,
    Protocol
}

export class Header {
    header_kind: HeaderKind,
    field_name: string,
    field_value: string,
    sensitive: bool,
    fn field(n: string, v: string): Header;
    fn sensitiveField(n: string, v: string): Header;
    fn authority(val: string): Header;
    fn scheme(val: string): Header;
    fn method(val: string): Header;
    fn path(val: string): Header;
    fn status(val: string): Header;
    fn protocol(p: Protocol): Header;
    fn fromNameValue(n: string, v: string): Header;
    fn len(): usize;
    fn name(): string;
    fn value(): string;
    fn isPseudo(): bool;
    fn isSensitive(): bool;
    fn eq(other: Header): bool;
    fn hashValue(): u64;
    fn hashName(): u64;
}

export class Name {
    name_kind: HeaderKind,
    text: string,
    fn fromStr(s: string): Name;
    fn intoHeader(val: string): Header;
    fn asStr(): string;
}

export class HeaderMap {
    entries: [128]Header,
    count: usize,
    fn new(): HeaderMap;
    fn len(): usize;
    fn isEmpty(): bool;
    fn append(_: auto, name: string, value: string): bool;
    fn appendHeader(_: auto, h: Header): bool;
    fn get(name: string): string?;
    fn containsKey(name: string): bool;
    fn at(index: usize): Header?;
    fn totalHeaderListSize(): usize;
    fn clear(_: auto);
}

import { HPACK_DYNAMIC_TABLE_OFFSET, HPACK_ENTRY_OVERHEAD, Header, HeaderKind, fnv1aHashBytes, fnv1aHashHeaderPair, hpackEqBytes, staticTableFind, staticTableFindName } from "./hpack_header.cp";
export class HashValue {
    raw: u64,
    fn hashHeader(h: Header): HashValue;
    fn hashName(name: string): HashValue;
    fn desiredPos(mask: usize): usize;
}

export class TablePos {
    slot_seq: usize,
    hash_val: HashValue,
    occupied: bool,
}

export class TableSlot {
    hash_val: HashValue,
    header: Header,
    next_seq: usize?,
    occupied: bool,
}

export enum TableIndexKind {
    Indexed,
    Name,
    Inserted,
    InsertedValue,
    NotIndexed
}

export class TableIndex {
    kind: TableIndexKind,
    hpack_index: usize,
    slot_index: usize,
    header: Header,
}

export fn probeLoopNext(probe: usize, table_len: usize): usize;
export fn probeDistance(mask: usize, hash: HashValue, current_pos: usize): usize;
export class Table {
    mask: usize,
    indices: [512]TablePos,
    slots: [256]TableSlot,
    inserted: usize,
    live_count: usize,
    cur_size: usize,
    max_size: usize,
    fn new(max_table_size: usize): Table;
    fn size(): usize;
    fn maxSize(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn getDynamic(dyn_idx: usize): Header?;
    fn getByHpackIndex(hpack_idx: usize): Header?;
    fn seqToHpackIndex(seq: usize): usize;
    fn setMaxSize(_: auto, new_max: usize);
    fn evictToFit(_: auto, needed: usize);
    fn clear(_: auto);
    fn insertBucket(_: auto, seq: usize, h: HashValue);
    fn removeBucket(_: auto, seq: usize, h: HashValue);
    fn insert(_: auto, header: Header): bool;
    fn findExact(header: Header): usize;
    fn findName(name: string): usize;
    fn index(_: auto, header: Header, allow_insert: bool): TableIndex;
}

import { HPACK_DYNAMIC_TABLE_OFFSET, HPACK_STATIC_TABLE_LEN, Header, HeaderKind, HeaderMap, decodePrefixedInt, isValidHeaderName, isValidHeaderValue, staticTableGet } from "./hpack_header.cp";
import { huffmanDecode } from "./hpack_huffman.cp";
import { HashValue, Table, TablePos, TableSlot } from "./hpack_table.cp";
export enum NeedMore {
    UnexpectedEndOfStream,
    IntegerUnderflow,
    StringUnderflow
}

export enum DecoderError {
    None,
    NeedMoreUnexpectedEof,
    NeedMoreIntegerUnderflow,
    NeedMoreStringUnderflow,
    InvalidRepresentation,
    IntegerOverflow,
    InvalidTableIndex,
    InvalidMaxDynamicSize,
    InvalidHuffmanCode,
    InvalidUtf8,
    InvalidStatusCode,
    InvalidPseudoheader,
    InvalidHeaderName,
    InvalidHeaderValue,
    TooManyTableSizeUpdates,
    StringBufferOverflow
}

export enum Representation {
    Indexed,
    LiteralWithIndexing,
    SizeUpdate,
    LiteralNeverIndexed,
    LiteralWithoutIndexing
}

export fn loadRepresentation(byte: u8): Representation;
export class DecodedString {
    text: string,
    consumed: usize,
    ok: bool,
    err: DecoderError,
}

export class DecodeBlockResult {
    decoded_count: usize,
    consumed: usize,
    ok: bool,
    err: DecoderError,
}

export class Decoder {
    table: Table,
    max_size_allowed: usize,
    last_max_update: usize?,
    arena: [16384]u8,
    arena_pos: usize,
}

export fn decoderNew(size: usize): Decoder;
export fn decoderDefault(): Decoder;
export fn decoderQueueSizeUpdate(decoder: &mut Decoder, size: usize);
export fn decoderSetMaxAllowedTableSize(decoder: &mut Decoder, size: usize);
export fn decoderGetIndexed(decoder: &mut Decoder, idx: usize): Header?;
export fn decoderDecodeString(decoder: &mut Decoder, src: &[]u8, offset: usize): DecodedString;
export fn decoderDecodeBlock(decoder: &mut Decoder, src: &[]u8, out_headers: &mut HeaderMap): DecodeBlockResult;
import { Header, HeaderKind, HeaderMap, encodeIndexedHeader, encodePrefixedInt } from "./hpack_header.cp";
import { huffmanEncode, huffmanEncodedLen } from "./hpack_huffman.cp";
import { Table, TableIndexKind } from "./hpack_table.cp";
export enum SizeUpdateState {
    None,
    One,
    Two
}

export class PendingSizeUpdate {
    state: SizeUpdateState,
    first_size: usize,
    second_size: usize,
    fn none(): PendingSizeUpdate;
    fn update(_: auto, new_size: usize);
    fn clear(_: auto);
}

export class EncodeBlockResult {
    written: usize,
    ok: bool,
}

export class Encoder {
    table: Table,
    size_update: PendingSizeUpdate,
    use_huffman: bool,
}

export fn encoderNew(max_size: usize): Encoder;
export fn encoderDefault(): Encoder;
export fn encoderUpdateMaxSize(enc: &mut Encoder, new_size: usize);
export fn encodeHpackString(val: &[]u8, use_huffman: bool, dst: []u8, offset: usize): usize;
export fn encoderFlushSizeUpdates(enc: &mut Encoder, dst: []u8, offset: usize): usize;
export fn encoderEncodeHeader(enc: &mut Encoder, h: Header, dst: []u8, offset: usize): usize;
export fn encoderEncodeBlock(enc: &mut Encoder, headers: HeaderMap, dst: []u8): EncodeBlockResult;
import { Header, HeaderMap, hpackEqBytes } from "./hpack_header.cp";
import { Decoder, DecoderError, decoderDecodeBlock, decoderNew, decoderQueueSizeUpdate } from "./hpack_decoder.cp";
import { Encoder, encoderEncodeBlock, encoderNew, encoderUpdateMaxSize } from "./hpack_encoder.cp";
export class FixtureCase {
    name: string,
    header_table_size: usize?,
    wire: &[]u8,
    expected_count: usize,
}

export class FixtureRunResult {
    total_cases: usize,
    passed_cases: usize,
    last_err: DecoderError,
    ok: bool,
}

export fn runFixtureMod(suite_name: string, cases: &[]FixtureCase): FixtureRunResult;
export class FuzzRng {
    state: u64,
    fn seeded(seed: u64): FuzzRng;
    fn nextU64(_: auto): u64;
    fn nextRange(_: auto, bound: usize): usize;
}

export fn fuzzHpackDecode(data: &[]u8): bool;
export fn fuzzRoundTrip(headers: HeaderMap, table_size: usize): bool;
export fn decodeHexWire(hex: &[]u8, dst: []u8): usize;
export fn hexNibble(ch: u8): u8;
import { DECODE_TABLE, ENCODE_CODES, ENCODE_CODE_LENGTHS, HUFFMAN_BRANCH_FLAG } from "./hpack_huffman_table.cp";
import { HUFFMAN_FAST_BITS, HUFFMAN_MAX_CODE_BITS, HUFFMAN_MIN_CODE_BITS, HuffmanBitReader, HuffmanDecodeError, HuffmanDecodeResult, decodeCodeSlow, huffmanEncode } from "./hpack_huffman.cp";
import { Header, HeaderMap, hpackEqBytes } from "./hpack_header.cp";
import { Decoder, decoderDecodeBlock, decoderNew } from "./hpack_decoder.cp";
import { Encoder, encoderEncodeHeader, encoderFlushSizeUpdates, encoderNew } from "./hpack_encoder.cp";
import { decodeHexWire } from "./hpack_fixtures.cp";
export class FastHuffmanDecoder {
    table: [4096]u32,
    initialized: bool,
    fn build(): FastHuffmanDecoder;
    fn decode(src: &[]u8, dst: []u8): HuffmanDecodeResult;
}

export enum StreamEncodePhase {
    SizeUpdates,
    Headers,
    Done
}

export class StreamingHpackEncoder {
    phase: StreamEncodePhase,
    next_header_idx: usize,
    total_bytes_written: usize,
    fn begin(): StreamingHpackEncoder;
    fn isDone(): bool;
    fn encodeChunk(_: auto, enc: &mut Encoder, headers: HeaderMap, dst: []u8): usize;
}

export fn verifyRfc7541RequestVectors(): usize;
export fn verifyRfc7541ResponseVectors(): usize;
import { HEADER_LEN, FrameError, FrameSize, Head, Kind, Reason, REASON_COMPRESSION_ERROR, REASON_FRAME_SIZE_ERROR, REASON_PROTOCOL_ERROR, StreamId, frameErrorReason } from "./frame_core.cp";
import { Data, DataFlags, GoAway, Ping, Priority, Reset, StreamDependency, WindowUpdate } from "./frame_control.cp";
import { DEFAULT_MAX_FRAME_SIZE, DEFAULT_SETTINGS_HEADER_TABLE_SIZE, MAX_MAX_FRAME_SIZE, Settings } from "./frame_settings.cp";
import { ContinuationFlag, DEFAULT_MAX_HEADER_LIST_SIZE, Headers, HeadersFlag, Pseudo, PushPromise, PushPromiseFlag } from "./frame_headers.cp";
import { ProtoError, protoErrConn, protoErrStream } from "./error.cp";
import { HeaderMap } from "./hpack_header.cp";
import { Decoder, decoderDefault, decoderQueueSizeUpdate, decoderSetMaxAllowedTableSize } from "./hpack_decoder.cp";
export enum ContinuableKind {
    None,
    Headers,
    PushPromise
}

export class PartialHeaderBlock {
    kind: ContinuableKind,
    head: Head,
    continuations_count: usize,
    buf: [32768]u8,
    buf_len: usize,
    fn idle(): PartialHeaderBlock;
    fn isActive(): bool;
    fn reset(_: auto);
    fn appendBytes(_: auto, src: &[]u8): bool;
}

export enum DecodedFrameKind {
    None,
    Data,
    Headers,
    Priority,
    Reset,
    Settings,
    PushPromise,
    Ping,
    GoAway,
    WindowUpdate,
    Ignored
}

export class DecodedFrame {
    kind: DecodedFrameKind,
    consumed: usize,
    data_frame: Data,
    headers_frame: Headers,
    priority_frame: Priority,
    reset_frame: Reset,
    settings_frame: Settings,
    push_promise_frame: PushPromise,
    ping_frame: Ping,
    go_away_frame: GoAway,
    window_update_frame: WindowUpdate,
    err: ProtoError?,
}

export fn emptyDecodedFrame(kind: DecodedFrameKind, consumed: usize, err: ProtoError?): DecodedFrame;
export fn mapFrameError(frame_head: Head, err: FrameError): ProtoError;
export fn decodeHeaderBlock(is_push_promise: bool, frame_head: Head, payload: &[]u8, max_header_list_size: usize, decoder: &mut Decoder, consumed: usize): DecodedFrame;
export class FramedRead {
    hpack: Decoder,
    max_frame_size: u32,
    max_header_list_size: usize,
    max_continuations: usize,
    partial: PartialHeaderBlock,
}

export fn framedReadNew(): FramedRead;
export fn framedReadSetMaxFrameSize(fr: &mut FramedRead, size: u32): bool;
export fn framedReadSetMaxHeaderListSize(fr: &mut FramedRead, size: usize);
export fn framedReadSetMaxContinuations(fr: &mut FramedRead, max_cont: usize);
export fn framedReadQueueHeaderTableSize(fr: &mut FramedRead, size: usize);
export fn framedReadApplyHeaderTableSize(fr: &mut FramedRead, size: usize);
export fn framedReadDecode(fr: &mut FramedRead, buf: &[]u8): DecodedFrame;
import { HEADER_LEN, FrameSize, Reason, StreamId } from "./frame_core.cp";
import { Data, GoAway, Ping, Priority, Reset, WindowUpdate } from "./frame_control.cp";
import { DEFAULT_MAX_FRAME_SIZE, MAX_MAX_FRAME_SIZE, Settings } from "./frame_settings.cp";
import { Headers, PushPromise } from "./frame_headers.cp";
import { ProtoError, SendError, UserError } from "./error.cp";
import { Encoder, encoderDefault, encoderUpdateMaxSize } from "./hpack_encoder.cp";
import { DecodedFrame, FramedRead, framedReadDecode, framedReadNew } from "./codec_framed_read.cp";
export fn limitedWriteBuf(available: usize, max_write_size: usize): usize;
export class FramedWrite {
    hpack: Encoder,
    max_frame_size: u32,
    buf: [65536]u8,
    read_pos: usize,
    write_pos: usize,
    last_data_len: usize,
    frames_buffered: u64,
}

export fn framedWriteNew(): FramedWrite;
export fn framedWriteBufferedLen(fw: &mut FramedWrite): usize;
export fn framedWriteHasCapacity(fw: &mut FramedWrite): bool;
export fn framedWriteCompact(fw: &mut FramedWrite);
export fn framedWriteSetMaxFrameSize(fw: &mut FramedWrite, size: u32): bool;
export fn framedWriteUpdateHeaderTableSize(fw: &mut FramedWrite, size: usize);
export fn framedWriteRawBytes(fw: &mut FramedWrite, data: &[]u8): bool;
export fn framedWriteBufferData(fw: &mut FramedWrite, frame: Data): SendError?;
export fn framedWriteBufferHeaders(fw: &mut FramedWrite, frame: Headers): SendError?;
export fn framedWriteBufferPushPromise(fw: &mut FramedWrite, frame: PushPromise): SendError?;
export fn framedWriteBufferSettings(fw: &mut FramedWrite, frame: Settings): SendError?;
export fn framedWriteBufferPing(fw: &mut FramedWrite, frame: Ping): SendError?;
export fn framedWriteBufferGoAway(fw: &mut FramedWrite, frame: GoAway): SendError?;
export fn framedWriteBufferWindowUpdate(fw: &mut FramedWrite, frame: WindowUpdate): SendError?;
export fn framedWriteBufferReset(fw: &mut FramedWrite, frame: Reset): SendError?;
export fn framedWriteBufferPriority(fw: &mut FramedWrite, frame: Priority): SendError?;
export fn framedWriteFlushInto(fw: &mut FramedWrite, dst: []u8): usize;
export class Codec {
    reader: FramedRead,
    writer: FramedWrite,
    closed: bool,
}

export fn codecNew(): Codec;
export fn codecReadFrame(codec: &mut Codec, src: &[]u8): DecodedFrame;
export fn codecFlushInto(codec: &mut Codec, dst: []u8): usize;
export fn codecPendingWriteLen(codec: &mut Codec): usize;
import { Reason, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, StreamId } from "./frame_core.cp";
import { GoAway, Ping, PING_SHUTDOWN_PAYLOAD, PING_USER_PAYLOAD } from "./frame_control.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE, DEFAULT_MAX_FRAME_SIZE, DEFAULT_SETTINGS_HEADER_TABLE_SIZE, MAX_INITIAL_WINDOW_SIZE, Settings } from "./frame_settings.cp";
import { PollState, ProtoError, SendError, UserError, protoErrConn } from "./error.cp";
import { Codec, framedWriteBufferGoAway, framedWriteBufferPing, framedWriteBufferSettings, framedWriteSetMaxFrameSize, framedWriteUpdateHeaderTableSize } from "./codec_framed_write.cp";
import { framedReadApplyHeaderTableSize, framedReadQueueHeaderTableSize, framedReadSetMaxFrameSize, framedReadSetMaxHeaderListSize } from "./codec_framed_read.cp";
export enum PeerKind {
    Client,
    Server
}

export trait Peer {
    fn peerKind(): PeerKind;
    fn canInitiatePush(): bool;
}

export class ClientPeer {
    is_client: bool,
}

export class ServerPeer {
    is_server: bool,
}

export class Config {
    next_stream_id: StreamId,
    initial_max_send_streams: usize,
    reset_stream_max: usize,
    reset_stream_duration_ms: u64,
    remote_reset_stream_max: usize,
    max_pending_accept_reset_streams: usize,
    settings: Settings,
    initial_conn_window_size: u32,
    max_send_buffer_size: usize,
    adaptive_window: bool,
    fn defaultClient(): Config;
    fn defaultServer(): Config;
}

export enum GoAwayPhase {
    Open,
    Queued,
    GoingAway,
    Closed
}

export enum CloseReason {
    Graceful,
    Abrupt
}

export class ProtoGoAway {
    phase: GoAwayPhase,
    frame: GoAway,
    should_close_now: bool,
    last_processed_id: StreamId,
    fn new(): ProtoGoAway;
    fn goAway(_: auto, f: GoAway);
    fn goAwayNow(_: auto, f: GoAway);
    fn isQueued(): bool;
    fn isGoingAway(): bool;
    fn shouldCloseNow(): bool;
    fn pollGoAway(_: auto, codec: &mut Codec): GoAway?;
}

export enum ReceivedPing {
    MustAck,
    UserPong,
    ShutdownPong,
    UnknownPong
}

export enum UserPingState {
    Idle,
    PendingSend,
    AwaitingPong,
    PongReceived,
    Closed
}

export class PingPong {
    pending_pong: [8]u8,
    has_pending_pong: bool,
    user_payload: [8]u8,
    user_state: UserPingState,
    shutdown_ping_pending: bool,
    shutdown_ping_queued: bool,
    fn new(): PingPong;
    fn sendUserPing(_: auto, payload: [8]u8): UserError?;
    fn pingShutdown(_: auto);
    fn recvPing(_: auto, frame: Ping): ReceivedPing;
    fn pollUserPong(_: auto): [8]u8?;
    fn sendPending(_: auto, codec: &mut Codec): bool;
}

export fn eq8(a: [8]u8, b: [8]u8): bool;
export enum LocalSettingsState {
    Synced,
    ToSend,
    WaitingAck
}

export class ProtoSettings {
    local: Settings,
    local_state: LocalSettingsState,
    remote: Settings?,
    need_send_ack: bool,
    remote_received_initial: bool,
    fn new(local_settings: Settings): ProtoSettings;
    fn sendSettings(_: auto, next: Settings): UserError?;
    fn recvSettings(_: auto, frame: Settings, codec: &mut Codec): ProtoError?;
    fn sendPendingAck(_: auto, codec: &mut Codec): bool;
    fn takeRemote(_: auto): Settings?;
}

import { Reason, REASON_CANCEL, REASON_FLOW_CONTROL_ERROR, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, REASON_STREAM_CLOSED, StreamId } from "./frame_core.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE } from "./frame_settings.cp";
import { Initiator, ProtoError, protoErrConn, protoErrStream } from "./error.cp";
import { MAX_WINDOW_SIZE, PeerKind, WindowSize } from "./proto_control.cp";
export class FlowControl {
    window_size: i64,
    avail_bytes: WindowSize,
    fn new(initial_size: WindowSize): FlowControl;
    fn windowSize(): i64;
    fn available(): WindowSize;
    fn isUnavailable(): bool;
    fn claimCapacity(_: auto, sz: WindowSize): ProtoError?;
    fn sendData(_: auto, sz: WindowSize): ProtoError?;
    fn recvData(_: auto, sz: WindowSize): ProtoError?;
    fn incWindow(_: auto, inc: WindowSize): ProtoError?;
    fn decWindow(_: auto, dec_amount: WindowSize): ProtoError?;
    fn assignCapacity(_: auto, sz: WindowSize): ProtoError?;
    fn unclaimedCapacity(): WindowSize;
}

export enum PeerState {
    AwaitingHeaders,
    Streaming
}

export enum InnerState {
    Idle,
    ReservedLocal,
    ReservedRemote,
    Open,
    HalfClosedLocal,
    HalfClosedRemote,
    Closed
}

export enum CloseCause {
    EndStream,
    Reset,
    ConnectionError,
    Scheduled
}

export class StreamState {
    inner: InnerState,
    local_peer: PeerState,
    remote_peer: PeerState,
    close_cause: CloseCause,
    close_reason: Reason,
    close_initiator: Initiator,
    fn idle(): StreamState;
    fn isIdle(): bool;
    fn isClosed(): bool;
    fn isSendClosed(): bool;
    fn isRecvClosed(): bool;
    fn isSendStreaming(): bool;
    fn isRecvStreaming(): bool;
    fn sendOpen(_: auto, is_end_stream: bool, is_informational: bool): ProtoError?;
    fn recvOpen(_: auto, sid: StreamId, is_end_stream: bool, is_informational: bool): ProtoError?;
    fn recvClose(_: auto);
    fn sendClose(_: auto);
    fn reserveLocal(_: auto): ProtoError?;
    fn reserveRemote(_: auto): ProtoError?;
    fn setReset(_: auto, reason: Reason, init: Initiator);
    fn setScheduledReset(_: auto, reason: Reason);
    fn isReset(): bool;
}

export enum BufferedEventKind {
    Empty,
    Data,
    Headers,
    Trailers,
    Reset
}

export class BufferedEvent {
    kind: BufferedEventKind,
    data: &[]u8,
    end_stream: bool,
    reason: Reason,
}

export class StreamBuffer {
    items: [32]BufferedEvent,
    head: usize,
    count: usize,
    queued_bytes: usize,
    fn new(): StreamBuffer;
    fn isEmpty(): bool;
    fn len(): usize;
    fn pushBack(_: auto, ev: BufferedEvent): bool;
    fn popFront(_: auto): BufferedEvent?;
    fn clear(_: auto);
}

export class Counts {
    peer: PeerKind,
    max_recv_streams: usize,
    num_recv_streams: usize,
    max_send_streams: usize,
    num_send_streams: usize,
    num_pending_open: usize,
    num_local_reset_streams: usize,
    max_local_reset_streams: usize,
    num_pending_accept_reset_streams: usize,
    max_pending_accept_reset_streams: usize,
    num_remote_reset_streams: usize,
    max_remote_reset_streams: usize,
    fn new(peer_kind: PeerKind, max_send: usize, max_recv: usize): Counts;
    fn canIncNumSendStreams(): bool;
    fn incNumSendStreams(_: auto);
    fn decNumSendStreams(_: auto);
    fn canIncNumRecvStreams(): bool;
    fn incNumRecvStreams(_: auto);
    fn decNumRecvStreams(_: auto);
    fn applyRemoteMaxConcurrentStreams(_: auto, max_val: usize);
    fn applyLocalMaxConcurrentStreams(_: auto, max_val: usize);
    fn hasStreams(): bool;
    fn hasTooManyLocalResets(): bool;
    fn recordRemoteReset(_: auto): bool;
}

import { Reason, REASON_NO_ERROR, StreamId } from "./frame_core.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE } from "./frame_settings.cp";
import { Headers, Pseudo } from "./frame_headers.cp";
import { HeaderMap } from "./hpack_header.cp";
import { WindowSize } from "./proto_control.cp";
import { BufferedEvent, FlowControl, StreamBuffer, StreamState } from "./proto_streams_core.cp";
export enum ContentLengthKind {
    Omitted,
    Head,
    Remaining
}

export class ContentLength {
    kind: ContentLengthKind,
    remaining: u64,
    fn omitted(): ContentLength;
    fn head(): ContentLength;
    fn withLen(len: u64): ContentLength;
    fn consume(_: auto, bytes: u64): bool;
    fn isComplete(): bool;
}

export class StreamKey {
    index: usize,
    valid: bool,
    fn none(): StreamKey;
    fn at(idx: usize): StreamKey;
}

export class Stream {
    id: StreamId,
    occupied: bool,
    state: StreamState,
    is_counted: bool,
    ref_count: usize,
    send_flow: FlowControl,
    requested_send_capacity: WindowSize,
    buffered_send_data: usize,
    is_pending_send: bool,
    is_pending_send_capacity: bool,
    is_pending_open: bool,
    pending_send: StreamBuffer,
    pending_send_headers: Headers?,
    pending_send_trailers: Headers?,
    recv_flow: FlowControl,
    in_flight_recv_data: WindowSize,
    is_pending_accept: bool,
    is_pending_reset_expiration: bool,
    pending_recv: StreamBuffer,
    recv_headers: Headers?,
    recv_trailers: Headers?,
    content_length: ContentLength,
    is_pushed: bool,
    pushed_parent_id: StreamId,
    fn new(sid: StreamId, init_send_win: WindowSize, init_recv_win: WindowSize): Stream;
    fn empty(): Stream;
    fn refInc(_: auto);
    fn refDec(_: auto);
    fn isReleased(): bool;
    fn sendCapacity(): WindowSize;
    fn recvCapacity(): WindowSize;
}

export class StreamQueue {
    keys: [128]StreamKey,
    head: usize,
    count: usize,
    fn new(): StreamQueue;
    fn isEmpty(): bool;
    fn len(): usize;
    fn push(_: auto, key: StreamKey): bool;
    fn pop(_: auto): StreamKey?;
    fn clear(_: auto);
}

export class Store {
    slab: [128]Stream,
    active_count: usize,
    fn new(): Store;
    fn findKey(sid: StreamId): StreamKey?;
    fn insert(_: auto, sid: StreamId, init_send_win: WindowSize, init_recv_win: WindowSize): StreamKey?;
    fn remove(_: auto, key: StreamKey);
    fn numActiveStreams(): usize;
    fn isEmpty(): bool;
    fn purgeReleased(_: auto): usize;
}

import { Reason, REASON_CANCEL, REASON_FLOW_CONTROL_ERROR, StreamId } from "./frame_core.cp";
import { Data, Reset } from "./frame_control.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE, DEFAULT_MAX_FRAME_SIZE, Settings } from "./frame_settings.cp";
import { Headers, PushPromise } from "./frame_headers.cp";
import { Initiator, PollState, ProtoError, SendError, UserError, protoErrConn } from "./error.cp";
import { Codec, framedWriteBufferData, framedWriteBufferHeaders, framedWriteBufferPushPromise, framedWriteBufferReset, framedWriteHasCapacity } from "./codec_framed_write.cp";
import { Config, MAX_WINDOW_SIZE, WindowSize } from "./proto_control.cp";
import { BufferedEvent, BufferedEventKind, Counts, FlowControl } from "./proto_streams_core.cp";
import { STREAM_STORE_CAP, Store, Stream, StreamKey, StreamQueue } from "./proto_streams_store.cp";
export class Prioritize {
    pending_send: StreamQueue,
    pending_capacity: StreamQueue,
    pending_open: StreamQueue,
    flow: FlowControl,
    init_window_size: WindowSize,
    max_buffer_size: usize,
    frames_flushed: u64,
    fn new(config: Config): Prioritize;
    fn maxBufferSize(): usize;
    fn connAvailableWindow(): WindowSize;
    fn hasPendingWork(): bool;
    fn scheduleSend(_: auto, store: &mut Store, key: StreamKey);
    fn scheduleCapacity(_: auto, store: &mut Store, key: StreamKey);
    fn queueOpen(_: auto, store: &mut Store, key: StreamKey, counts: &mut Counts);
    fn queueHeaders(_: auto, store: &mut Store, key: StreamKey, frame: Headers);
    fn queueTrailers(_: auto, store: &mut Store, key: StreamKey, frame: Headers);
    fn queueData(_: auto, store: &mut Store, key: StreamKey, payload: &[]u8, end_stream: bool): UserError?;
    fn queueReset(_: auto, store: &mut Store, key: StreamKey, reason: Reason);
    fn reserveCapacity(_: auto, store: &mut Store, key: StreamKey, capacity: WindowSize);
    fn assignConnectionCapacity(_: auto, store: &mut Store, key: StreamKey);
    fn recvConnectionWindowUpdate(_: auto, store: &mut Store, inc: WindowSize): ProtoError?;
    fn recvStreamWindowUpdate(_: auto, store: &mut Store, key: StreamKey, inc: WindowSize): ProtoError?;
    fn applyRemoteSettings(_: auto, store: &mut Store, settings: Settings): ProtoError?;
    fn pollPendingOpen(_: auto, store: &mut Store, counts: &mut Counts): usize;
    fn pollComplete(_: auto, store: &mut Store, counts: &mut Counts, codec: &mut Codec): usize;
}

import { Reason, REASON_ENHANCE_YOUR_CALM, REASON_FLOW_CONTROL_ERROR, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, REASON_REFUSED_STREAM, REASON_STREAM_CLOSED, StreamId } from "./frame_core.cp";
import { Data, GoAway, Reset, WindowUpdate } from "./frame_control.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE, Settings } from "./frame_settings.cp";
import { Headers, PushPromise, parseU64 } from "./frame_headers.cp";
import { Initiator, ProtoError, UserError, protoErrConn, protoErrStream } from "./error.cp";
import { Codec, framedWriteBufferWindowUpdate } from "./codec_framed_write.cp";
import { Config, MAX_WINDOW_SIZE, PeerKind, WindowSize } from "./proto_control.cp";
import { BufferedEvent, BufferedEventKind, Counts, FlowControl } from "./proto_streams_core.cp";
import { ContentLength, STREAM_STORE_CAP, Store, StreamKey, StreamQueue } from "./proto_streams_store.cp";
export enum RecvAction {
    Ok,
    ResetStream,
    ConnectionError
}

export class RecvResult {
    action: RecvAction,
    stream_id: StreamId,
    reset_reason: Reason,
    conn_err: ProtoError?,
    fn ok(): RecvResult;
    fn reset(sid: StreamId, r: Reason): RecvResult;
    fn connErr(e: ProtoError): RecvResult;
}

export class Recv {
    init_window_sz: WindowSize,
    flow: FlowControl,
    target_conn_window: WindowSize,
    in_flight_data: WindowSize,
    last_processed_id: StreamId,
    next_stream_id: StreamId,
    max_stream_id: StreamId,
    pending_accept: StreamQueue,
    pending_window_updates: StreamQueue,
    pending_conn_window_update: WindowSize,
    is_push_enabled: bool,
    is_extended_connect_enabled: bool,
    peer: PeerKind,
    fn new(peer_kind: PeerKind, config: Config): Recv;
    fn lastProcessedId(): StreamId;
    fn setTargetConnectionWindow(_: auto, target: WindowSize): ProtoError?;
    fn releaseConnectionCapacity(_: auto, sz: WindowSize);
    fn releaseStreamCapacity(_: auto, store: &mut Store, key: StreamKey, sz: WindowSize): UserError?;
    fn recvHeaders(_: auto, store: &mut Store, counts: &mut Counts, frame: Headers): RecvResult;
    fn recvData(_: auto, store: &mut Store, frame: Data): RecvResult;
    fn recvReset(_: auto, store: &mut Store, counts: &mut Counts, frame: Reset): RecvResult;
    fn recvPushPromise(_: auto, store: &mut Store, frame: PushPromise): RecvResult;
    fn recvGoAway(_: auto, frame: GoAway);
    fn sendPendingWindowUpdates(_: auto, store: &mut Store, codec: &mut Codec): usize;
    fn nextAccept(_: auto, store: &mut Store): StreamKey?;
}

import { Reason, REASON_CANCEL, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, StreamId } from "./frame_core.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE, Settings } from "./frame_settings.cp";
import { Headers, PushPromise } from "./frame_headers.cp";
import { Initiator, ProtoError, UserError } from "./error.cp";
import { Codec, framedWriteBufferPushPromise } from "./codec_framed_write.cp";
import { Config, PeerKind, WindowSize } from "./proto_control.cp";
import { Counts } from "./proto_streams_core.cp";
import { STREAM_STORE_CAP, Store, StreamKey } from "./proto_streams_store.cp";
import { Prioritize } from "./proto_streams_prioritize.cp";
export class OpenStreamResult {
    key: StreamKey,
    stream_id: StreamId,
    ok: bool,
    err: UserError,
}

export class Send {
    next_stream_id: StreamId,
    stream_id_overflowed: bool,
    max_stream_id: StreamId,
    is_push_enabled: bool,
    is_extended_connect_enabled: bool,
    prioritize: Prioritize,
    peer: PeerKind,
    fn new(peer_kind: PeerKind, config: Config): Send;
    fn nextStreamId(): StreamId;
    fn open(_: auto, store: &mut Store, counts: &mut Counts, init_recv_win: WindowSize): OpenStreamResult;
    fn sendHeaders(_: auto, store: &mut Store, key: StreamKey, frame: Headers): UserError?;
    fn sendTrailers(_: auto, store: &mut Store, key: StreamKey, frame: Headers): UserError?;
    fn sendData(_: auto, store: &mut Store, key: StreamKey, payload: &[]u8, end_stream: bool): UserError?;
    fn sendReset(_: auto, store: &mut Store, counts: &mut Counts, key: StreamKey, reason: Reason, init: Initiator);
    fn sendPushPromise(_: auto, store: &mut Store, codec: &mut Codec, parent_key: StreamKey, frame: PushPromise, init_recv_win: WindowSize): OpenStreamResult;
    fn applyRemoteSettings(_: auto, store: &mut Store, counts: &mut Counts, settings: Settings): ProtoError?;
    fn recvGoAway(_: auto, last_stream_id: StreamId);
    fn recvConnectionWindowUpdate(_: auto, store: &mut Store, inc: WindowSize): ProtoError?;
    fn recvStreamWindowUpdate(_: auto, store: &mut Store, sid: StreamId, inc: WindowSize): ProtoError?;
    fn reserveCapacity(_: auto, store: &mut Store, key: StreamKey, capacity: WindowSize);
    fn pollComplete(_: auto, store: &mut Store, counts: &mut Counts, codec: &mut Codec): usize;
}

import { Kind, Reason, REASON_CANCEL, REASON_ENHANCE_YOUR_CALM, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, REASON_STREAM_CLOSED, StreamId } from "./frame_core.cp";
import { Initiator, ProtoError, protoErrConn, protoErrStream } from "./error.cp";
import { PeerKind } from "./proto_control.cp";
import { CloseCause, Counts, InnerState, PeerState, StreamState } from "./proto_streams_core.cp";
import { STREAM_STORE_CAP, Store, StreamKey } from "./proto_streams_store.cp";
export class ResetExpirationEntry {
    key: StreamKey,
    stream_id: StreamId,
    reset_at_ms: u64,
    active: bool,
}

export class ResetExpirationQueue {
    entries: [64]ResetExpirationEntry,
    head: usize,
    count: usize,
    max_retained: usize,
    retention_ms: u64,
    fn new(max_retained: usize, retention_ms: u64): ResetExpirationQueue;
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, store: &mut Store, counts: &mut Counts, key: StreamKey, sid: StreamId, now_ms: u64): usize;
    fn evictOldest(_: auto, store: &mut Store, counts: &mut Counts): bool;
    fn clearExpired(_: auto, store: &mut Store, counts: &mut Counts, now_ms: u64): usize;
    fn containsStreamId(sid: StreamId): bool;
    fn clearAll(_: auto, store: &mut Store, counts: &mut Counts): usize;
}

export class RapidResetGuard {
    window_resets: usize,
    window_start_ms: u64,
    window_duration_ms: u64,
    max_resets_per_window: usize,
    pending_accept_resets: usize,
    max_pending_accept_resets: usize,
    total_remote_resets: u64,
    fn new(max_per_window: usize, max_pending_accept: usize, window_ms: u64): RapidResetGuard;
    fn recordReset(_: auto, now_ms: u64, was_pending_accept: bool): ProtoError?;
    fn onPendingAcceptDrained(_: auto);
    fn resetWindow(_: auto, now_ms: u64);
}

export enum FrameDirection {
    Send,
    Recv
}

export enum StateValidationResult {
    Allowed,
    ProtocolError,
    StreamClosedError,
    Ignored
}

export fn validateFrameForState(state: InnerState, frame_kind: Kind, dir: FrameDirection): StateValidationResult;
export class CountTransitionSnapshot {
    was_counted: bool,
    was_closed: bool,
    stream_id: StreamId,
}

export fn beginCountTransition(store: &mut Store, key: StreamKey): CountTransitionSnapshot;
export fn finishCountTransition(store: &mut Store, counts: &mut Counts, key: StreamKey, snap: CountTransitionSnapshot);
export class StoreStateSummary {
    idle_count: usize,
    open_count: usize,
    half_closed_local_count: usize,
    half_closed_remote_count: usize,
    reserved_count: usize,
    closed_count: usize,
}

export fn summarizeStoreStates(store: &mut Store): StoreStateSummary;
import { StreamId } from "./frame_core.cp";
import { StreamDependency } from "./frame_control.cp";
export class ExtensiblePriority {
    urgency: u8,
    incremental: bool,
    fn default(): ExtensiblePriority;
    fn new(u: u8, inc: bool): ExtensiblePriority;
    fn parseHeaderValue(val: &[]u8): ExtensiblePriority;
    fn formatInto(dst: []u8): usize;
}

export class PriorityNode {
    stream_id: StreamId,
    parent_id: StreamId,
    weight: u16,
    deficit: i64,
    active: bool,
    occupied: bool,
}

export class PriorityTree {
    nodes: [128]PriorityNode,
    count: usize,
    fn new(): PriorityTree;
    fn findIndex(sid: StreamId): usize?;
    fn isDescendantOf(sid: StreamId, candidate_ancestor: StreamId): bool;
    fn setDependency(_: auto, sid: StreamId, dep: StreamDependency): bool;
    fn setActive(_: auto, sid: StreamId, is_active: bool);
    fn remove(_: auto, sid: StreamId);
    fn nextScheduled(_: auto, quantum_bytes: usize): StreamId?;
}

export class ScheduledStreamEntry {
    stream_id: StreamId,
    priority: ExtensiblePriority,
    last_turn: u64,
    occupied: bool,
}

export class ExtensibleScheduler {
    entries: [128]ScheduledStreamEntry,
    count: usize,
    tick: u64,
    fn new(): ExtensibleScheduler;
    fn upsert(_: auto, sid: StreamId, prio: ExtensiblePriority): bool;
    fn remove(_: auto, sid: StreamId);
    fn nextStream(_: auto): StreamId?;
}

import { Reason, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, StreamId } from "./frame_core.cp";
import { Data, GoAway, Ping, Priority, Reset, WindowUpdate } from "./frame_control.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE, Settings } from "./frame_settings.cp";
import { Headers, PushPromise } from "./frame_headers.cp";
import { Initiator, PollState, PollUnit, ProtoError, UserError, protoErrConn } from "./error.cp";
import { DecodedFrame, DecodedFrameKind } from "./codec_framed_read.cp";
import { Codec, codecFlushInto, codecNew, codecPendingWriteLen, codecReadFrame, framedWriteBufferReset, framedWriteRawBytes } from "./codec_framed_write.cp";
import { Config, PeerKind, PingPong, ProtoGoAway, ProtoSettings, ReceivedPing, WindowSize } from "./proto_control.cp";
import { BufferedEvent, Counts } from "./proto_streams_core.cp";
import { STREAM_STORE_CAP, Store, StreamKey } from "./proto_streams_store.cp";
import { Recv, RecvAction, RecvResult } from "./proto_streams_recv.cp";
import { OpenStreamResult, Send } from "./proto_streams_send.cp";
export class OpaqueStreamRef {
    key: StreamKey,
    stream_id: StreamId,
    fn none(): OpaqueStreamRef;
    fn isValid(): bool;
    fn streamId(): StreamId;
}

export class Streams {
    store: Store,
    counts: Counts,
    recv: Recv,
    send: Send,
    peer: PeerKind,
    conn_error: ProtoError?,
    fn new(peer_kind: PeerKind, config: Config): Streams;
    fn sendRequest(_: auto, frame: Headers): OpenStreamResult;
    fn sendResponse(_: auto, key: StreamKey, frame: Headers): UserError?;
    fn sendTrailers(_: auto, key: StreamKey, frame: Headers): UserError?;
    fn sendData(_: auto, key: StreamKey, payload: &[]u8, end_stream: bool): UserError?;
    fn sendReset(_: auto, key: StreamKey, reason: Reason, init: Initiator);
    fn sendPushPromise(_: auto, codec: &mut Codec, parent_key: StreamKey, frame: PushPromise): OpenStreamResult;
    fn reserveCapacity(_: auto, key: StreamKey, capacity: WindowSize);
    fn releaseCapacity(_: auto, key: StreamKey, sz: WindowSize): UserError?;
    fn setTargetConnectionWindowSize(_: auto, target: WindowSize): ProtoError?;
    fn pollStreamEvent(_: auto, key: StreamKey): BufferedEvent?;
    fn nextIncoming(_: auto): OpaqueStreamRef?;
    fn recvHeaders(_: auto, frame: Headers): RecvResult;
    fn recvData(_: auto, frame: Data): RecvResult;
    fn recvReset(_: auto, frame: Reset): RecvResult;
    fn recvPushPromise(_: auto, frame: PushPromise): RecvResult;
    fn recvWindowUpdate(_: auto, frame: WindowUpdate): ProtoError?;
    fn applyRemoteSettings(_: auto, settings: Settings): ProtoError?;
    fn recvGoAway(_: auto, frame: GoAway);
    fn handleError(_: auto, err: ProtoError);
    fn pollComplete(_: auto, codec: &mut Codec): usize;
    fn hasStreams(): bool;
    fn lastProcessedId(): StreamId;
    fn maxSendStreams(): usize;
    fn maxRecvStreams(): usize;
}

export enum ConnectionState {
    Open,
    Closing,
    Closed
}

export class ProtoConnection {
    state: ConnectionState,
    last_error: ProtoError?,
    codec: Codec,
    go_away: ProtoGoAway,
    ping_pong: PingPong,
    settings: ProtoSettings,
    streams: Streams,
    peer: PeerKind,
    remote_settings_received: bool,
    fn new(peer_kind: PeerKind, config: Config): ProtoConnection;
    fn gracefulShutdown(_: auto);
    fn abruptShutdown(_: auto, reason: Reason, debug_data: &[]u8);
    fn ingestBytes(_: auto, wire_in: &[]u8): usize;
    fn dispatchFrame(_: auto, decoded: DecodedFrame);
    fn applyRecvResult(_: auto, res: RecvResult);
    fn handleProtoError(_: auto, err: ProtoError);
    fn pollStep(_: auto): PollUnit;
    fn flushOutbound(_: auto, dst: []u8): usize;
    fn isClosed(): bool;
}

import { Reason, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, REASON_SETTINGS_TIMEOUT, StreamId } from "./frame_core.cp";
import { GoAway, Ping, PingPayload } from "./frame_control.cp";
import { DEFAULT_MAX_FRAME_SIZE, Settings } from "./frame_settings.cp";
import { H2Error, ProtoError, protoErrConn } from "./error.cp";
import { HeaderMap, hpackEqAsciiIgnoreCase, hpackEqBytes } from "./hpack_header.cp";
import { ProtoConnection } from "./proto_streams.cp";
import { UserPing } from "./share.cp";
export enum KeepAliveState {
    Idle,
    PingSent,
    TimedOut
}

export enum KeepAliveAction {
    None,
    SendPing,
    CloseTimeout
}

export class KeepAliveMonitor {
    state: KeepAliveState,
    interval_ms: u64,
    timeout_ms: u64,
    while_idle: bool,
    last_activity_ms: u64,
    ping_sent_ms: u64,
    ping_seq: u64,
    pings_sent: u64,
    pongs_received: u64,
    fn new(interval_ms: u64, timeout_ms: u64, while_idle: bool): KeepAliveMonitor;
    fn recordActivity(_: auto, now_ms: u64);
    fn recordPong(_: auto, now_ms: u64);
    fn nextPayload(_: auto): PingPayload;
    fn pollTick(_: auto, now_ms: u64, has_active_streams: bool): KeepAliveAction;
}

export enum DrainPhase {
    Active,
    SentInitialGoAway,
    DrainingStreams,
    Complete
}

export class GracefulDrain {
    phase: DrainPhase,
    started_at_ms: u64,
    max_drain_ms: u64,
    final_last_stream_id: StreamId,
    fn new(max_drain_ms: u64): GracefulDrain;
    fn start(_: auto, conn: &mut ProtoConnection, now_ms: u64);
    fn poll(_: auto, conn: &mut ProtoConnection, now_ms: u64): bool;
}

export fn b64UrlDecodeChar(ch: u8): u8;
export fn encodeHttp2SettingsHeader(raw_payload: &[]u8, dst: []u8): usize;
export fn decodeHttp2SettingsHeader(encoded: &[]u8, dst: []u8): usize;
export fn isH2cUpgradeRequest(headers: HeaderMap): bool;
export fn isAlpnHttp2(alpn: &[]u8): bool;
export class SettingsDiff {
    header_table_size_changed: bool,
    enable_push_changed: bool,
    max_concurrent_streams_changed: bool,
    initial_window_size_changed: bool,
    max_frame_size_changed: bool,
    max_header_list_size_changed: bool,
    enable_connect_protocol_changed: bool,
    changed_count: usize,
    fn isEmpty(): bool;
}

export fn optU32Eq(a: u32?, b: u32?): bool;
export fn diffSettings(prev: Settings, next: Settings): SettingsDiff;
export fn mergeSettings(base: Settings, overlay: Settings): Settings;
export class AltSvcEntry {
    protocol: string,
    authority: string,
    max_age_secs: u64,
    persist: bool,
    valid: bool,
}

export fn parseAltSvcFirst(header_val: &[]u8): AltSvcEntry;
import { Kind, Reason, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, StreamId } from "./frame_core.cp";
import { Headers, Pseudo, parseStatusCode, parseU64 } from "./frame_headers.cp";
import { H2Error, ProtoError, UserError, protoErrConn, protoErrStream } from "./error.cp";
import { Header, HeaderMap, hpackEqAsciiIgnoreCase, hpackEqBytes, isValidHeaderName, isValidHeaderValue } from "./hpack_header.cp";
import { DecodedFrame, FramedRead, framedReadDecode } from "./codec_framed_read.cp";
import { FramedWrite, framedWriteFlushInto } from "./codec_framed_write.cp";
import { WindowSize } from "./proto_control.cp";
import { ClientConnection, HttpRequestHead, HttpResponseHead } from "./client.cp";
export trait FrameReader {
    fn decodeNext(_: auto, wire: &[]u8): DecodedFrame;
}

export trait FrameWriter {
    fn flushWire(_: auto, dst: []u8): usize;
}

export trait StreamObserver {
    fn onStreamOpened(_: auto, sid: StreamId);
    fn onStreamClosed(_: auto, sid: StreamId, reason: Reason);
    fn onDataTransferred(_: auto, sid: StreamId, bytes: usize);
}

export trait H2Service {
    fn handleRequestHead(req: HttpRequestHead): u16;
}

export class MetricsStreamObserver {
    streams_opened: u64,
    streams_closed_ok: u64,
    streams_closed_err: u64,
    data_bytes_total: u64,
    last_opened_id: StreamId,
    fn new(): MetricsStreamObserver;
}

export class DefaultH2Service {
    allow_connect: bool,
}

export fn isForbiddenConnectionHeader(name: &[]u8): bool;
export fn isValidScheme(scheme: &[]u8): bool;
export fn isValidMethod(method: &[]u8): bool;
export fn isValidAuthority(auth: &[]u8): bool;
export fn validateContentLengthHeaders(sid: StreamId, headers: HeaderMap): ProtoError?;
export fn validateResponseHeaders(sid: StreamId, pseudo: Pseudo, headers: HeaderMap): ProtoError?;
export fn validateTrailerHeaders(sid: StreamId, pseudo: Pseudo, headers: HeaderMap): ProtoError?;
export class PooledConnectionMeta {
    authority: string,
    active_streams: usize,
    max_streams: usize,
    going_away: bool,
    last_used_ms: u64,
    occupied: bool,
    fn hasCapacity(): bool;
}

export class ConnectionPool {
    slots: [32]PooledConnectionMeta,
    count: usize,
    idle_timeout_ms: u64,
    fn new(idle_timeout_ms: u64): ConnectionPool;
    fn register(_: auto, authority: string, max_streams: usize, now_ms: u64): usize?;
    fn checkout(_: auto, authority: string, now_ms: u64): usize?;
    fn releaseStream(_: auto, slot_idx: usize, now_ms: u64);
    fn markGoingAway(_: auto, slot_idx: usize);
    fn evictIdle(_: auto, now_ms: u64): usize;
}

import { Reason, REASON_CANCEL, REASON_NO_ERROR, StreamId } from "./frame_core.cp";
import { Headers, Pseudo } from "./frame_headers.cp";
import { H2Error, Initiator, UserError } from "./error.cp";
import { HeaderMap } from "./hpack_header.cp";
import { PING_USER_PAYLOAD, PingPayload } from "./frame_control.cp";
import { WindowSize } from "./proto_control.cp";
import { BufferedEvent, BufferedEventKind } from "./proto_streams_core.cp";
import { STREAM_STORE_CAP, StreamKey } from "./proto_streams_store.cp";
import { OpaqueStreamRef, ProtoConnection } from "./proto_streams.cp";
export class SendStream {
    inner: OpaqueStreamRef,
    is_closed: bool,
    fn fromRef(stream_ref: OpaqueStreamRef): SendStream;
    fn streamId(): StreamId;
    fn reserveCapacity(_: auto, conn: &mut ProtoConnection, cap_bytes: usize);
    fn capacity(conn: &mut ProtoConnection): usize;
    fn sendData(_: auto, conn: &mut ProtoConnection, data: &[]u8, end_of_stream: bool): H2Error?;
    fn sendTrailers(_: auto, conn: &mut ProtoConnection, trailers: HeaderMap): H2Error?;
    fn sendReset(_: auto, conn: &mut ProtoConnection, reason: Reason);
    fn pollReset(conn: &mut ProtoConnection): Reason?;
}

export class FlowControlHandle {
    inner: OpaqueStreamRef,
    fn fromRef(stream_ref: OpaqueStreamRef): FlowControlHandle;
    fn availableCapacity(conn: &mut ProtoConnection): usize;
    fn usedCapacity(conn: &mut ProtoConnection): usize;
    fn releaseCapacity(_: auto, conn: &mut ProtoConnection, sz: usize): H2Error?;
}

export class RecvDataChunk {
    data: &[]u8,
    has_data: bool,
    is_end_stream: bool,
    err: H2Error?,
}

export class RecvStream {
    inner: OpaqueStreamRef,
    flow_control: FlowControlHandle,
    end_stream_seen: bool,
    fn fromRef(stream_ref: OpaqueStreamRef): RecvStream;
    fn streamId(): StreamId;
    fn isEndStream(conn: &mut ProtoConnection): bool;
    fn pollData(_: auto, conn: &mut ProtoConnection): RecvDataChunk;
    fn trailers(conn: &mut ProtoConnection): HeaderMap?;
    fn releaseCapacity(_: auto, conn: &mut ProtoConnection, sz: usize): H2Error?;
    fn nextChunk(_: auto, conn: &mut ProtoConnection): RecvDataChunk;
}

export class UserPing {
    payload: PingPayload,
    fn opaquePing(): UserPing;
    fn withPayload(data: PingPayload): UserPing;
}

export class Pong {
    payload: PingPayload,
    fn fromPayload(data: PingPayload): Pong;
}

export class PingPongHandle {
    active: bool,
    fn new(): PingPongHandle;
    fn sendPing(_: auto, conn: &mut ProtoConnection, ping: UserPing): H2Error?;
    fn pollPong(_: auto, conn: &mut ProtoConnection): Pong?;
}

import { Reason, REASON_NO_ERROR, StreamId } from "./frame_core.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE, DEFAULT_MAX_FRAME_SIZE, MAX_INITIAL_WINDOW_SIZE, MAX_MAX_FRAME_SIZE, Settings } from "./frame_settings.cp";
import { Headers, Pseudo } from "./frame_headers.cp";
import { H2Error, PollUnit, Protocol, UserError } from "./error.cp";
import { HeaderMap, hpackEqAsciiIgnoreCase, hpackEqBytes } from "./hpack_header.cp";
import { framedWriteRawBytes } from "./codec_framed_write.cp";
import { Config, PeerKind, WindowSize } from "./proto_control.cp";
import { STREAM_STORE_CAP, StreamKey } from "./proto_streams_store.cp";
import { OpaqueStreamRef, ProtoConnection } from "./proto_streams.cp";
import { PingPongHandle, RecvStream, SendStream } from "./share.cp";
export class HttpRequestHead {
    method: string,
    scheme: string?,
    authority: string?,
    path: string?,
    protocol: Protocol?,
    headers: HeaderMap,
    fn new(method: string, scheme: string, authority: string, path: string): HttpRequestHead;
}

export class HttpResponseHead {
    status: u16,
    headers: HeaderMap,
    body: RecvStream,
}

export fn validateClientRequestHeaders(req: HttpRequestHead): UserError?;
export class ClientBuilder {
    config: Config,
    fn new(): ClientBuilder;
    fn initialWindowSize(_: auto, size: u32);
    fn initialConnectionWindowSize(_: auto, size: u32);
    fn maxFrameSize(_: auto, size: u32);
    fn maxHeaderListSize(_: auto, size: u32);
    fn maxConcurrentStreams(_: auto, max_val: u32);
    fn enablePush(_: auto, enable: bool);
    fn headerTableSize(_: auto, size: u32);
    fn maxSendBufferSize(_: auto, size: usize);
    fn maxConcurrentResetStreams(_: auto, max_val: usize);
    fn handshake(): ClientHandshakeResult;
}

export class ClientHandshakeResult {
    send_request: SendRequest,
    connection: ClientConnection,
}

export class ResponseFuture {
    stream_ref: OpaqueStreamRef,
    fn streamId(): StreamId;
    fn pollResponse(conn: &mut ClientConnection): HttpResponseHead?;
}

export class SendRequestResult {
    response: ResponseFuture,
    send_stream: SendStream,
    ok: bool,
    err: H2Error?,
}

export class SendRequest {
    active: bool,
    fn isReady(conn: &mut ClientConnection): bool;
    fn sendRequest(_: auto, conn: &mut ClientConnection, req: HttpRequestHead, end_of_stream: bool): SendRequestResult;
}

export class ClientConnection {
    inner: ProtoConnection,
    fn setTargetWindowSize(_: auto, size: u32);
    fn pingPong(): PingPongHandle;
    fn ingestBytes(_: auto, data: &[]u8): usize;
    fn poll(_: auto): PollUnit;
    fn flushOutbound(_: auto, dst: []u8): usize;
    fn gracefulShutdown(_: auto);
    fn maxConcurrentSendStreams(): usize;
}

export fn clientHandshake(): ClientHandshakeResult;
import { Reason, REASON_CANCEL, REASON_NO_ERROR, StreamId } from "./frame_core.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE, MAX_INITIAL_WINDOW_SIZE } from "./frame_settings.cp";
import { Headers, Pseudo } from "./frame_headers.cp";
import { H2Error, Initiator, PollState, Protocol, UserError } from "./error.cp";
import { HeaderMap, hpackEqBytes } from "./hpack_header.cp";
import { MAX_WINDOW_SIZE, WindowSize } from "./proto_control.cp";
import { STREAM_STORE_CAP, StreamKey } from "./proto_streams_store.cp";
import { OpaqueStreamRef, ProtoConnection } from "./proto_streams.cp";
import { RecvStream, SendStream } from "./share.cp";
import { CLIENT_CONNECTION_PREFACE, ClientBuilder, ClientConnection, ClientHandshakeResult, HttpRequestHead, HttpResponseHead, SendRequest } from "./client.cp";
export class PushedResponseFuture {
    stream_ref: OpaqueStreamRef,
    fn streamId(): StreamId;
    fn pollResponse(conn: &mut ClientConnection): HttpResponseHead?;
    fn cancel(_: auto, conn: &mut ClientConnection);
}

export class ClientPushPromise {
    request: HttpRequestHead,
    response: PushedResponseFuture,
    parent_stream_id: StreamId,
    fn promisedStreamId(): StreamId;
    fn parentStreamId(): StreamId;
}

export class PushPromises {
    items: [16]ClientPushPromise,
    head: usize,
    count: usize,
    parent_id: StreamId,
    fn new(parent: StreamId): PushPromises;
    fn isEmpty(): bool;
    fn len(): usize;
    fn push(_: auto, item: ClientPushPromise): bool;
    fn nextPromise(_: auto): ClientPushPromise?;
    fn cancelAll(_: auto, conn: &mut ClientConnection);
}

export enum ClientHandshakePhase {
    WritingPreface,
    WaitingServerSettings,
    Complete,
    Failed
}

export class ClientHandshake {
    phase: ClientHandshakePhase,
    conn: ClientConnection,
    preface_bytes_flushed: usize,
    fn start(builder: ClientBuilder): ClientHandshake;
    fn pollOutbound(_: auto, dst: []u8): usize;
    fn pollInbound(_: auto, src: &[]u8): usize;
    fn isComplete(): bool;
    fn finish(): ClientHandshakeResult;
}

export enum RequestUriForm {
    OriginForm,
    AsteriskForm,
    AuthorityForm
}

export fn classifyRequestUriForm(method: string, path: string?): RequestUriForm;
export fn normalizeHttp2Path(method: string, scheme: string?, raw_path: string?): string?;
export class AdaptiveWindow {
    current_window: WindowSize,
    max_window: WindowSize,
    min_window: WindowSize,
    bytes_received_in_rtt: u64,
    ping_sent_at_ms: u64,
    ping_in_flight: bool,
    smoothed_rtt_ms: u64,
    estimated_bps: u64,
    fn new(initial: WindowSize, max_win: WindowSize): AdaptiveWindow;
    fn recordDataReceived(_: auto, bytes: usize, now_ms: u64): bool;
    fn onPongReceived(_: auto, now_ms: u64): WindowSize?;
}

import { Reason, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, StreamId } from "./frame_core.cp";
import { DEFAULT_INITIAL_WINDOW_SIZE, DEFAULT_MAX_FRAME_SIZE, MAX_INITIAL_WINDOW_SIZE, Settings } from "./frame_settings.cp";
import { Headers, Pseudo, PushPromise } from "./frame_headers.cp";
import { H2Error, Initiator, PollUnit, ProtoError, Protocol, UserError, protoErrConn } from "./error.cp";
import { HeaderMap, hpackEqAsciiIgnoreCase, hpackEqBytes } from "./hpack_header.cp";
import { Config, PeerKind } from "./proto_control.cp";
import { STREAM_STORE_CAP, StreamKey } from "./proto_streams_store.cp";
import { OpaqueStreamRef, ProtoConnection } from "./proto_streams.cp";
import { PingPongHandle, RecvStream, SendStream } from "./share.cp";
import { CLIENT_CONNECTION_PREFACE, HttpRequestHead } from "./client.cp";
export fn malformedRequest(sid: StreamId, msg: string): ProtoError;
export fn validateServerRequest(sid: StreamId, pseudo: Pseudo, headers: HeaderMap, ext_connect_enabled: bool): ProtoError?;
export class ReadPreface {
    matched: usize,
    complete: bool,
    failed: bool,
    fn new(): ReadPreface;
    fn consume(_: auto, src: &[]u8): usize;
}

export class ServerBuilder {
    config: Config,
    fn new(): ServerBuilder;
    fn initialWindowSize(_: auto, size: u32);
    fn initialConnectionWindowSize(_: auto, size: u32);
    fn maxFrameSize(_: auto, size: u32);
    fn maxHeaderListSize(_: auto, size: u32);
    fn maxConcurrentStreams(_: auto, max_val: u32);
    fn headerTableSize(_: auto, size: u32);
    fn enableConnectProtocol(_: auto);
    fn maxSendBufferSize(_: auto, size: usize);
    fn maxPendingAcceptResetStreams(_: auto, max_val: usize);
    fn handshake(): ServerConnection;
}

export class SendResponse {
    stream_ref: OpaqueStreamRef,
    response_sent: bool,
    fn streamId(): StreamId;
    fn sendResponse(_: auto, conn: &mut ServerConnection, status: u16, headers: HeaderMap, end_of_stream: bool): SendResponseResult;
    fn pushRequest(_: auto, conn: &mut ServerConnection, req: HttpRequestHead): PushRequestResult;
    fn sendReset(_: auto, conn: &mut ServerConnection, reason: Reason);
    fn pollReset(conn: &mut ServerConnection): Reason?;
}

export class SendResponseResult {
    send_stream: SendStream,
    ok: bool,
    err: H2Error?,
}

export class SendPushedResponse {
    stream_ref: OpaqueStreamRef,
    fn streamId(): StreamId;
    fn sendResponse(_: auto, conn: &mut ServerConnection, status: u16, headers: HeaderMap, end_of_stream: bool): SendResponseResult;
    fn sendReset(_: auto, conn: &mut ServerConnection, reason: Reason);
}

export class PushRequestResult {
    pushed: SendPushedResponse,
    ok: bool,
    err: H2Error?,
}

export class AcceptedRequest {
    request: HttpRequestHead,
    body: RecvStream,
    respond: SendResponse,
}

export class ServerConnection {
    inner: ProtoConnection,
    preface: ReadPreface,
    fn setTargetWindowSize(_: auto, size: u32);
    fn pingPong(): PingPongHandle;
    fn ingestBytes(_: auto, data: &[]u8): usize;
    fn accept(_: auto): AcceptedRequest?;
    fn poll(_: auto): PollUnit;
    fn flushOutbound(_: auto, dst: []u8): usize;
    fn gracefulShutdown(_: auto);
    fn abruptShutdown(_: auto, reason: Reason);
    fn lastProcessedStreamId(): StreamId;
}

export fn serverHandshake(): ServerConnection;
import { HEADER_LEN, Head, Kind, Reason, REASON_NO_ERROR, REASON_PROTOCOL_ERROR, StreamId } from "./frame_core.cp";
import { SETTING_ID_ENABLE_CONNECT_PROTOCOL, SETTING_ID_ENABLE_PUSH, SETTING_ID_HEADER_TABLE_SIZE, SETTING_ID_INITIAL_WINDOW_SIZE, SETTING_ID_MAX_CONCURRENT_STREAMS, SETTING_ID_MAX_FRAME_SIZE, SETTING_ID_MAX_HEADER_LIST_SIZE, Setting, SettingKind, Settings } from "./frame_settings.cp";
import { H2Error, PollUnit, ProtoError, Protocol, UserError } from "./error.cp";
import { HeaderMap, hpackEqBytes } from "./hpack_header.cp";
import { ClientConnection, HttpRequestHead } from "./client.cp";
import { AcceptedRequest, ServerBuilder, ServerConnection, malformedRequest } from "./server.cp";
export class SettingsOrder {
    order: [7]SettingKind,
    count: usize,
    fn default(): SettingsOrder;
    fn empty(): SettingsOrder;
    fn push(_: auto, kind: SettingKind): bool;
    fn encodeSettings(settings: Settings, dst: []u8, offset: usize): usize;
}

export fn settingKindEq(a: SettingKind, b: SettingKind): bool;
export fn getSettingValue(s: Settings, kind: SettingKind): u32?;
export enum ServerHandshakePhase {
    ReadingPreface,
    NegotiatingSettings,
    Complete,
    Failed
}

export class ServerHandshake {
    phase: ServerHandshakePhase,
    conn: ServerConnection,
    fn start(builder: ServerBuilder): ServerHandshake;
    fn pollInbound(_: auto, src: &[]u8): usize;
    fn pollOutbound(_: auto, dst: []u8): usize;
    fn isComplete(): bool;
    fn finish(): ServerConnection;
}

export enum ExtendedConnectKind {
    None,
    WebSocket,
    WebTransport,
    Custom
}

export fn classifyExtendedConnect(req: HttpRequestHead): ExtendedConnectKind;
export fn validateWebSocketConnect(sid: StreamId, req: HttpRequestHead): ProtoError?;
export class ConnectionStats {
    client_to_server_bytes: u64,
    server_to_client_bytes: u64,
    client_frames_sent: u64,
    server_frames_sent: u64,
    pump_cycles: u64,
}

export class LoopbackDriver {
    stats: ConnectionStats,
    fn new(): LoopbackDriver;
    fn pumpOnce(_: auto, client: &mut ClientConnection, server: &mut ServerConnection): usize;
    fn pumpUntilIdle(_: auto, client: &mut ClientConnection, server: &mut ServerConnection, max_rounds: usize): usize;
}

import { Kind, Reason, REASON_CANCEL, REASON_NO_ERROR, StreamId } from "./frame_core.cp";
import { Data, GoAway, Ping, Reset, StreamDependency, WindowUpdate } from "./frame_control.cp";
import { DEFAULT_MAX_FRAME_SIZE, Settings } from "./frame_settings.cp";
import { Header, HeaderMap, decodePrefixedInt, encodeIndexedHeader, encodePrefixedInt, hpackEqBytes, staticTableFind, staticTableGet } from "./hpack_header.cp";
import { huffmanDecode, huffmanEncode } from "./hpack_huffman.cp";
import { FastHuffmanDecoder, verifyRfc7541RequestVectors, verifyRfc7541ResponseVectors } from "./hpack_fast_table.cp";
import { fuzzRoundTrip } from "./hpack_fixtures.cp";
import { Protocol } from "./error.cp";
import { RapidResetGuard, validateFrameForState, FrameDirection, StateValidationResult } from "./proto_streams_reset.cp";
import { InnerState } from "./proto_streams_core.cp";
import { ExtensiblePriority, ExtensibleScheduler, PriorityTree } from "./proto_priority_tree.cp";
import { FrameBatchBuilder, FrameTranscript, InspectionSeverity, inspectWireFrame } from "./frame_inspector.cp";
import { UserPing } from "./share.cp";
import { ClientBuilder, HttpRequestHead, clientHandshake } from "./client.cp";
import { AdaptiveWindow, ClientHandshake, normalizeHttp2Path } from "./client_push.cp";
import { ServerBuilder, serverHandshake } from "./server.cp";
import { ExtendedConnectKind, LoopbackDriver, ServerHandshake, SettingsOrder, classifyExtendedConnect } from "./server_handshake.cp";
export class ConformanceSummary {
    total: usize,
    passed: usize,
    all_ok: bool,
}

export fn checkHpackConformance(): bool;
export fn checkClientServerExchange(): bool;
export fn checkControlFramesAndSecurity(): bool;
export fn checkPriorityAndInspector(): bool;
export fn runConformanceSuite(): ConformanceSummary;
