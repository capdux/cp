// Type definitions for CP

export enum IsNull {
    Yes,
    No
}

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

export class HstoreEntry {
    key: &[]u8,
    value: (&[]u8)?,
}

export class HstoreEntries {
    remaining_count: i32,
    cursor: ByteCursor,
    fn next(_: auto): !HstoreEntry?;
}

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

export class CompositeField {
    field_name: &[]u8,
    field_type_oid: Oid,
    fn name(): &[]u8;
    fn typeOid(): Oid;
}

export union Kind {
    Simple: void,
    Enum: &[]&[]u8,
    Pseudo: void,
    Array: Oid,
    Range: Oid,
    Multirange: Oid,
    Domain: Oid,
    Composite: &[]CompositeField,
    fn isSimple(): bool;
    fn isArray(): bool;
    fn isRange(): bool;
    fn isPseudo(): bool;
}

export class OtherType {
    name: &[]u8,
    oid: Oid,
    kind: Kind,
    schema: &[]u8,
}

export enum BuiltinType {
    Bool,
    Bytea,
    Char,
    Name,
    Int8,
    Int2,
    Int2Vector,
    Int4,
    Regproc,
    Text,
    Oid,
    Tid,
    Xid,
    Cid,
    OidVector,
    PgDdlCommand,
    Json,
    Xml,
    XmlArray,
    PgNodeTree,
    JsonArray,
    TableAmHandler,
    Xid8Array,
    IndexAmHandler,
    Point,
    Lseg,
    Path,
    Box,
    Polygon,
    Line,
    LineArray,
    Cidr,
    CidrArray,
    Float4,
    Float8,
    Unknown,
    Circle,
    CircleArray,
    Macaddr8,
    Macaddr8Array,
    Money,
    MoneyArray,
    Macaddr,
    Inet,
    BoolArray,
    ByteaArray,
    CharArray,
    NameArray,
    Int2Array,
    Int2VectorArray,
    Int4Array,
    RegprocArray,
    TextArray,
    TidArray,
    XidArray,
    CidArray,
    OidVectorArray,
    BpcharArray,
    VarcharArray,
    Int8Array,
    PointArray,
    LsegArray,
    PathArray,
    BoxArray,
    Float4Array,
    Float8Array,
    PolygonArray,
    OidArray,
    Aclitem,
    AclitemArray,
    MacaddrArray,
    InetArray,
    Bpchar,
    Varchar,
    Date,
    Time,
    Timestamp,
    TimestampArray,
    DateArray,
    TimeArray,
    Timestamptz,
    TimestamptzArray,
    Interval,
    IntervalArray,
    NumericArray,
    CstringArray,
    Timetz,
    TimetzArray,
    Bit,
    BitArray,
    Varbit,
    VarbitArray,
    Numeric,
    Refcursor,
    RefcursorArray,
    Regprocedure,
    Regoper,
    Regoperator,
    Regclass,
    Regtype,
    RegprocedureArray,
    RegoperArray,
    RegoperatorArray,
    RegclassArray,
    RegtypeArray,
    Record,
    Cstring,
    Any,
    Anyarray,
    Void,
    Trigger,
    LanguageHandler,
    Internal,
    Anyelement,
    RecordArray,
    Anynonarray,
    TxidSnapshotArray,
    Uuid,
    UuidArray,
    TxidSnapshot,
    FdwHandler,
    PgLsn,
    PgLsnArray,
    TsmHandler,
    PgNdistinct,
    PgDependencies,
    Anyenum,
    TsVector,
    Tsquery,
    GtsVector,
    TsVectorArray,
    GtsVectorArray,
    TsqueryArray,
    Regconfig,
    RegconfigArray,
    Regdictionary,
    RegdictionaryArray,
    Jsonb,
    JsonbArray,
    AnyRange,
    EventTrigger,
    Int4Range,
    Int4RangeArray,
    NumRange,
    NumRangeArray,
    TsRange,
    TsRangeArray,
    TstzRange,
    TstzRangeArray,
    DateRange,
    DateRangeArray,
    Int8Range,
    Int8RangeArray,
    Jsonpath,
    JsonpathArray,
    Regnamespace,
    RegnamespaceArray,
    Regrole,
    RegroleArray,
    Regcollation,
    RegcollationArray,
    Int4multiRange,
    NummultiRange,
    TsmultiRange,
    TstzmultiRange,
    DatemultiRange,
    Int8multiRange,
    AnymultiRange,
    AnycompatiblemultiRange,
    PgBrinBloomSummary,
    PgBrinMinmaxMultiSummary,
    PgMcvList,
    PgSnapshot,
    PgSnapshotArray,
    Xid8,
    Anycompatible,
    Anycompatiblearray,
    Anycompatiblenonarray,
    AnycompatibleRange,
    Int4multiRangeArray,
    NummultiRangeArray,
    TsmultiRangeArray,
    TstzmultiRangeArray,
    DatemultiRangeArray,
    Int8multiRangeArray
}

