// Type definitions for CP

export error AcpError { InvalidJson, InvalidJsonRpcVersion, UnknownMethod, SessionNotFound, PermissionDenied, OutOfMemory }

export enum AcpMethod {
    Initialize,
    SessionNew,
    SessionLoad,
    SessionPrompt,
    SessionCancel,
    SessionUpdate,
    FsReadTextFile,
    FsWriteTextFile,
    TerminalCreate,
    RequestPermission,
    Unknown
}

export enum AcpMessageKind {
    Request,
    Response,
    Notification,
    ErrorResponse
}

export class AcpFrame {
    kind: AcpMessageKind,
    id: i64,
    has_id: bool,
    method: AcpMethod,
    method_raw: &[]u8,
    params_json: &[]u8,
    result_json: &[]u8,
    error_code: i32,
    error_message: &[]u8,
}

export fn acpMethodFromString(name: &[]u8): AcpMethod;
export fn acpMethodToString(method: AcpMethod): &[]u8;
export fn isJsonWs(c: u8): bool;
export fn isHexDigit(c: u8): bool;
export class JsonCursor {
    src: &[]u8,
    pos: usize,
    fn skipWs(_: auto);
    fn peek(): u8?;
    fn parseStringSlice(_: auto): !&[]u8;
    fn parseInt64(_: auto): !i64;
    fn skipNumber(_: auto): !void;
    fn captureRawValue(_: auto, depth: usize): !&[]u8;
}

export fn parseErrorObject(raw: &[]u8, out_code: &mut i32, out_msg: &mut &[]u8): !void;
export fn extractJsonStringField(obj_json: &[]u8, field_name: &[]u8): (&[]u8)?;
export fn extractJsonIntField(obj_json: &[]u8, field_name: &[]u8): i64?;
export fn parseAcpFrame(json: &[]u8): !AcpFrame;
export fn appendJsonEscapedString(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn appendInt64(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: i64): !void;
export fn encodeAcpRequest(alloc: std.mem.Allocator, id: i64, method: AcpMethod, params_json: &[]u8): ![]u8;
export fn encodeAcpResponse(alloc: std.mem.Allocator, id: i64, result_json: &[]u8): ![]u8;
export fn encodeAcpError(alloc: std.mem.Allocator, id: i64, code: i32, message: &[]u8): ![]u8;
export fn encodeAcpNotification(alloc: std.mem.Allocator, method: AcpMethod, params_json: &[]u8): ![]u8;
export class AcpSessionSlot {
    active: bool,
    cancelled: bool,
    id_buf: [MAX_SESSION_ID_LEN]u8,
    id_len: usize,
    cwd_buf: [MAX_SESSION_CWD_LEN]u8,
    cwd_len: usize,
    fn sessionId(): &[]u8;
    fn cwd(): &[]u8;
}

export fn copyFixed(dst: []u8, src: &[]u8): usize;
export class AcpSessionBridge {
    protocol_version: u32,
    initialized: bool,
    next_seq: u64,
    active_count: usize,
    sessions: [MAX_ACP_SESSIONS]AcpSessionSlot,
    fn init(): AcpSessionBridge;
    fn protocolVersion(): u32;
    fn isInitialized(): bool;
    fn activeSessionCount(): usize;
    fn findSessionIndex(session_id: &[]u8): usize?;
    fn hasSession(session_id: &[]u8): bool;
    fn createSession(_: auto, cwd: &[]u8): !&[]u8;
    fn cancelSession(_: auto, session_id: &[]u8): !void;
    fn isCancelled(session_id: &[]u8): bool;
    fn closeSession(_: auto, session_id: &[]u8): bool;
    fn handleFrame(_: auto, alloc: std.mem.Allocator, json: &[]u8): ![]u8;
}

