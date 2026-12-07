// Auto-translated 1:1 from crates.io/postgres-types@0.2.15 src/type_gen.rs.
// Complete catalog of all 185 PostgreSQL built-in OIDs, names, kinds, and Type constants.
const std = @import("std");
import { Oid } from "../../postgres-protocol/src/index.cp";

/// Information about a field of a PostgreSQL composite type.
pub struct CompositeField {
    pub field_name: []const u8,
    pub field_type_oid: Oid,

    pub fn name(): []const u8 { return _.field_name; }
    pub fn typeOid(): Oid { return _.field_type_oid; }
}

/// Represents the kind of a PostgreSQL type, mirroring `postgres_types::Kind`.
pub union Kind {
    Simple: void,
    Enum: []const []const u8,
    Pseudo: void,
    Array: Oid,
    Range: Oid,
    Multirange: Oid,
    Domain: Oid,
    Composite: []const CompositeField,

    pub fn isSimple(): bool { return switch (_.*) { .Simple => true, else => false }; }
    pub fn isArray(): bool { return switch (_.*) { .Array => true, else => false }; }
    pub fn isRange(): bool { return switch (_.*) { .Range => true, else => false }; }
    pub fn isPseudo(): bool { return switch (_.*) { .Pseudo => true, else => false }; }
}

/// Custom (non-built-in) PostgreSQL type metadata, mirroring `postgres_types::Other`.
pub struct OtherType {
    pub name: []const u8,
    pub oid: Oid,
    pub kind: Kind,
    pub schema: []const u8,
}

/// Built-in PostgreSQL type discriminator enum (all 185 pg_catalog types).
pub enum BuiltinType {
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
    Int8multiRangeArray,
}

