// Type definitions for CP

export enum IsNull {
    Yes,
    No
}

export fn fromUsizeI16(x: usize): !i16;
export fn fromUsizeU16(x: usize): !u16;
export fn fromUsizeI32(x: usize): !i32;
export fn writeLowerHex(dst: []u8, src: &[]u8): &[]u8;
export class ByteBuf {
    alloc: std.mem.Allocator,
    data: std.ArrayList(u8),
    fn new(alloc: std.mem.Allocator): ByteBuf;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize): !ByteBuf;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
    fn toOwnedSlice(_: auto): ![]u8;
    fn putU8(_: auto, v: u8): !void;
    fn putI8(_: auto, v: i8): !void;
    fn putU16(_: auto, v: u16): !void;
    fn putI16(_: auto, v: i16): !void;
    fn putU32(_: auto, v: u32): !void;
    fn putI32(_: auto, v: i32): !void;
    fn putU64(_: auto, v: u64): !void;
    fn putI64(_: auto, v: i64): !void;
    fn putF32(_: auto, v: f32): !void;
    fn putF64(_: auto, v: f64): !void;
    fn putSlice(_: auto, slice: &[]u8): !void;
    fn putCstr(_: auto, s: &[]u8): !void;
    fn writeI32At(_: auto, offset: usize, v: i32);
    fn beginLengthPrefixed(_: auto): !usize;
    fn finishMessageLength(_: auto, base: usize): !void;
    fn finishNullable(_: auto, base: usize, is_null: IsNull): !void;
}

export class ByteCursor {
    slice: &[]u8,
    pos: usize,
    fn new(slice: &[]u8): ByteCursor;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn rest(): &[]u8;
    fn readU8(_: auto): !u8;
    fn readI8(_: auto): !i8;
    fn readU16(_: auto): !u16;
    fn readI16(_: auto): !i16;
    fn readU32(_: auto): !u32;
    fn readI32(_: auto): !i32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readF32(_: auto): !f32;
    fn readF64(_: auto): !f64;
    fn readBytes(_: auto, n: usize): !&[]u8;
    fn readCstr(_: auto): !&[]u8;
}

