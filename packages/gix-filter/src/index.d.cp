// Type definitions for CP

export enum HashKind {
    sha1,
    sha256
}

export fn computeGitBlobHashHex(alloc: std.mem.Allocator, kind: HashKind, data: &[]u8): ![]u8;
export fn identUndo(alloc: std.mem.Allocator, src: &[]u8, buf: &mut std.ArrayListUnmanaged(u8)): !bool;
export fn identApply(alloc: std.mem.Allocator, src: &[]u8, kind: HashKind, buf: &mut std.ArrayListUnmanaged(u8)): !bool;
export enum EolMode {
    lf,
    crlf
}

export enum AutoCrlf {
    input,
    enabled,
    disabled
}

export enum AttributesDigest {
    binary,
    text,
    text_input,
    text_crlf,
    text_auto,
    text_auto_crlf,
    text_auto_input
}

export class EolConfiguration {
    auto_crlf: AutoCrlf,
    eol: EolMode?,
    fn defaultConfig(): EolConfiguration;
}

export enum CrlfRoundTripCheck {
    fail,
    warn,
    skip
}

export class EolStats {
    null_count: usize,
    lone_cr: usize,
    lone_lf: usize,
    crlf: usize,
    printable: usize,
    non_printable: usize,
    fn zero(): EolStats;
    fn fromBytes(data: &[]u8): EolStats;
    fn isBinary(): bool;
    fn hasMixedLineEndings(): bool;
}

export fn checkSafeCrlf(stats: EolStats, digest: AttributesDigest, config: EolConfiguration, roundtrip_check: CrlfRoundTripCheck): !void;
export fn eolConvertToGit(alloc: std.mem.Allocator, src: &[]u8, digest: AttributesDigest, config: EolConfiguration, roundtrip_check: CrlfRoundTripCheck, buf: &mut std.ArrayListUnmanaged(u8)): !bool;
export fn eolConvertToWorktree(alloc: std.mem.Allocator, src: &[]u8, digest: AttributesDigest, config: EolConfiguration, buf: &mut std.ArrayListUnmanaged(u8)): !bool;
export enum WorktreeEncoding {
    utf8,
    utf8_bom,
    utf16_le,
    utf16_be,
    utf16_le_bom,
    utf16_be_bom,
    utf32_le,
    utf32_be,
    latin1,
    ascii
}

export fn encodeToGit(alloc: std.mem.Allocator, src: &[]u8, encoding: WorktreeEncoding, check_roundtrip: bool, buf: &mut std.ArrayListUnmanaged(u8)): !void;
export fn encodeToWorktree(alloc: std.mem.Allocator, src: &[]u8, encoding: WorktreeEncoding, buf: &mut std.ArrayListUnmanaged(u8)): !void;
export enum PacketKind {
    data,
    flush,
    delimiter,
    response_end
}

export class PacketFrame {
    kind: PacketKind,
    data: &[]u8,
}