/// Looks up a built-in PostgreSQL type by its OID.
pub fn builtinFromOid(oid: Oid): BuiltinType? {
    return switch (oid) {
        16 => BuiltinType.Bool,
        17 => BuiltinType.Bytea,
        18 => BuiltinType.Char,
        19 => BuiltinType.Name,
        20 => BuiltinType.Int8,
        21 => BuiltinType.Int2,
        22 => BuiltinType.Int2Vector,
        23 => BuiltinType.Int4,
        24 => BuiltinType.Regproc,
        25 => BuiltinType.Text,
        26 => BuiltinType.Oid,
        27 => BuiltinType.Tid,
        28 => BuiltinType.Xid,
        29 => BuiltinType.Cid,
        30 => BuiltinType.OidVector,
        32 => BuiltinType.PgDdlCommand,
        114 => BuiltinType.Json,
        142 => BuiltinType.Xml,
        143 => BuiltinType.XmlArray,
        194 => BuiltinType.PgNodeTree,
        199 => BuiltinType.JsonArray,
        269 => BuiltinType.TableAmHandler,
        271 => BuiltinType.Xid8Array,
        325 => BuiltinType.IndexAmHandler,
        600 => BuiltinType.Point,
        601 => BuiltinType.Lseg,
        602 => BuiltinType.Path,
        603 => BuiltinType.Box,
        604 => BuiltinType.Polygon,
        628 => BuiltinType.Line,
        629 => BuiltinType.LineArray,
        650 => BuiltinType.Cidr,
        651 => BuiltinType.CidrArray,
        700 => BuiltinType.Float4,
        701 => BuiltinType.Float8,
        705 => BuiltinType.Unknown,
        718 => BuiltinType.Circle,
        719 => BuiltinType.CircleArray,
        774 => BuiltinType.Macaddr8,
        775 => BuiltinType.Macaddr8Array,
        790 => BuiltinType.Money,
        791 => BuiltinType.MoneyArray,
        829 => BuiltinType.Macaddr,
        869 => BuiltinType.Inet,
        1000 => BuiltinType.BoolArray,
        1001 => BuiltinType.ByteaArray,
        1002 => BuiltinType.CharArray,
        1003 => BuiltinType.NameArray,
        1005 => BuiltinType.Int2Array,
        1006 => BuiltinType.Int2VectorArray,
        1007 => BuiltinType.Int4Array,
        1008 => BuiltinType.RegprocArray,
        1009 => BuiltinType.TextArray,
        1010 => BuiltinType.TidArray,
        1011 => BuiltinType.XidArray,
        1012 => BuiltinType.CidArray,
        1013 => BuiltinType.OidVectorArray,
        1014 => BuiltinType.BpcharArray,
        1015 => BuiltinType.VarcharArray,
        1016 => BuiltinType.Int8Array,
        1017 => BuiltinType.PointArray,
        1018 => BuiltinType.LsegArray,
        1019 => BuiltinType.PathArray,
        1020 => BuiltinType.BoxArray,
        1021 => BuiltinType.Float4Array,
        1022 => BuiltinType.Float8Array,
        1027 => BuiltinType.PolygonArray,
        1028 => BuiltinType.OidArray,
        1033 => BuiltinType.Aclitem,
        1034 => BuiltinType.AclitemArray,
        1040 => BuiltinType.MacaddrArray,
        1041 => BuiltinType.InetArray,
        1042 => BuiltinType.Bpchar,
        1043 => BuiltinType.Varchar,
        1082 => BuiltinType.Date,
        1083 => BuiltinType.Time,
        1114 => BuiltinType.Timestamp,
        1115 => BuiltinType.TimestampArray,
        1182 => BuiltinType.DateArray,
        1183 => BuiltinType.TimeArray,
        1184 => BuiltinType.Timestamptz,
        1185 => BuiltinType.TimestamptzArray,
        1186 => BuiltinType.Interval,
        1187 => BuiltinType.IntervalArray,
        1231 => BuiltinType.NumericArray,
        1263 => BuiltinType.CstringArray,
        1266 => BuiltinType.Timetz,
        1270 => BuiltinType.TimetzArray,
        1560 => BuiltinType.Bit,
        1561 => BuiltinType.BitArray,
        1562 => BuiltinType.Varbit,
        1563 => BuiltinType.VarbitArray,
        1700 => BuiltinType.Numeric,
        1790 => BuiltinType.Refcursor,
        2201 => BuiltinType.RefcursorArray,
        2202 => BuiltinType.Regprocedure,
        2203 => BuiltinType.Regoper,
        2204 => BuiltinType.Regoperator,
        2205 => BuiltinType.Regclass,
        2206 => BuiltinType.Regtype,
        2207 => BuiltinType.RegprocedureArray,
        2208 => BuiltinType.RegoperArray,
        2209 => BuiltinType.RegoperatorArray,
        2210 => BuiltinType.RegclassArray,
        2211 => BuiltinType.RegtypeArray,
        2249 => BuiltinType.Record,
        2275 => BuiltinType.Cstring,
        2276 => BuiltinType.Any,
        2277 => BuiltinType.Anyarray,
        2278 => BuiltinType.Void,
        2279 => BuiltinType.Trigger,
        2280 => BuiltinType.LanguageHandler,
        2281 => BuiltinType.Internal,
        2283 => BuiltinType.Anyelement,
        2287 => BuiltinType.RecordArray,
        2776 => BuiltinType.Anynonarray,
        2949 => BuiltinType.TxidSnapshotArray,
        2950 => BuiltinType.Uuid,
        2951 => BuiltinType.UuidArray,
        2970 => BuiltinType.TxidSnapshot,
        3115 => BuiltinType.FdwHandler,
        3220 => BuiltinType.PgLsn,
        3221 => BuiltinType.PgLsnArray,
        3310 => BuiltinType.TsmHandler,
        3361 => BuiltinType.PgNdistinct,
        3402 => BuiltinType.PgDependencies,
        3500 => BuiltinType.Anyenum,
        3614 => BuiltinType.TsVector,
        3615 => BuiltinType.Tsquery,
        3642 => BuiltinType.GtsVector,
        3643 => BuiltinType.TsVectorArray,
        3644 => BuiltinType.GtsVectorArray,
        3645 => BuiltinType.TsqueryArray,
        3734 => BuiltinType.Regconfig,
        3735 => BuiltinType.RegconfigArray,
        3769 => BuiltinType.Regdictionary,
        3770 => BuiltinType.RegdictionaryArray,
        3802 => BuiltinType.Jsonb,
        3807 => BuiltinType.JsonbArray,
        3831 => BuiltinType.AnyRange,
        3838 => BuiltinType.EventTrigger,
        3904 => BuiltinType.Int4Range,
        3905 => BuiltinType.Int4RangeArray,
        3906 => BuiltinType.NumRange,
        3907 => BuiltinType.NumRangeArray,
        3908 => BuiltinType.TsRange,
        3909 => BuiltinType.TsRangeArray,
        3910 => BuiltinType.TstzRange,
        3911 => BuiltinType.TstzRangeArray,
        3912 => BuiltinType.DateRange,
        3913 => BuiltinType.DateRangeArray,
        3926 => BuiltinType.Int8Range,
        3927 => BuiltinType.Int8RangeArray,
        4072 => BuiltinType.Jsonpath,
        4073 => BuiltinType.JsonpathArray,
        4089 => BuiltinType.Regnamespace,
        4090 => BuiltinType.RegnamespaceArray,
        4096 => BuiltinType.Regrole,
        4097 => BuiltinType.RegroleArray,
        4191 => BuiltinType.Regcollation,
        4192 => BuiltinType.RegcollationArray,
        4451 => BuiltinType.Int4multiRange,
        4532 => BuiltinType.NummultiRange,
        4533 => BuiltinType.TsmultiRange,
        4534 => BuiltinType.TstzmultiRange,
        4535 => BuiltinType.DatemultiRange,
        4536 => BuiltinType.Int8multiRange,
        4537 => BuiltinType.AnymultiRange,
        4538 => BuiltinType.AnycompatiblemultiRange,
        4600 => BuiltinType.PgBrinBloomSummary,
        4601 => BuiltinType.PgBrinMinmaxMultiSummary,
        5017 => BuiltinType.PgMcvList,
        5038 => BuiltinType.PgSnapshot,
        5039 => BuiltinType.PgSnapshotArray,
        5069 => BuiltinType.Xid8,
        5077 => BuiltinType.Anycompatible,
        5078 => BuiltinType.Anycompatiblearray,
        5079 => BuiltinType.Anycompatiblenonarray,
        5080 => BuiltinType.AnycompatibleRange,
        6150 => BuiltinType.Int4multiRangeArray,
        6151 => BuiltinType.NummultiRangeArray,
        6152 => BuiltinType.TsmultiRangeArray,
        6153 => BuiltinType.TstzmultiRangeArray,
        6155 => BuiltinType.DatemultiRangeArray,
        6157 => BuiltinType.Int8multiRangeArray,
        else => null,
    };
}