export fn escapeLiteral(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn escapeIdentifier(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn md5Hash(alloc: std.mem.Allocator, password: &[]u8, username: &[]u8, salt: [4]u8): ![]u8;
export fn sha256(data: &[]u8): [SHA256_LEN]u8;
export fn hmacSha256(key: &[]u8, msg: &[]u8): [SHA256_LEN]u8;
export fn scramHi(password: &[]u8, salt: &[]u8, iterations: u32): [SHA256_LEN]u8;
export fn passwordMd5(alloc: std.mem.Allocator, password: &[]u8, username: &[]u8): ![]u8;
export fn passwordScramSha256Salt(alloc: std.mem.Allocator, password: &[]u8, salt: [SCRAM_DEFAULT_SALT_LEN]u8): ![]u8;
export fn passwordScramSha256(alloc: std.mem.Allocator, password: &[]u8, seed: u64): ![]u8;
export union ChannelBinding {
    Unsupported: void,
    Unrequested: void,
    TlsServerEndPoint: &[]u8,
    fn unsupported(): ChannelBinding;
    fn unrequested(): ChannelBinding;
    fn tlsServerEndPoint(data: &[]u8): ChannelBinding;
    fn gs2Header(): &[]u8;
}

export fn saslPrep(alloc: std.mem.Allocator, password: &[]u8): ![]u8;
export enum ScramState {
    ClientFirst,
    ClientFinal,
    ServerFinal,
    Finished
}

export class ScramSha256 {
    alloc: std.mem.Allocator,
    password: []u8,
    channel_binding_kind: u8,
    channel_binding_data: []u8,
    nonce: []u8,
    client_first_bare: []u8,
    current_message: []u8,
    expected_server_sig: [SHA256_LEN]u8,
    state: ScramState,
    fn newWithNonce(alloc: std.mem.Allocator, password: &[]u8, channel_binding: ChannelBinding, nonce: &[]u8): !ScramSha256;
    fn new(alloc: std.mem.Allocator, password: &[]u8, channel_binding: ChannelBinding, seed: u64): !ScramSha256;
    fn deinit(_: auto);
    fn message(): &[]u8;
    fn update(_: auto, server_first: &[]u8): !void;
    fn finish(_: auto, server_final: &[]u8): !void;
}

export class StartupParam {
    key: &[]u8,
    value: &[]u8,
}

export class BindParam {
    data: (&[]u8)?,
    fn some(bytes: &[]u8): BindParam;
    fn nullVal(): BindParam;
}

export fn bind(portal: &[]u8, statement: &[]u8, param_formats: &[]i16, params: &[]BindParam, result_formats: &[]i16, buf: &mut ByteBuf): !void;
export fn cancelRequest(process_id: i32, secret_key: i32, buf: &mut ByteBuf): !void;
export fn close(variant: u8, name: &[]u8, buf: &mut ByteBuf): !void;
export class CopyData {
    header: [5]u8,
    payload: &[]u8,
    fn new(payload: &[]u8): !CopyData;
    fn writeTo(buf: &mut ByteBuf): !void;
}

export fn copyDone(buf: &mut ByteBuf): !void;
export fn copyFail(message: &[]u8, buf: &mut ByteBuf): !void;
export fn describe(variant: u8, name: &[]u8, buf: &mut ByteBuf): !void;
export fn execute(portal: &[]u8, max_rows: i32, buf: &mut ByteBuf): !void;
export fn parse(name: &[]u8, query_str: &[]u8, param_types: &[]Oid, buf: &mut ByteBuf): !void;
export fn passwordMessage(password: &[]u8, buf: &mut ByteBuf): !void;
export fn query(query_str: &[]u8, buf: &mut ByteBuf): !void;
export fn saslInitialResponse(mechanism: &[]u8, data: &[]u8, buf: &mut ByteBuf): !void;
export fn saslResponse(data: &[]u8, buf: &mut ByteBuf): !void;
export fn sslRequest(buf: &mut ByteBuf): !void;
export fn startupMessage(parameters: &[]StartupParam, buf: &mut ByteBuf): !void;
export fn flush(buf: &mut ByteBuf): !void;
export fn sync(buf: &mut ByteBuf): !void;
export fn terminate(buf: &mut ByteBuf): !void;
export class Header {
    msg_tag: u8,
    msg_len: i32,
    fn parse(buf: &[]u8): !Header?;
    fn tag(): u8;
    fn len(): i32;
}

export class ByteRange {
    start: usize,
    end: usize,
}

export class AuthenticationMd5PasswordBody {
    salt_bytes: [4]u8,
    fn salt(): [4]u8;
}

export class AuthenticationGssContinueBody {
    raw: &[]u8,
    fn data(): &[]u8;
}

export class SaslMechanisms {
    slice: &[]u8,
    pos: usize,
    fn next(_: auto): !(&[]u8)?;
}

export class AuthenticationSaslBody {
    raw: &[]u8,
    fn mechanisms(): SaslMechanisms;
}

export class AuthenticationSaslContinueBody {
    raw: &[]u8,
    fn data(): &[]u8;
}

export class AuthenticationSaslFinalBody {
    raw: &[]u8,
    fn data(): &[]u8;
}

export class BackendKeyDataBody {
    pid: i32,
    key: i32,
    fn processId(): i32;
    fn secretKey(): i32;
}

export class CommandCompleteBody {
    tag_str: &[]u8,
    fn tag(): &[]u8;
}

export class CopyDataBody {
    raw: &[]u8,
    fn data(): &[]u8;
}

export class ColumnFormats {
    cursor: ByteCursor,
    remaining_count: u16,
    fn next(_: auto): !u16?;
}

export class CopyInResponseBody {
    fmt: u8,
    num_cols: u16,
    raw_formats: &[]u8,
    fn format(): u8;
    fn columnFormats(): ColumnFormats;
}

export class CopyOutResponseBody {
    fmt: u8,
    num_cols: u16,
    raw_formats: &[]u8,
    fn format(): u8;
    fn columnFormats(): ColumnFormats;
}

export class DataRowRanges {
    raw: &[]u8,
    pos: usize,
    remaining_cols: u16,
    fn next(_: auto): !ByteRange??;
}

export class DataRowBody {
    raw: &[]u8,
    num_cols: u16,
    fn ranges(): DataRowRanges;
    fn buffer(): &[]u8;
}

export class ErrorField {
    field_type: u8,
    field_value: &[]u8,
    fn typeByte(): u8;
    fn value(): &[]u8;
}

export class ErrorFields {
    cursor: ByteCursor,
    fn next(_: auto): !ErrorField?;
}

export class ErrorResponseBody {
    raw: &[]u8,
    fn fields(): ErrorFields;
}

export class NoticeResponseBody {
    raw: &[]u8,
    fn fields(): ErrorFields;
}

export class NotificationResponseBody {
    pid: i32,
    chan: &[]u8,
    msg: &[]u8,
    fn processId(): i32;
    fn channel(): &[]u8;
    fn message(): &[]u8;
}

export class Parameters {
    cursor: ByteCursor,
    remaining_count: u16,
    fn next(_: auto): !Oid?;
}

export class ParameterDescriptionBody {
    raw: &[]u8,
    num_params: u16,
    fn parameters(): Parameters;
}

export class ParameterStatusBody {
    param_name: &[]u8,
    param_value: &[]u8,
    fn name(): &[]u8;
    fn value(): &[]u8;
}

export class ReadyForQueryBody {
    tx_status: u8,
    fn status(): u8;
}

export class Field {
    col_name: &[]u8,
    table_oid_val: Oid,
    column_id_val: i16,
    type_oid_val: Oid,
    type_size_val: i16,
    type_modifier_val: i32,
    format_val: i16,
    fn name(): &[]u8;
    fn tableOid(): Oid;
    fn columnId(): i16;
    fn typeOid(): Oid;
    fn typeSize(): i16;
    fn typeModifier(): i32;
    fn format(): i16;
}

export class Fields {
    cursor: ByteCursor,
    remaining_fields: u16,
    fn next(_: auto): !Field?;
}

export class RowDescriptionBody {
    raw: &[]u8,
    num_fields: u16,
    fn fields(): Fields;
}

export union Message {
    AuthenticationOk: void,
    AuthenticationKerberosV5: void,
    AuthenticationCleartextPassword: void,
    AuthenticationMd5Password: AuthenticationMd5PasswordBody,
    AuthenticationScmCredential: void,
    AuthenticationGss: void,
    AuthenticationSspi: void,
    AuthenticationGssContinue: AuthenticationGssContinueBody,
    AuthenticationSasl: AuthenticationSaslBody,
    AuthenticationSaslContinue: AuthenticationSaslContinueBody,
    AuthenticationSaslFinal: AuthenticationSaslFinalBody,
    BackendKeyData: BackendKeyDataBody,
    BindComplete: void,
    CloseComplete: void,
    CommandComplete: CommandCompleteBody,
    CopyData: CopyDataBody,
    CopyDone: void,
    CopyInResponse: CopyInResponseBody,
    CopyOutResponse: CopyOutResponseBody,
    DataRow: DataRowBody,
    EmptyQueryResponse: void,
    ErrorResponse: ErrorResponseBody,
    NoData: void,
    NoticeResponse: NoticeResponseBody,
    NotificationResponse: NotificationResponseBody,
    ParameterDescription: ParameterDescriptionBody,
    ParameterStatus: ParameterStatusBody,
    ParseComplete: void,
    PortalSuspended: void,
    ReadyForQuery: ReadyForQueryBody,
    RowDescription: RowDescriptionBody,
}

export class ParsedMessage {
    message: Message,
    consumed: usize,
}

export fn parseMessage(buf: &[]u8): !ParsedMessage?;
export fn boolToSql(v: bool, buf: &mut ByteBuf): !void;
export fn boolFromSql(buf: &[]u8): !bool;
export fn byteaToSql(v: &[]u8, buf: &mut ByteBuf): !void;
export fn byteaFromSql(buf: &[]u8): &[]u8;
export fn textToSql(v: &[]u8, buf: &mut ByteBuf): !void;
export fn textFromSql(buf: &[]u8): !&[]u8;
export fn charToSql(v: i8, buf: &mut ByteBuf): !void;
export fn charFromSql(buf: &[]u8): !i8;
export fn int2ToSql(v: i16, buf: &mut ByteBuf): !void;
export fn int2FromSql(buf: &[]u8): !i16;
export fn int4ToSql(v: i32, buf: &mut ByteBuf): !void;
export fn int4FromSql(buf: &[]u8): !i32;
export fn oidToSql(v: Oid, buf: &mut ByteBuf): !void;
export fn oidFromSql(buf: &[]u8): !Oid;
export fn int8ToSql(v: i64, buf: &mut ByteBuf): !void;
export fn int8FromSql(buf: &[]u8): !i64;
export fn lsnToSql(v: Lsn, buf: &mut ByteBuf): !void;
export fn lsnFromSql(buf: &[]u8): !Lsn;
export fn float4ToSql(v: f32, buf: &mut ByteBuf): !void;
export fn float4FromSql(buf: &[]u8): !f32;
export fn float8ToSql(v: f64, buf: &mut ByteBuf): !void;
export fn float8FromSql(buf: &[]u8): !f64;
export fn timestampToSql(v: i64, buf: &mut ByteBuf): !void;
export fn timestampFromSql(buf: &[]u8): !i64;
export fn dateToSql(v: i32, buf: &mut ByteBuf): !void;
export fn dateFromSql(buf: &[]u8): !i32;
export fn timeToSql(v: i64, buf: &mut ByteBuf): !void;
export fn timeFromSql(buf: &[]u8): !i64;
export fn macaddrToSql(v: [6]u8, buf: &mut ByteBuf): !void;
export fn macaddrFromSql(buf: &[]u8): ![6]u8;
export fn uuidToSql(v: [16]u8, buf: &mut ByteBuf): !void;
export fn uuidFromSql(buf: &[]u8): ![16]u8;
export class HstoreEntry {
    key: &[]u8,
    value: (&[]u8)?,
}

export fn hstoreToSql(entries: &[]HstoreEntry, buf: &mut ByteBuf): !void;
export class HstoreEntries {
    remaining_count: i32,
    cursor: ByteCursor,
    fn next(_: auto): !HstoreEntry?;
}

export fn hstoreFromSql(buf: &[]u8): !HstoreEntries;
export class Varbit {
    num_bits: usize,
    raw_bytes: &[]u8,
    fn len(): usize;
    fn isEmpty(): bool;
    fn bytes(): &[]u8;
}

export fn varbitToSql(bit_len: usize, bytes: &[]u8, buf: &mut ByteBuf): !void;
export fn varbitFromSql(buf: &[]u8): !Varbit;
export class ArrayDimension {
    len: i32,
    lower_bound: i32,
}

export class ArrayDimensions {
    cursor: ByteCursor,
    fn next(_: auto): !ArrayDimension?;
}

export class ArrayValues {
    cursor: ByteCursor,
    fn next(_: auto): !(&[]u8)??;
}

export class Array {
    dims_raw: &[]u8,
    vals_raw: &[]u8,
    elem_type: Oid,
    has_nulls_flag: bool,
    fn elementType(): Oid;
    fn hasNulls(): bool;
    fn dimensions(): ArrayDimensions;
    fn values(): ArrayValues;
}

export fn arrayToSql(element_type: Oid, dimensions: &[]ArrayDimension, elements: &[](&[]u8)?, buf: &mut ByteBuf): !void;
export fn arrayFromSql(buf: &[]u8): !Array;
export union RangeBound {
    Inclusive: &[]u8,
    Exclusive: &[]u8,
    Unbounded: void,
}

export union Range {
    Empty: void,
    Nonempty: struct {
        lower: RangeBound,
        upper: RangeBound,
    },
}

export fn emptyRangeToSql(buf: &mut ByteBuf): !void;
export fn rangeToSql(lower: RangeBound, upper: RangeBound, buf: &mut ByteBuf): !void;
export fn rangeFromSql(buf: &[]u8): !Range;
export class Point {
    x_val: f64,
    y_val: f64,
    fn x(): f64;
    fn y(): f64;
}

export fn pointToSql(x: f64, y: f64, buf: &mut ByteBuf): !void;
export fn pointFromSql(buf: &[]u8): !Point;
export class PgBox {
    upper_right_val: Point,
    lower_left_val: Point,
    fn upperRight(): Point;
    fn lowerLeft(): Point;
}

export fn boxToSql(x1: f64, y1: f64, x2: f64, y2: f64, buf: &mut ByteBuf): !void;
export fn boxFromSql(buf: &[]u8): !PgBox;
export class PathPoints {
    cursor: ByteCursor,
    remaining_pts: i32,
    fn next(_: auto): !Point?;
}

export class Path {
    closed_flag: bool,
    num_points: i32,
    raw_points: &[]u8,
    fn closed(): bool;
    fn points(): PathPoints;
}

export fn pathToSql(closed: bool, pts: &[]Point, buf: &mut ByteBuf): !void;
export fn pathFromSql(buf: &[]u8): !Path;
export union IpAddr {
    V4: [4]u8,
    V6: [16]u8,
}

export class Inet {
    addr_val: IpAddr,
    netmask_val: u8,
    fn addr(): IpAddr;
    fn netmask(): u8;
}

export fn inetToSql(addr: IpAddr, netmask: u8, buf: &mut ByteBuf): !void;
export fn inetFromSql(buf: &[]u8): !Inet;
export fn ltreeToSql(v: &[]u8, buf: &mut ByteBuf): !void;
export fn ltreeFromSql(buf: &[]u8): !&[]u8;
export fn lqueryToSql(v: &[]u8, buf: &mut ByteBuf): !void;
export fn lqueryFromSql(buf: &[]u8): !&[]u8;
export fn ltxtqueryToSql(v: &[]u8, buf: &mut ByteBuf): !void;
export fn ltxtqueryFromSql(buf: &[]u8): !&[]u8;
