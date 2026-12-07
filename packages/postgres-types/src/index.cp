// Source: crates.io/postgres-types@0.2.15 (https://github.com/rust-postgres/rust-postgres, MIT OR Apache-2.0) | Upstream LOC: 4495 -> CP LOC: 3722 (82.8%)

//! # postgres-types
//!
//! Pure CP 1:1 port of `crates.io/postgres-types@0.2.15`, composing
//! `packages/postgres-protocol` for all low-level PostgreSQL binary codecs.
//!
//! Includes:
//! - Complete catalog of all 185 PostgreSQL built-in `Type` constants, OIDs,
//!   names, and `Kind` metadata (`type_gen.cp`).
//! - Checked `FromSql` / `ToSql` conversions for scalars, text/citext/ltree,
//!   1D arrays, composite records, `SystemTime`, and `SqlValue` (`core.cp`).
//! - `PgLsn` WAL log sequence numbers (`pg_lsn.cp`).
//! - `SpecialDate` and `SpecialTimestamp` infinity wrappers (`special.cp`).
//! - `NaiveDate`, `NaiveTime`, `NaiveDateTime`, `DateTimeUtc`, `OffsetDateTime`
//!   temporal adapters (`temporal.cp`).
//! - `Uuid`, `JsonValue` (`JSON`/`JSONB`), `IpInet`, `IpCidr`, `GeoPoint`,
//!   `GeoRect`, `GeoLineString`, `MacAddress`, `BitVec`, and `SmolStr` (`adapters.cp`).

export {
    Oid,
    Lsn,
    IsNull,
    ByteBuf,
    ByteCursor,
    IpAddr,
    Inet,
    HstoreEntry,
    HstoreEntries,
    Range,
    RangeBound,
} from "../../postgres-protocol/src/index.cp";

export {
    CompositeField,
    Kind,
    OtherType,
    BuiltinType,
    builtinFromOid,
    builtinOid,
    builtinName,
    builtinKind,
    TypeInner,
    Type,
} from "./type_gen.cp";

export {
    Format,
    WasNull,
    WrongType,
    PG_EPOCH_UNIX_SECS,
    PG_EPOCH_UNIX_DAYS,
    MICROS_PER_SEC,
    MICROS_PER_DAY,
    acceptsBool,
    acceptsBytea,
    acceptsChar,
    acceptsInt2,
    acceptsInt4,
    acceptsOid,
    acceptsInt8,
    acceptsFloat4,
    acceptsFloat8,
    acceptsText,
    acceptsHstore,
    acceptsTimestamp,
    acceptsDate,
    acceptsTime,
    acceptsInet,
    acceptsUuid,
    acceptsMacaddr,
    acceptsJson,
    acceptsVarbit,
    boolFromSqlChecked,
    boolToSqlChecked,
    byteaFromSqlChecked,
    byteaToSqlChecked,
    charFromSqlChecked,
    charToSqlChecked,
    int2FromSqlChecked,
    int2ToSqlChecked,
    int4FromSqlChecked,
    int4ToSqlChecked,
    oidFromSqlChecked,
    oidToSqlChecked,
    int8FromSqlChecked,
    int8ToSqlChecked,
    float4FromSqlChecked,
    float4ToSqlChecked,
    float8FromSqlChecked,
    float8ToSqlChecked,
    textFromSqlChecked,
    textToSqlChecked,
    SystemTime,
    int4ArrayToSql,
    int4ArrayFromSql,
    int8ArrayToSql,
    int8ArrayFromSql,
    textArrayToSql,
    textArrayFromSql,
    readBeI32,
    CompositeValue,
    readCompositeField,
    writeCompositeRecord,
    SqlValue,
} from "./core.cp";

export {
    PgLsn,
} from "./pg_lsn.cp";

export {
    SpecialDate,
    SpecialTimestamp,
} from "./special.cp";

export {
    isLeapYear,
    daysInMonth,
    daysFromCivil,
    NaiveDate,
    NaiveTime,
    NaiveDateTime,
    DateTimeUtc,
    OffsetDateTime,
} from "./temporal.cp";

export {
    Uuid,
    JsonValue,
    IpInet,
    IpCidr,
    GeoPoint,
    GeoRect,
    GeoLineString,
    MacAddress,
    BitVec,
    SmolStr,
} from "./adapters.cp";

export {
    boolArrayToSql,
    boolArrayFromSql,
    int2ArrayToSql,
    int2ArrayFromSql,
    oidArrayToSql,
    oidArrayFromSql,
    float4ArrayToSql,
    float4ArrayFromSql,
    float8ArrayToSql,
    float8ArrayFromSql,
    byteaArrayToSql,
    byteaArrayFromSql,
    uuidArrayToSql,
    uuidArrayFromSql,
    optInt4ArrayToSql,
    optInt4ArrayFromSql,
    optTextArrayToSql,
    optTextArrayFromSql,
} from "./arrays.cp";

export {
    BoundI32,
    BoundI64,
    Int4Range,
    Int8Range,
    int4MultirangeToSql,
    int4MultirangeFromSql,
    int8MultirangeToSql,
    int8MultirangeFromSql,
} from "./ranges.cp";