/// Returns the PostgreSQL OID of a built-in type.
pub fn builtinOid(bt: BuiltinType): Oid {
    return switch (bt) {
        .Bool => 16,
        .Bytea => 17,
        .Char => 18,
        .Name => 19,
        .Int8 => 20,
        .Int2 => 21,
        .Int2Vector => 22,
        .Int4 => 23,
        .Regproc => 24,
        .Text => 25,
        .Oid => 26,
        .Tid => 27,
        .Xid => 28,
        .Cid => 29,
        .OidVector => 30,
        .PgDdlCommand => 32,
        .Json => 114,
        .Xml => 142,
        .XmlArray => 143,
        .PgNodeTree => 194,
        .JsonArray => 199,
        .TableAmHandler => 269,
        .Xid8Array => 271,
        .IndexAmHandler => 325,
        .Point => 600,
        .Lseg => 601,
        .Path => 602,
        .Box => 603,
        .Polygon => 604,
        .Line => 628,
        .LineArray => 629,
        .Cidr => 650,
        .CidrArray => 651,
        .Float4 => 700,
        .Float8 => 701,
        .Unknown => 705,
        .Circle => 718,
        .CircleArray => 719,
        .Macaddr8 => 774,
        .Macaddr8Array => 775,
        .Money => 790,
        .MoneyArray => 791,
        .Macaddr => 829,
        .Inet => 869,
        .BoolArray => 1000,
        .ByteaArray => 1001,
        .CharArray => 1002,
        .NameArray => 1003,
        .Int2Array => 1005,
        .Int2VectorArray => 1006,
        .Int4Array => 1007,
        .RegprocArray => 1008,
        .TextArray => 1009,
        .TidArray => 1010,
        .XidArray => 1011,
        .CidArray => 1012,
        .OidVectorArray => 1013,
        .BpcharArray => 1014,
        .VarcharArray => 1015,
        .Int8Array => 1016,
        .PointArray => 1017,
        .LsegArray => 1018,
        .PathArray => 1019,
        .BoxArray => 1020,
        .Float4Array => 1021,
        .Float8Array => 1022,
        .PolygonArray => 1027,
        .OidArray => 1028,
        .Aclitem => 1033,
        .AclitemArray => 1034,
        .MacaddrArray => 1040,
        .InetArray => 1041,
        .Bpchar => 1042,
        .Varchar => 1043,
        .Date => 1082,
        .Time => 1083,
        .Timestamp => 1114,
        .TimestampArray => 1115,
        .DateArray => 1182,
        .TimeArray => 1183,
        .Timestamptz => 1184,
        .TimestamptzArray => 1185,
        .Interval => 1186,
        .IntervalArray => 1187,
        .NumericArray => 1231,
        .CstringArray => 1263,
        .Timetz => 1266,
        .TimetzArray => 1270,
        .Bit => 1560,
        .BitArray => 1561,
        .Varbit => 1562,
        .VarbitArray => 1563,
        .Numeric => 1700,
        .Refcursor => 1790,
        .RefcursorArray => 2201,
        .Regprocedure => 2202,
        .Regoper => 2203,
        .Regoperator => 2204,
        .Regclass => 2205,
        .Regtype => 2206,
        .RegprocedureArray => 2207,
        .RegoperArray => 2208,
        .RegoperatorArray => 2209,
        .RegclassArray => 2210,
        .RegtypeArray => 2211,
        .Record => 2249,
        .Cstring => 2275,
        .Any => 2276,
        .Anyarray => 2277,
        .Void => 2278,
        .Trigger => 2279,
        .LanguageHandler => 2280,
        .Internal => 2281,
        .Anyelement => 2283,
        .RecordArray => 2287,
        .Anynonarray => 2776,
        .TxidSnapshotArray => 2949,
        .Uuid => 2950,
        .UuidArray => 2951,
        .TxidSnapshot => 2970,
        .FdwHandler => 3115,
        .PgLsn => 3220,
        .PgLsnArray => 3221,
        .TsmHandler => 3310,
        .PgNdistinct => 3361,
        .PgDependencies => 3402,
        .Anyenum => 3500,
        .TsVector => 3614,
        .Tsquery => 3615,
        .GtsVector => 3642,
        .TsVectorArray => 3643,
        .GtsVectorArray => 3644,
        .TsqueryArray => 3645,
        .Regconfig => 3734,
        .RegconfigArray => 3735,
        .Regdictionary => 3769,
        .RegdictionaryArray => 3770,
        .Jsonb => 3802,
        .JsonbArray => 3807,
        .AnyRange => 3831,
        .EventTrigger => 3838,
        .Int4Range => 3904,
        .Int4RangeArray => 3905,
        .NumRange => 3906,
        .NumRangeArray => 3907,
        .TsRange => 3908,
        .TsRangeArray => 3909,
        .TstzRange => 3910,
        .TstzRangeArray => 3911,
        .DateRange => 3912,
        .DateRangeArray => 3913,
        .Int8Range => 3926,
        .Int8RangeArray => 3927,
        .Jsonpath => 4072,
        .JsonpathArray => 4073,
        .Regnamespace => 4089,
        .RegnamespaceArray => 4090,
        .Regrole => 4096,
        .RegroleArray => 4097,
        .Regcollation => 4191,
        .RegcollationArray => 4192,
        .Int4multiRange => 4451,
        .NummultiRange => 4532,
        .TsmultiRange => 4533,
        .TstzmultiRange => 4534,
        .DatemultiRange => 4535,
        .Int8multiRange => 4536,
        .AnymultiRange => 4537,
        .AnycompatiblemultiRange => 4538,
        .PgBrinBloomSummary => 4600,
        .PgBrinMinmaxMultiSummary => 4601,
        .PgMcvList => 5017,
        .PgSnapshot => 5038,
        .PgSnapshotArray => 5039,
        .Xid8 => 5069,
        .Anycompatible => 5077,
        .Anycompatiblearray => 5078,
        .Anycompatiblenonarray => 5079,
        .AnycompatibleRange => 5080,
        .Int4multiRangeArray => 6150,
        .NummultiRangeArray => 6151,
        .TsmultiRangeArray => 6152,
        .TstzmultiRangeArray => 6153,
        .DatemultiRangeArray => 6155,
        .Int8multiRangeArray => 6157,
    };
}