export fn writeFlushPkt(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn writeDataPkt(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), payload: &[]u8): !void;
export fn writeTextPkt(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), line: &[]u8): !void;
export fn writeKeyValuePkt(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: &[]u8, value: &[]u8): !void;
export class PacketReader {
    buf: &[]u8,
    pos: usize,
    fn init(data: &[]u8): PacketReader;
    fn remaining(): usize;
    fn next(_: auto): !PacketFrame?;
    fn readUntilFlush(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export fn trimTrailingNewline(line: &[]u8): &[]u8;
export enum ProcessStatus {
    success,
    abort,
    error_status,
    delayed,
    unknown
}

export class Capabilities {
    clean: bool,
    smudge: bool,
    delay: bool,
    fn none(): Capabilities;
    fn all(): Capabilities;
    fn supports(cap_name: &[]u8): bool;
    fn setFromName(_: auto, cap_name: &[]u8);
    fn intersect(other: Capabilities): Capabilities;
}

export class HeaderPair {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ProcessRequest {
    command: []u8,
    pathname: ([]u8)?,
    can_delay: bool,
    ref_name: ([]u8)?,
    treeish: ([]u8)?,
    blob: ([]u8)?,
    payload: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ProcessResponse {
    status: ProcessStatus,
    final_status: ProcessStatus,
    payload: []u8,
    available_pathnames: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn effectiveStatus(): ProcessStatus;
}

export fn encodeClientHandshake(alloc: std.mem.Allocator, desired: Capabilities, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn encodeServerHandshake(alloc: std.mem.Allocator, supported: Capabilities, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn decodeHandshake(reader: &mut PacketReader, expected_welcome: &[]u8): !Capabilities;
export fn encodeProcessRequest(alloc: std.mem.Allocator, command: &[]u8, pathname: (&[]u8)?, can_delay: bool, ref_name: (&[]u8)?, treeish: (&[]u8)?, blob: (&[]u8)?, payload: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn decodeProcessRequest(alloc: std.mem.Allocator, reader: &mut PacketReader): !ProcessRequest?;
export fn encodeProcessResponse(alloc: std.mem.Allocator, status: ProcessStatus, payload: &[]u8, final_status: ProcessStatus?, available_pathnames: &[]&[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn decodeProcessResponse(alloc: std.mem.Allocator, reader: &mut PacketReader, is_list_available: bool): !ProcessResponse;
export class ProcessServer {
    alloc: std.mem.Allocator,
    supported: Capabilities,
    negotiated: Capabilities,
    handshake_completed: bool,
    requests_handled: usize,
    delayed_queue: std.ArrayListUnmanaged(HeaderPair),
    fn init(alloc: std.mem.Allocator, supported: Capabilities): ProcessServer;
    fn deinit(_: auto);
    fn negotiatedCapabilities(): Capabilities;
    fn isHandshakeCompleted(): bool;
    fn requestsHandled(): usize;
    fn handshake(_: auto, client_wire: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !Capabilities;
    fn enqueueDelayedResult(_: auto, pathname: &[]u8, payload: &[]u8): !void;
    fn handleRequestWire(_: auto, request_wire: &[]u8, out: &mut std.ArrayListUnmanaged(u8), transform_fn: (&(std.mem.Allocator, &[]u8, &[]u8, &[]u8) => ([]u8)? ! AnyErr)?): !bool;
}

export class ProcessClient {
    alloc: std.mem.Allocator,
    desired: Capabilities,
    negotiated: Capabilities,
    connected: bool,
    invocations: usize,
    fn init(alloc: std.mem.Allocator, desired: Capabilities): ProcessClient;
    fn capabilities(): Capabilities;
    fn isConnected(): bool;
    fn handshakeWithServer(_: auto, server: &mut ProcessServer): !Capabilities;
    fn invokeOnServer(_: auto, server: &mut ProcessServer, command: &[]u8, pathname: &[]u8, can_delay: bool, payload: &[]u8, transform_fn: (&(std.mem.Allocator, &[]u8, &[]u8, &[]u8) => ([]u8)? ! AnyErr)?): !ProcessResponse;
    fn listAvailableBlobsOnServer(_: auto, server: &mut ProcessServer): !ProcessResponse;
    fn close(_: auto);
}

export enum Operation {
    clean,
    smudge
}

export enum ApplyDelay {
    allow,
    forbid
}

export class Driver {
    name: &[]u8,
    clean: (&[]u8)?,
    smudge: (&[]u8)?,
    process: (&[]u8)?,
    required: bool,
    fn init(name: &[]u8, clean: (&[]u8)?, smudge: (&[]u8)?, process: (&[]u8)?, required: bool): Driver;
    fn hasProgramFor(op: Operation): bool;
}

export class DelayedKey {
    driver_index: usize,
    rel_path: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !DelayedKey;
}

export union(enum) DriverApplyOutcome {
    unchanged: void,
    buffer: []u8,
    delayed: DelayedKey,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn substituteFileArg(alloc: std.mem.Allocator, cmd_template: &[]u8, rel_path: &[]u8): ![]u8;
export class DelayedBlobEntry {
    driver_index: usize,
    rel_path: []u8,
    payload: []u8,
    ready: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RunningProcess {
    driver_index: usize,
    driver_name: []u8,
    command: []u8,
    capabilities: Capabilities,
    handshake_done: bool,
    invocations: usize,
    shutdown_called: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ShutdownReport {
    processes_closed: usize,
    pending_delayed_cleared: usize,
}

export class DriverState {
    alloc: std.mem.Allocator,
    handler: DriverHandlerFn?,
    processes: std.ArrayListUnmanaged(RunningProcess),
    delayed_blobs: std.ArrayListUnmanaged(DelayedBlobEntry),
    fn init(alloc: std.mem.Allocator): DriverState;
    fn deinit(_: auto);
    fn setHandler(_: auto, handler: DriverHandlerFn?);
    fn ensureProcessSession(_: auto, driver_idx: usize, driver: Driver): !&mut RunningProcess;
    fn completeDelayedBlob(_: auto, driver_index: usize, rel_path: &[]u8, payload: &[]u8): !void;
    fn listAvailableBlobs(_: auto, driver_index: usize): !std.ArrayListUnmanaged([]u8);
    fn fetchDelayed(_: auto, key: DelayedKey): !([]u8)?;
    fn apply(_: auto, driver_idx: usize, driver: Driver, op: Operation, rel_path: &[]u8, input: &[]u8, delay: ApplyDelay, ref_name: (&[]u8)?, treeish: (&[]u8)?, blob: (&[]u8)?): !DriverApplyOutcome;
    fn shutdown(_: auto): ShutdownReport;
}

export class PipelineContext {
    ref_name: (&[]u8)?,
    treeish: (&[]u8)?,
    blob: (&[]u8)?,
    fn empty(): PipelineContext;
}

export class PipelineOptions {
    eol_config: EolConfiguration,
    crlf_roundtrip_check: CrlfRoundTripCheck,
    encodings_with_roundtrip_check: &[]&[]u8,
    fn defaultOptions(): PipelineOptions;
    fn shouldCheckEncodingRoundtrip(encoding_attr: &[]u8): bool;
}

export enum TriState {
    unspecified,
    set,
    unset,
    auto_val,
    input_val
}

export class FilterAttributes {
    crlf: TriState,
    ident: bool,
    filter: (&[]u8)?,
    eol: EolMode?,
    text: TriState,
    working_tree_encoding: (&[]u8)?,
    fn empty(): FilterAttributes;
    fn parseAttrLine(line: &[]u8): FilterAttributes;
    fn toEolDigest(config: EolConfiguration): AttributesDigest;
}

export class DoubleBuffers {
    src: std.ArrayListUnmanaged(u8),
    dst: std.ArrayListUnmanaged(u8),
    fn init(): DoubleBuffers;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn swap(_: auto);
}

export union(enum) ToGitOutcome {
    unchanged: void,
    buffer: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export union(enum) ToWorktreeOutcome {
    unchanged: void,
    buffer: []u8,
    delayed: DelayedKey,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Pipeline {
    alloc: std.mem.Allocator,
    object_hash: HashKind,
    options: PipelineOptions,
    context: PipelineContext,
    drivers: std.ArrayListUnmanaged(Driver),
    driver_state: DriverState,
    bufs: DoubleBuffers,
    fn init(alloc: std.mem.Allocator, object_hash: HashKind, options: PipelineOptions): Pipeline;
    fn deinit(_: auto);
    fn addDriver(_: auto, driver: Driver): !void;
    fn setDriverHandler(_: auto, handler: DriverHandlerFn?);
    fn objectHash(): HashKind;
    fn driverStateMut(_: auto): &mut DriverState;
    fn contextMut(_: auto): &mut PipelineContext;
    fn optionsMut(_: auto): &mut PipelineOptions;
    fn findDriverIndex(name: &[]u8): usize?;
    fn convertToGit(_: auto, src: &[]u8, rel_path: &[]u8, attrs: FilterAttributes): !ToGitOutcome;
    fn convertToWorktree(_: auto, src: &[]u8, rel_path: &[]u8, attrs: FilterAttributes, delay: ApplyDelay): !ToWorktreeOutcome;
}