export fn builtinFromOid(oid: Oid): BuiltinType?;
export fn builtinOid(bt: BuiltinType): Oid;
export fn builtinName(bt: BuiltinType): &[]u8;
export fn builtinKind(bt: BuiltinType): Kind;
export union TypeInner {
    Builtin: BuiltinType,
    Custom: OtherType,
}

export class Type {
    inner: TypeInner,
    fn new(name_val: &[]u8, oid_val: Oid, kind_val: Kind, schema_val: &[]u8): Type;
    fn fromOid(oid_val: Oid): Type?;
    fn oid(): Oid;
    fn name(): &[]u8;
    fn schema(): &[]u8;
    fn kind(): Kind;
    fn eql(other: Type): bool;
}

export enum Format {
    Text,
    Binary
}

export class WasNull {
    fn message(): &[]u8;
}

export class WrongType {
    postgres: Type,
    target: &[]u8,
    fn new(pg_ty: Type, target_name: &[]u8): WrongType;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn acceptsBool(ty: Type): bool;
export fn acceptsBytea(ty: Type): bool;
export fn acceptsChar(ty: Type): bool;
export fn acceptsInt2(ty: Type): bool;
export fn acceptsInt4(ty: Type): bool;
export fn acceptsOid(ty: Type): bool;
export fn acceptsInt8(ty: Type): bool;
export fn acceptsFloat4(ty: Type): bool;
export fn acceptsFloat8(ty: Type): bool;
export fn acceptsText(ty: Type): bool;
export fn acceptsHstore(ty: Type): bool;
export fn acceptsTimestamp(ty: Type): bool;
export fn acceptsDate(ty: Type): bool;
export fn acceptsTime(ty: Type): bool;
export fn acceptsInet(ty: Type): bool;
export fn acceptsUuid(ty: Type): bool;
export fn acceptsMacaddr(ty: Type): bool;
export fn acceptsJson(ty: Type): bool;
export fn acceptsVarbit(ty: Type): bool;
export fn boolFromSqlChecked(ty: Type, raw: (&[]u8)?): !bool;
export fn boolToSqlChecked(v: bool, ty: Type, out: &mut ByteBuf): !IsNull;
export fn byteaFromSqlChecked(ty: Type, raw: (&[]u8)?): !&[]u8;
export fn byteaToSqlChecked(v: &[]u8, ty: Type, out: &mut ByteBuf): !IsNull;
export fn charFromSqlChecked(ty: Type, raw: (&[]u8)?): !i8;
export fn charToSqlChecked(v: i8, ty: Type, out: &mut ByteBuf): !IsNull;
export fn int2FromSqlChecked(ty: Type, raw: (&[]u8)?): !i16;
export fn int2ToSqlChecked(v: i16, ty: Type, out: &mut ByteBuf): !IsNull;
export fn int4FromSqlChecked(ty: Type, raw: (&[]u8)?): !i32;
export fn int4ToSqlChecked(v: i32, ty: Type, out: &mut ByteBuf): !IsNull;
export fn oidFromSqlChecked(ty: Type, raw: (&[]u8)?): !Oid;
export fn oidToSqlChecked(v: Oid, ty: Type, out: &mut ByteBuf): !IsNull;
export fn int8FromSqlChecked(ty: Type, raw: (&[]u8)?): !i64;
export fn int8ToSqlChecked(v: i64, ty: Type, out: &mut ByteBuf): !IsNull;
export fn float4FromSqlChecked(ty: Type, raw: (&[]u8)?): !f32;
export fn float4ToSqlChecked(v: f32, ty: Type, out: &mut ByteBuf): !IsNull;
export fn float8FromSqlChecked(ty: Type, raw: (&[]u8)?): !f64;
export fn float8ToSqlChecked(v: f64, ty: Type, out: &mut ByteBuf): !IsNull;
export fn textFromSqlChecked(ty: Type, raw: (&[]u8)?): !&[]u8;
export fn textToSqlChecked(v: &[]u8, ty: Type, out: &mut ByteBuf): !IsNull;
export class SystemTime {
    unix_secs: i64,
    subsec_nanos: u32,
    fn fromUnix(secs: i64, nanos: u32): SystemTime;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !SystemTime;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
    fn eql(other: SystemTime): bool;
}

export fn int4ArrayToSql(alloc: std.mem.Allocator, values: &[]i32, ty: Type, out: &mut ByteBuf): !IsNull;
export fn int4ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]i32;
export fn int8ArrayToSql(alloc: std.mem.Allocator, values: &[]i64, ty: Type, out: &mut ByteBuf): !IsNull;
export fn int8ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]i64;
export fn textArrayToSql(alloc: std.mem.Allocator, values: &[]&[]u8, ty: Type, out: &mut ByteBuf): !IsNull;
export fn textArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]&[]u8;
export fn readBeI32(cursor: &mut ByteCursor): !i32;
export class CompositeValue {
    type_oid: Oid,
    raw: (&[]u8)?,
}