/// Returns the PostgreSQL canonical name of a built-in type.
pub fn builtinName(bt: BuiltinType): []const u8 {
    return switch (bt) {
        .Bool => "bool",
        .Bytea => "bytea",
        .Char => "char",
        .Name => "name",
        .Int8 => "int8",
        .Int2 => "int2",
        .Int2Vector => "int2vector",
        .Int4 => "int4",
        .Regproc => "regproc",
        .Text => "text",
        .Oid => "oid",
        .Tid => "tid",
        .Xid => "xid",
        .Cid => "cid",
        .OidVector => "oidvector",
        .PgDdlCommand => "pg_ddl_command",
        .Json => "json",
        .Xml => "xml",
        .XmlArray => "_xml",
        .PgNodeTree => "pg_node_tree",
        .JsonArray => "_json",
        .TableAmHandler => "table_am_handler",
        .Xid8Array => "_xid8",
        .IndexAmHandler => "index_am_handler",
        .Point => "point",
        .Lseg => "lseg",
        .Path => "path",
        .Box => "box",
        .Polygon => "polygon",
        .Line => "line",
        .LineArray => "_line",
        .Cidr => "cidr",
        .CidrArray => "_cidr",
        .Float4 => "float4",
        .Float8 => "float8",
        .Unknown => "unknown",
        .Circle => "circle",
        .CircleArray => "_circle",
        .Macaddr8 => "macaddr8",
        .Macaddr8Array => "_macaddr8",
        .Money => "money",
        .MoneyArray => "_money",
        .Macaddr => "macaddr",
        .Inet => "inet",
        .BoolArray => "_bool",
        .ByteaArray => "_bytea",
        .CharArray => "_char",
        .NameArray => "_name",
        .Int2Array => "_int2",
        .Int2VectorArray => "_int2vector",
        .Int4Array => "_int4",
        .RegprocArray => "_regproc",
        .TextArray => "_text",
        .TidArray => "_tid",
        .XidArray => "_xid",
        .CidArray => "_cid",
        .OidVectorArray => "_oidvector",
        .BpcharArray => "_bpchar",
        .VarcharArray => "_varchar",
        .Int8Array => "_int8",
        .PointArray => "_point",
        .LsegArray => "_lseg",
        .PathArray => "_path",
        .BoxArray => "_box",
        .Float4Array => "_float4",
        .Float8Array => "_float8",
        .PolygonArray => "_polygon",
        .OidArray => "_oid",
        .Aclitem => "aclitem",
        .AclitemArray => "_aclitem",
        .MacaddrArray => "_macaddr",
        .InetArray => "_inet",
        .Bpchar => "bpchar",
        .Varchar => "varchar",
        .Date => "date",
        .Time => "time",
        .Timestamp => "timestamp",
        .TimestampArray => "_timestamp",
        .DateArray => "_date",
        .TimeArray => "_time",
        .Timestamptz => "timestamptz",
        .TimestamptzArray => "_timestamptz",
        .Interval => "interval",
        .IntervalArray => "_interval",
        .NumericArray => "_numeric",
        .CstringArray => "_cstring",
        .Timetz => "timetz",
        .TimetzArray => "_timetz",
        .Bit => "bit",
        .BitArray => "_bit",
        .Varbit => "varbit",
        .VarbitArray => "_varbit",
        .Numeric => "numeric",
        .Refcursor => "refcursor",
        .RefcursorArray => "_refcursor",
        .Regprocedure => "regprocedure",
        .Regoper => "regoper",
        .Regoperator => "regoperator",
        .Regclass => "regclass",
        .Regtype => "regtype",
        .RegprocedureArray => "_regprocedure",
        .RegoperArray => "_regoper",
        .RegoperatorArray => "_regoperator",
        .RegclassArray => "_regclass",
        .RegtypeArray => "_regtype",
        .Record => "record",
        .Cstring => "cstring",
        .Any => "any",
        .Anyarray => "anyarray",
        .Void => "void",
        .Trigger => "trigger",
        .LanguageHandler => "language_handler",
        .Internal => "internal",
        .Anyelement => "anyelement",
        .RecordArray => "_record",
        .Anynonarray => "anynonarray",
        .TxidSnapshotArray => "_txid_snapshot",
        .Uuid => "uuid",
        .UuidArray => "_uuid",
        .TxidSnapshot => "txid_snapshot",
        .FdwHandler => "fdw_handler",
        .PgLsn => "pg_lsn",
        .PgLsnArray => "_pg_lsn",
        .TsmHandler => "tsm_handler",
        .PgNdistinct => "pg_ndistinct",
        .PgDependencies => "pg_dependencies",
        .Anyenum => "anyenum",
        .TsVector => "tsvector",
        .Tsquery => "tsquery",
        .GtsVector => "gtsvector",
        .TsVectorArray => "_tsvector",
        .GtsVectorArray => "_gtsvector",
        .TsqueryArray => "_tsquery",
        .Regconfig => "regconfig",
        .RegconfigArray => "_regconfig",
        .Regdictionary => "regdictionary",
        .RegdictionaryArray => "_regdictionary",
        .Jsonb => "jsonb",
        .JsonbArray => "_jsonb",
        .AnyRange => "anyrange",
        .EventTrigger => "event_trigger",
        .Int4Range => "int4range",
        .Int4RangeArray => "_int4range",
        .NumRange => "numrange",
        .NumRangeArray => "_numrange",
        .TsRange => "tsrange",
        .TsRangeArray => "_tsrange",
        .TstzRange => "tstzrange",
        .TstzRangeArray => "_tstzrange",
        .DateRange => "daterange",
        .DateRangeArray => "_daterange",
        .Int8Range => "int8range",
        .Int8RangeArray => "_int8range",
        .Jsonpath => "jsonpath",
        .JsonpathArray => "_jsonpath",
        .Regnamespace => "regnamespace",
        .RegnamespaceArray => "_regnamespace",
        .Regrole => "regrole",
        .RegroleArray => "_regrole",
        .Regcollation => "regcollation",
        .RegcollationArray => "_regcollation",
        .Int4multiRange => "int4multirange",
        .NummultiRange => "nummultirange",
        .TsmultiRange => "tsmultirange",
        .TstzmultiRange => "tstzmultirange",
        .DatemultiRange => "datemultirange",
        .Int8multiRange => "int8multirange",
        .AnymultiRange => "anymultirange",
        .AnycompatiblemultiRange => "anycompatiblemultirange",
        .PgBrinBloomSummary => "pg_brin_bloom_summary",
        .PgBrinMinmaxMultiSummary => "pg_brin_minmax_multi_summary",
        .PgMcvList => "pg_mcv_list",
        .PgSnapshot => "pg_snapshot",
        .PgSnapshotArray => "_pg_snapshot",
        .Xid8 => "xid8",
        .Anycompatible => "anycompatible",
        .Anycompatiblearray => "anycompatiblearray",
        .Anycompatiblenonarray => "anycompatiblenonarray",
        .AnycompatibleRange => "anycompatiblerange",
        .Int4multiRangeArray => "_int4multirange",
        .NummultiRangeArray => "_nummultirange",
        .TsmultiRangeArray => "_tsmultirange",
        .TstzmultiRangeArray => "_tstzmultirange",
        .DatemultiRangeArray => "_datemultirange",
        .Int8multiRangeArray => "_int8multirange",
    };
}

/// Returns the `Kind` of a built-in type.
pub fn builtinKind(bt: BuiltinType): Kind {
    return switch (bt) {
        .Bool => Kind { Simple: {} },
        .Bytea => Kind { Simple: {} },
        .Char => Kind { Simple: {} },
        .Name => Kind { Simple: {} },
        .Int8 => Kind { Simple: {} },
        .Int2 => Kind { Simple: {} },
        .Int2Vector => Kind { Array: 21 },
        .Int4 => Kind { Simple: {} },
        .Regproc => Kind { Simple: {} },
        .Text => Kind { Simple: {} },
        .Oid => Kind { Simple: {} },
        .Tid => Kind { Simple: {} },
        .Xid => Kind { Simple: {} },
        .Cid => Kind { Simple: {} },
        .OidVector => Kind { Array: 26 },
        .PgDdlCommand => Kind { Pseudo: {} },
        .Json => Kind { Simple: {} },
        .Xml => Kind { Simple: {} },
        .XmlArray => Kind { Array: 142 },
        .PgNodeTree => Kind { Simple: {} },
        .JsonArray => Kind { Array: 114 },
        .TableAmHandler => Kind { Pseudo: {} },
        .Xid8Array => Kind { Array: 5069 },
        .IndexAmHandler => Kind { Pseudo: {} },
        .Point => Kind { Simple: {} },
        .Lseg => Kind { Simple: {} },
        .Path => Kind { Simple: {} },
        .Box => Kind { Simple: {} },
        .Polygon => Kind { Simple: {} },
        .Line => Kind { Simple: {} },
        .LineArray => Kind { Array: 628 },
        .Cidr => Kind { Simple: {} },
        .CidrArray => Kind { Array: 650 },
        .Float4 => Kind { Simple: {} },
        .Float8 => Kind { Simple: {} },
        .Unknown => Kind { Simple: {} },
        .Circle => Kind { Simple: {} },
        .CircleArray => Kind { Array: 718 },
        .Macaddr8 => Kind { Simple: {} },
        .Macaddr8Array => Kind { Array: 774 },
        .Money => Kind { Simple: {} },
        .MoneyArray => Kind { Array: 790 },
        .Macaddr => Kind { Simple: {} },
        .Inet => Kind { Simple: {} },
        .BoolArray => Kind { Array: 16 },
        .ByteaArray => Kind { Array: 17 },
        .CharArray => Kind { Array: 18 },
        .NameArray => Kind { Array: 19 },
        .Int2Array => Kind { Array: 21 },
        .Int2VectorArray => Kind { Array: 22 },
        .Int4Array => Kind { Array: 23 },
        .RegprocArray => Kind { Array: 24 },
        .TextArray => Kind { Array: 25 },
        .TidArray => Kind { Array: 27 },
        .XidArray => Kind { Array: 28 },
        .CidArray => Kind { Array: 29 },
        .OidVectorArray => Kind { Array: 30 },
        .BpcharArray => Kind { Array: 1042 },
        .VarcharArray => Kind { Array: 1043 },
        .Int8Array => Kind { Array: 20 },
        .PointArray => Kind { Array: 600 },
        .LsegArray => Kind { Array: 601 },
        .PathArray => Kind { Array: 602 },
        .BoxArray => Kind { Array: 603 },
        .Float4Array => Kind { Array: 700 },
        .Float8Array => Kind { Array: 701 },
        .PolygonArray => Kind { Array: 604 },
        .OidArray => Kind { Array: 26 },
        .Aclitem => Kind { Simple: {} },
        .AclitemArray => Kind { Array: 1033 },
        .MacaddrArray => Kind { Array: 829 },
        .InetArray => Kind { Array: 869 },
        .Bpchar => Kind { Simple: {} },
        .Varchar => Kind { Simple: {} },
        .Date => Kind { Simple: {} },
        .Time => Kind { Simple: {} },
        .Timestamp => Kind { Simple: {} },
        .TimestampArray => Kind { Array: 1114 },
        .DateArray => Kind { Array: 1082 },
        .TimeArray => Kind { Array: 1083 },
        .Timestamptz => Kind { Simple: {} },
        .TimestamptzArray => Kind { Array: 1184 },
        .Interval => Kind { Simple: {} },
        .IntervalArray => Kind { Array: 1186 },
        .NumericArray => Kind { Array: 1700 },
        .CstringArray => Kind { Array: 2275 },
        .Timetz => Kind { Simple: {} },
        .TimetzArray => Kind { Array: 1266 },
        .Bit => Kind { Simple: {} },
        .BitArray => Kind { Array: 1560 },
        .Varbit => Kind { Simple: {} },
        .VarbitArray => Kind { Array: 1562 },
        .Numeric => Kind { Simple: {} },
        .Refcursor => Kind { Simple: {} },
        .RefcursorArray => Kind { Array: 1790 },
        .Regprocedure => Kind { Simple: {} },
        .Regoper => Kind { Simple: {} },
        .Regoperator => Kind { Simple: {} },
        .Regclass => Kind { Simple: {} },
        .Regtype => Kind { Simple: {} },
        .RegprocedureArray => Kind { Array: 2202 },
        .RegoperArray => Kind { Array: 2203 },
        .RegoperatorArray => Kind { Array: 2204 },
        .RegclassArray => Kind { Array: 2205 },
        .RegtypeArray => Kind { Array: 2206 },
        .Record => Kind { Pseudo: {} },
        .Cstring => Kind { Pseudo: {} },
        .Any => Kind { Pseudo: {} },
        .Anyarray => Kind { Pseudo: {} },
        .Void => Kind { Pseudo: {} },
        .Trigger => Kind { Pseudo: {} },
        .LanguageHandler => Kind { Pseudo: {} },
        .Internal => Kind { Pseudo: {} },
        .Anyelement => Kind { Pseudo: {} },
        .RecordArray => Kind { Pseudo: {} },
        .Anynonarray => Kind { Pseudo: {} },
        .TxidSnapshotArray => Kind { Array: 2970 },
        .Uuid => Kind { Simple: {} },
        .UuidArray => Kind { Array: 2950 },
        .TxidSnapshot => Kind { Simple: {} },
        .FdwHandler => Kind { Pseudo: {} },
        .PgLsn => Kind { Simple: {} },
        .PgLsnArray => Kind { Array: 3220 },
        .TsmHandler => Kind { Pseudo: {} },
        .PgNdistinct => Kind { Simple: {} },
        .PgDependencies => Kind { Simple: {} },
        .Anyenum => Kind { Pseudo: {} },
        .TsVector => Kind { Simple: {} },
        .Tsquery => Kind { Simple: {} },
        .GtsVector => Kind { Simple: {} },
        .TsVectorArray => Kind { Array: 3614 },
        .GtsVectorArray => Kind { Array: 3642 },
        .TsqueryArray => Kind { Array: 3615 },
        .Regconfig => Kind { Simple: {} },
        .RegconfigArray => Kind { Array: 3734 },
        .Regdictionary => Kind { Simple: {} },
        .RegdictionaryArray => Kind { Array: 3769 },
        .Jsonb => Kind { Simple: {} },
        .JsonbArray => Kind { Array: 3802 },
        .AnyRange => Kind { Pseudo: {} },
        .EventTrigger => Kind { Pseudo: {} },
        .Int4Range => Kind { Range: 23 },
        .Int4RangeArray => Kind { Array: 3904 },
        .NumRange => Kind { Range: 1700 },
        .NumRangeArray => Kind { Array: 3906 },
        .TsRange => Kind { Range: 1114 },
        .TsRangeArray => Kind { Array: 3908 },
        .TstzRange => Kind { Range: 1184 },
        .TstzRangeArray => Kind { Array: 3910 },
        .DateRange => Kind { Range: 1082 },
        .DateRangeArray => Kind { Array: 3912 },
        .Int8Range => Kind { Range: 20 },
        .Int8RangeArray => Kind { Array: 3926 },
        .Jsonpath => Kind { Simple: {} },
        .JsonpathArray => Kind { Array: 4072 },
        .Regnamespace => Kind { Simple: {} },
        .RegnamespaceArray => Kind { Array: 4089 },
        .Regrole => Kind { Simple: {} },
        .RegroleArray => Kind { Array: 4096 },
        .Regcollation => Kind { Simple: {} },
        .RegcollationArray => Kind { Array: 4191 },
        .Int4multiRange => Kind { Multirange: 23 },
        .NummultiRange => Kind { Multirange: 1700 },
        .TsmultiRange => Kind { Multirange: 1114 },
        .TstzmultiRange => Kind { Multirange: 1184 },
        .DatemultiRange => Kind { Multirange: 1082 },
        .Int8multiRange => Kind { Multirange: 20 },
        .AnymultiRange => Kind { Pseudo: {} },
        .AnycompatiblemultiRange => Kind { Pseudo: {} },
        .PgBrinBloomSummary => Kind { Simple: {} },
        .PgBrinMinmaxMultiSummary => Kind { Simple: {} },
        .PgMcvList => Kind { Simple: {} },
        .PgSnapshot => Kind { Simple: {} },
        .PgSnapshotArray => Kind { Array: 5038 },
        .Xid8 => Kind { Simple: {} },
        .Anycompatible => Kind { Pseudo: {} },
        .Anycompatiblearray => Kind { Pseudo: {} },
        .Anycompatiblenonarray => Kind { Pseudo: {} },
        .AnycompatibleRange => Kind { Pseudo: {} },
        .Int4multiRangeArray => Kind { Array: 4451 },
        .NummultiRangeArray => Kind { Array: 4532 },
        .TsmultiRangeArray => Kind { Array: 4533 },
        .TstzmultiRangeArray => Kind { Array: 4534 },
        .DatemultiRangeArray => Kind { Array: 4535 },
        .Int8multiRangeArray => Kind { Array: 4536 },
    };
}