export fn readCompositeField(cursor: &mut ByteCursor): !CompositeValue;
export fn writeCompositeRecord(fields: &[]CompositeValue, out: &mut ByteBuf): !void;
export union SqlValue {
    Null: void,
    Bool: bool,
    Char: i8,
    Int2: i16,
    Int4: i32,
    Oid: Oid,
    Int8: i64,
    Float4: f32,
    Float8: f64,
    Text: &[]u8,
    Bytea: &[]u8,
    Timestamp: i64,
    Date: i32,
    Time: i64,
    Uuid: [16]u8,
    Macaddr: [6]u8,
    Inet: Inet,
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
    fn fromSql(ty: Type, raw: (&[]u8)?): !SqlValue;
}

export class PgLsn {
    raw: u64,
    fn fromU64(v: u64): PgLsn;
    fn toU64(): u64;
    fn fromStr(lsn_str: &[]u8): !PgLsn;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: PgLsn): bool;
    fn cmp(other: PgLsn): i8;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !PgLsn;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export union SpecialDate {
    PosInfinity: void,
    NegInfinity: void,
    Value: i32,
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !SpecialDate;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
    fn eql(other: SpecialDate): bool;
}

export union SpecialTimestamp {
    PosInfinity: void,
    NegInfinity: void,
    Value: i64,
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !SpecialTimestamp;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
    fn eql(other: SpecialTimestamp): bool;
}