/// Inner representation of a `Type` (built-in or custom).
pub union TypeInner {
    Builtin: BuiltinType,
    Custom: OtherType,
}

/// A PostgreSQL type, mirroring `postgres_types::Type`.
pub struct Type {
    pub inner: TypeInner,

    pub const BOOL: Type = Type { inner: TypeInner { Builtin: BuiltinType.Bool } };
    pub const BYTEA: Type = Type { inner: TypeInner { Builtin: BuiltinType.Bytea } };
    pub const CHAR: Type = Type { inner: TypeInner { Builtin: BuiltinType.Char } };
    pub const NAME: Type = Type { inner: TypeInner { Builtin: BuiltinType.Name } };
    pub const INT8: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int8 } };
    pub const INT2: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int2 } };
    pub const INT2_VECTOR: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int2Vector } };
    pub const INT4: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int4 } };
    pub const REGPROC: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regproc } };
    pub const TEXT: Type = Type { inner: TypeInner { Builtin: BuiltinType.Text } };
    pub const OID: Type = Type { inner: TypeInner { Builtin: BuiltinType.Oid } };
    pub const TID: Type = Type { inner: TypeInner { Builtin: BuiltinType.Tid } };
    pub const XID: Type = Type { inner: TypeInner { Builtin: BuiltinType.Xid } };
    pub const CID: Type = Type { inner: TypeInner { Builtin: BuiltinType.Cid } };
    pub const OID_VECTOR: Type = Type { inner: TypeInner { Builtin: BuiltinType.OidVector } };
    pub const PG_DDL_COMMAND: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgDdlCommand } };
    pub const JSON: Type = Type { inner: TypeInner { Builtin: BuiltinType.Json } };
    pub const XML: Type = Type { inner: TypeInner { Builtin: BuiltinType.Xml } };
    pub const XML_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.XmlArray } };
    pub const PG_NODE_TREE: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgNodeTree } };
    pub const JSON_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.JsonArray } };
    pub const TABLE_AM_HANDLER: Type = Type { inner: TypeInner { Builtin: BuiltinType.TableAmHandler } };
    pub const XID8_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Xid8Array } };
    pub const INDEX_AM_HANDLER: Type = Type { inner: TypeInner { Builtin: BuiltinType.IndexAmHandler } };
    pub const POINT: Type = Type { inner: TypeInner { Builtin: BuiltinType.Point } };
    pub const LSEG: Type = Type { inner: TypeInner { Builtin: BuiltinType.Lseg } };
    pub const PATH: Type = Type { inner: TypeInner { Builtin: BuiltinType.Path } };
    pub const BOX: Type = Type { inner: TypeInner { Builtin: BuiltinType.Box } };
    pub const POLYGON: Type = Type { inner: TypeInner { Builtin: BuiltinType.Polygon } };
    pub const LINE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Line } };
    pub const LINE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.LineArray } };
    pub const CIDR: Type = Type { inner: TypeInner { Builtin: BuiltinType.Cidr } };
    pub const CIDR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.CidrArray } };
    pub const FLOAT4: Type = Type { inner: TypeInner { Builtin: BuiltinType.Float4 } };
    pub const FLOAT8: Type = Type { inner: TypeInner { Builtin: BuiltinType.Float8 } };
    pub const UNKNOWN: Type = Type { inner: TypeInner { Builtin: BuiltinType.Unknown } };
    pub const CIRCLE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Circle } };
    pub const CIRCLE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.CircleArray } };
    pub const MACADDR8: Type = Type { inner: TypeInner { Builtin: BuiltinType.Macaddr8 } };
    pub const MACADDR8_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Macaddr8Array } };
    pub const MONEY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Money } };
    pub const MONEY_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.MoneyArray } };
    pub const MACADDR: Type = Type { inner: TypeInner { Builtin: BuiltinType.Macaddr } };
    pub const INET: Type = Type { inner: TypeInner { Builtin: BuiltinType.Inet } };
    pub const BOOL_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.BoolArray } };
    pub const BYTEA_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.ByteaArray } };
    pub const CHAR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.CharArray } };
    pub const NAME_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.NameArray } };
    pub const INT2_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int2Array } };
    pub const INT2_VECTOR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int2VectorArray } };
    pub const INT4_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int4Array } };
    pub const REGPROC_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegprocArray } };
    pub const TEXT_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TextArray } };
    pub const TID_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TidArray } };
    pub const XID_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.XidArray } };
    pub const CID_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.CidArray } };
    pub const OID_VECTOR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.OidVectorArray } };
    pub const BPCHAR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.BpcharArray } };
    pub const VARCHAR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.VarcharArray } };
    pub const INT8_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int8Array } };
    pub const POINT_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.PointArray } };
    pub const LSEG_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.LsegArray } };
    pub const PATH_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.PathArray } };
    pub const BOX_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.BoxArray } };
    pub const FLOAT4_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Float4Array } };
    pub const FLOAT8_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Float8Array } };
    pub const POLYGON_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.PolygonArray } };
    pub const OID_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.OidArray } };
    pub const ACLITEM: Type = Type { inner: TypeInner { Builtin: BuiltinType.Aclitem } };
    pub const ACLITEM_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.AclitemArray } };
    pub const MACADDR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.MacaddrArray } };
    pub const INET_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.InetArray } };
    pub const BPCHAR: Type = Type { inner: TypeInner { Builtin: BuiltinType.Bpchar } };
    pub const VARCHAR: Type = Type { inner: TypeInner { Builtin: BuiltinType.Varchar } };
    pub const DATE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Date } };
    pub const TIME: Type = Type { inner: TypeInner { Builtin: BuiltinType.Time } };
    pub const TIMESTAMP: Type = Type { inner: TypeInner { Builtin: BuiltinType.Timestamp } };
    pub const TIMESTAMP_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TimestampArray } };
    pub const DATE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.DateArray } };
    pub const TIME_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TimeArray } };
    pub const TIMESTAMPTZ: Type = Type { inner: TypeInner { Builtin: BuiltinType.Timestamptz } };
    pub const TIMESTAMPTZ_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TimestamptzArray } };
    pub const INTERVAL: Type = Type { inner: TypeInner { Builtin: BuiltinType.Interval } };
    pub const INTERVAL_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.IntervalArray } };
    pub const NUMERIC_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.NumericArray } };
    pub const CSTRING_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.CstringArray } };
    pub const TIMETZ: Type = Type { inner: TypeInner { Builtin: BuiltinType.Timetz } };
    pub const TIMETZ_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TimetzArray } };
    pub const BIT: Type = Type { inner: TypeInner { Builtin: BuiltinType.Bit } };
    pub const BIT_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.BitArray } };
    pub const VARBIT: Type = Type { inner: TypeInner { Builtin: BuiltinType.Varbit } };
    pub const VARBIT_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.VarbitArray } };
    pub const NUMERIC: Type = Type { inner: TypeInner { Builtin: BuiltinType.Numeric } };
    pub const REFCURSOR: Type = Type { inner: TypeInner { Builtin: BuiltinType.Refcursor } };
    pub const REFCURSOR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RefcursorArray } };
    pub const REGPROCEDURE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regprocedure } };
    pub const REGOPER: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regoper } };
    pub const REGOPERATOR: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regoperator } };
    pub const REGCLASS: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regclass } };
    pub const REGTYPE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regtype } };
    pub const REGPROCEDURE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegprocedureArray } };
    pub const REGOPER_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegoperArray } };
    pub const REGOPERATOR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegoperatorArray } };
    pub const REGCLASS_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegclassArray } };
    pub const REGTYPE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegtypeArray } };
    pub const RECORD: Type = Type { inner: TypeInner { Builtin: BuiltinType.Record } };
    pub const CSTRING: Type = Type { inner: TypeInner { Builtin: BuiltinType.Cstring } };
    pub const ANY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Any } };
    pub const ANYARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Anyarray } };
    pub const VOID: Type = Type { inner: TypeInner { Builtin: BuiltinType.Void } };
    pub const TRIGGER: Type = Type { inner: TypeInner { Builtin: BuiltinType.Trigger } };
    pub const LANGUAGE_HANDLER: Type = Type { inner: TypeInner { Builtin: BuiltinType.LanguageHandler } };
    pub const INTERNAL: Type = Type { inner: TypeInner { Builtin: BuiltinType.Internal } };
    pub const ANYELEMENT: Type = Type { inner: TypeInner { Builtin: BuiltinType.Anyelement } };
    pub const RECORD_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RecordArray } };
    pub const ANYNONARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Anynonarray } };
    pub const TXID_SNAPSHOT_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TxidSnapshotArray } };
    pub const UUID: Type = Type { inner: TypeInner { Builtin: BuiltinType.Uuid } };
    pub const UUID_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.UuidArray } };
    pub const TXID_SNAPSHOT: Type = Type { inner: TypeInner { Builtin: BuiltinType.TxidSnapshot } };
    pub const FDW_HANDLER: Type = Type { inner: TypeInner { Builtin: BuiltinType.FdwHandler } };
    pub const PG_LSN: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgLsn } };
    pub const PG_LSN_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgLsnArray } };
    pub const TSM_HANDLER: Type = Type { inner: TypeInner { Builtin: BuiltinType.TsmHandler } };
    pub const PG_NDISTINCT: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgNdistinct } };
    pub const PG_DEPENDENCIES: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgDependencies } };
    pub const ANYENUM: Type = Type { inner: TypeInner { Builtin: BuiltinType.Anyenum } };
    pub const TS_VECTOR: Type = Type { inner: TypeInner { Builtin: BuiltinType.TsVector } };
    pub const TSQUERY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Tsquery } };
    pub const GTS_VECTOR: Type = Type { inner: TypeInner { Builtin: BuiltinType.GtsVector } };
    pub const TS_VECTOR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TsVectorArray } };
    pub const GTS_VECTOR_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.GtsVectorArray } };
    pub const TSQUERY_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TsqueryArray } };
    pub const REGCONFIG: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regconfig } };
    pub const REGCONFIG_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegconfigArray } };
    pub const REGDICTIONARY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regdictionary } };
    pub const REGDICTIONARY_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegdictionaryArray } };
    pub const JSONB: Type = Type { inner: TypeInner { Builtin: BuiltinType.Jsonb } };
    pub const JSONB_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.JsonbArray } };
    pub const ANY_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.AnyRange } };
    pub const EVENT_TRIGGER: Type = Type { inner: TypeInner { Builtin: BuiltinType.EventTrigger } };
    pub const INT4_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int4Range } };
    pub const INT4_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int4RangeArray } };
    pub const NUM_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.NumRange } };
    pub const NUM_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.NumRangeArray } };
    pub const TS_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.TsRange } };
    pub const TS_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TsRangeArray } };
    pub const TSTZ_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.TstzRange } };
    pub const TSTZ_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TstzRangeArray } };
    pub const DATE_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.DateRange } };
    pub const DATE_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.DateRangeArray } };
    pub const INT8_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int8Range } };
    pub const INT8_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int8RangeArray } };
    pub const JSONPATH: Type = Type { inner: TypeInner { Builtin: BuiltinType.Jsonpath } };
    pub const JSONPATH_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.JsonpathArray } };
    pub const REGNAMESPACE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regnamespace } };
    pub const REGNAMESPACE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegnamespaceArray } };
    pub const REGROLE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regrole } };
    pub const REGROLE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegroleArray } };
    pub const REGCOLLATION: Type = Type { inner: TypeInner { Builtin: BuiltinType.Regcollation } };
    pub const REGCOLLATION_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.RegcollationArray } };
    pub const INT4MULTI_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int4multiRange } };
    pub const NUMMULTI_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.NummultiRange } };
    pub const TSMULTI_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.TsmultiRange } };
    pub const TSTZMULTI_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.TstzmultiRange } };
    pub const DATEMULTI_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.DatemultiRange } };
    pub const INT8MULTI_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int8multiRange } };
    pub const ANYMULTI_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.AnymultiRange } };
    pub const ANYCOMPATIBLEMULTI_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.AnycompatiblemultiRange } };
    pub const PG_BRIN_BLOOM_SUMMARY: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgBrinBloomSummary } };
    pub const PG_BRIN_MINMAX_MULTI_SUMMARY: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgBrinMinmaxMultiSummary } };
    pub const PG_MCV_LIST: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgMcvList } };
    pub const PG_SNAPSHOT: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgSnapshot } };
    pub const PG_SNAPSHOT_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.PgSnapshotArray } };
    pub const XID8: Type = Type { inner: TypeInner { Builtin: BuiltinType.Xid8 } };
    pub const ANYCOMPATIBLE: Type = Type { inner: TypeInner { Builtin: BuiltinType.Anycompatible } };
    pub const ANYCOMPATIBLEARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Anycompatiblearray } };
    pub const ANYCOMPATIBLENONARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Anycompatiblenonarray } };
    pub const ANYCOMPATIBLE_RANGE: Type = Type { inner: TypeInner { Builtin: BuiltinType.AnycompatibleRange } };
    pub const INT4MULTI_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int4multiRangeArray } };
    pub const NUMMULTI_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.NummultiRangeArray } };
    pub const TSMULTI_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TsmultiRangeArray } };
    pub const TSTZMULTI_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.TstzmultiRangeArray } };
    pub const DATEMULTI_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.DatemultiRangeArray } };
    pub const INT8MULTI_RANGE_ARRAY: Type = Type { inner: TypeInner { Builtin: BuiltinType.Int8multiRangeArray } };

    /// Creates a new custom PostgreSQL `Type`.
    pub static fn new(name_val: []const u8, oid_val: Oid, kind_val: Kind, schema_val: []const u8): Type {
        return Type {
            inner: TypeInner {
                Custom: OtherType {
                    name: name_val,
                    oid: oid_val,
                    kind: kind_val,
                    schema: schema_val,
                },
            },
        };
    }

    /// Returns the built-in `Type` for `oid`, or `null` if unknown.
    pub static fn fromOid(oid_val: Oid): Type? {
        if (bt := builtinFromOid(oid_val)) {
            return Type { inner: TypeInner { Builtin: bt } };
        }
        return null;
    }

    /// Returns the OID of this type.
    pub fn oid(): Oid {
        return switch (_.inner) {
            .Builtin => |bt| builtinOid(bt),
            .Custom => |c| c.oid,
        };
    }

    /// Returns the canonical name of this type.
    pub fn name(): []const u8 {
        return switch (_.inner) {
            .Builtin => |bt| builtinName(bt),
            .Custom => |c| c.name,
        };
    }

    /// Returns the schema of this type (`pg_catalog` for built-in types).
    pub fn schema(): []const u8 {
        return switch (_.inner) {
            .Builtin => "pg_catalog",
            .Custom => |c| c.schema,
        };
    }

    /// Returns the `Kind` of this type.
    pub fn kind(): Kind {
        return switch (_.inner) {
            .Builtin => |bt| builtinKind(bt),
            .Custom => |c| c.kind,
        };
    }

    /// Returns `true` if two `Type` values represent the same PostgreSQL OID.
    pub fn eql(other: Type): bool {
        return _.oid() == other.oid();
    }
}