export fn isLeapYear(year: i32): bool;
export fn daysInMonth(year: i32, month: u8): u8;
export fn daysFromCivil(year_in: i32, month: u8, day: u8): i64;
export class NaiveDate {
    year: i32,
    month: u8,
    day: u8,
    fn fromYmd(year: i32, month: u8, day: u8): !NaiveDate;
    fn fromUnixDays(z_in: i64): NaiveDate;
    fn fromPgDays(pg_days: i32): NaiveDate;
    fn toPgDays(): !i32;
    fn formatIsoAlloc(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: NaiveDate): bool;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !NaiveDate;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class NaiveTime {
    hour: u8,
    minute: u8,
    second: u8,
    microsecond: u32,
    fn fromHmsMicro(hour: u8, minute: u8, second: u8, micro: u32): !NaiveTime;
    fn fromPgMicros(micros: i64): !NaiveTime;
    fn toPgMicros(): i64;
    fn formatIsoAlloc(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: NaiveTime): bool;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !NaiveTime;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class NaiveDateTime {
    date: NaiveDate,
    time: NaiveTime,
    fn new(date: NaiveDate, time: NaiveTime): NaiveDateTime;
    fn fromPgMicros(pg_micros: i64): !NaiveDateTime;
    fn toPgMicros(): !i64;
    fn eql(other: NaiveDateTime): bool;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !NaiveDateTime;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class DateTimeUtc {
    unix_secs: i64,
    subsec_micros: u32,
    fn fromUnix(secs: i64, micros: u32): !DateTimeUtc;
    fn fromPgMicros(pg_micros: i64): !DateTimeUtc;
    fn toPgMicros(): i64;
    fn toNaiveDateTime(): !NaiveDateTime;
    fn eql(other: DateTimeUtc): bool;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !DateTimeUtc;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class OffsetDateTime {
    utc: DateTimeUtc,
    offset_secs: i32,
    fn fromUtc(utc: DateTimeUtc, offset_secs: i32): OffsetDateTime;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !OffsetDateTime;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class Uuid {
    bytes: [16]u8,
    fn fromBytes(b: [16]u8): Uuid;
    fn asBytes(): [16]u8;
    fn parse(s: &[]u8): !Uuid;
    fn formatHyphenated(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: Uuid): bool;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !Uuid;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class JsonValue {
    raw_json: &[]u8,
    fn new(json_str: &[]u8): JsonValue;
    fn asStr(): &[]u8;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !JsonValue;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class IpInet {
    addr: IpAddr,
    prefix_len: u8,
    fn newV4(octets: [4]u8, prefix_len: u8): !IpInet;
    fn newV6(octets: [16]u8, prefix_len: u8): !IpInet;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !IpInet;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class IpCidr {
    addr: IpAddr,
    prefix_len: u8,
    fn new(addr: IpAddr, prefix_len: u8): !IpCidr;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !IpCidr;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class GeoPoint {
    x: f64,
    y: f64,
    fn new(x: f64, y: f64): GeoPoint;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !GeoPoint;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class GeoRect {
    min: GeoPoint,
    max: GeoPoint,
    fn new(p1: GeoPoint, p2: GeoPoint): GeoRect;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !GeoRect;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class GeoLineString {
    points: std.ArrayList(GeoPoint),
    closed: bool,
    fn new(closed: bool): GeoLineString;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn accepts(ty: Type): bool;
    fn fromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): !GeoLineString;
    fn toSql(alloc: std.mem.Allocator, ty: Type, out: &mut ByteBuf): !IsNull;
}

export class MacAddress {
    bytes: [6]u8,
    fn new(b: [6]u8): MacAddress;
    fn formatColon(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: MacAddress): bool;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !MacAddress;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class BitVec {
    alloc: std.mem.Allocator,
    bit_len: usize,
    data: std.ArrayList(u8),
    fn fromBytes(alloc: std.mem.Allocator, bit_len: usize, bytes: &[]u8): !BitVec;
    fn deinit(_: auto);
    fn len(): usize;
    fn get(idx: usize): bool?;
    fn accepts(ty: Type): bool;
    fn fromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): !BitVec;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export class SmolStr {
    inline_buf: [24]u8,
    heap_buf: ([]u8)?,
    length: usize,
    fn new(alloc: std.mem.Allocator, s: &[]u8): !SmolStr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asStr(): &[]u8;
    fn isInline(): bool;
    fn accepts(ty: Type): bool;
    fn fromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): !SmolStr;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export fn boolArrayToSql(alloc: std.mem.Allocator, values: &[]bool, ty: Type, out: &mut ByteBuf): !IsNull;
export fn boolArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]bool;
export fn int2ArrayToSql(alloc: std.mem.Allocator, values: &[]i16, ty: Type, out: &mut ByteBuf): !IsNull;
export fn int2ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]i16;
export fn oidArrayToSql(alloc: std.mem.Allocator, values: &[]Oid, ty: Type, out: &mut ByteBuf): !IsNull;
export fn oidArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]Oid;
export fn float4ArrayToSql(alloc: std.mem.Allocator, values: &[]f32, ty: Type, out: &mut ByteBuf): !IsNull;
export fn float4ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]f32;
export fn float8ArrayToSql(alloc: std.mem.Allocator, values: &[]f64, ty: Type, out: &mut ByteBuf): !IsNull;
export fn float8ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]f64;
export fn byteaArrayToSql(alloc: std.mem.Allocator, values: &[]&[]u8, ty: Type, out: &mut ByteBuf): !IsNull;
export fn byteaArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]&[]u8;
export fn uuidArrayToSql(alloc: std.mem.Allocator, values: &[][16]u8, ty: Type, out: &mut ByteBuf): !IsNull;
export fn uuidArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![][16]u8;
export fn optInt4ArrayToSql(alloc: std.mem.Allocator, values: &[]i32?, ty: Type, out: &mut ByteBuf): !IsNull;
export fn optInt4ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]i32?;
export fn optTextArrayToSql(alloc: std.mem.Allocator, values: &[](&[]u8)?, ty: Type, out: &mut ByteBuf): !IsNull;
export fn optTextArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![](&[]u8)?;
export union BoundI32 {
    Inclusive: i32,
    Exclusive: i32,
    Unbounded: void,
}

export union BoundI64 {
    Inclusive: i64,
    Exclusive: i64,
    Unbounded: void,
}

export union Int4Range {
    Empty: void,
    Nonempty: struct {
        lower: BoundI32,
        upper: BoundI32,
    },
    fn empty(): Int4Range;
    fn closedOpen(lo: i32, hi: i32): Int4Range;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !Int4Range;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export union Int8Range {
    Empty: void,
    Nonempty: struct {
        lower: BoundI64,
        upper: BoundI64,
    },
    fn empty(): Int8Range;
    fn closedOpen(lo: i64, hi: i64): Int8Range;
    fn accepts(ty: Type): bool;
    fn fromSql(ty: Type, raw: &[]u8): !Int8Range;
    fn toSql(ty: Type, out: &mut ByteBuf): !IsNull;
}

export fn int4MultirangeToSql(alloc: std.mem.Allocator, ranges: &[]Int4Range, ty: Type, out: &mut ByteBuf): !IsNull;
export fn int4MultirangeFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]Int4Range;
export fn int8MultirangeToSql(alloc: std.mem.Allocator, ranges: &[]Int8Range, ty: Type, out: &mut ByteBuf): !IsNull;
export fn int8MultirangeFromSql(alloc: std.mem.Allocator, ty: Type, raw: &[]u8): ![]Int8Range;
