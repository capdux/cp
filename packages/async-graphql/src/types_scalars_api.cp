// Built-in GraphQL Scalar & Composite Type Metadata (ID, Json, MaybeUndefined, Upload, MergedObject)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { GqlErr } from "./value.cp";

fn pushGqlU64(out: *OwnedBytes, v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(s)?;
}

fn pushGqlI64(out: *OwnedBytes, v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(s)?;
}

fn appendEscapedJsonOwned(out: *OwnedBytes, s: string): !void {
    out.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        switch (c) {
            '"' => out.appendSlice("\\\"")?,
            '\\' => out.appendSlice("\\\\")?,
            '\n' => out.appendSlice("\\n")?,
            '\r' => out.appendSlice("\\r")?,
            '\t' => out.appendSlice("\\t")?,
            else => out.appendByte(c)?,
        }
        i += 1;
    }
    out.appendByte('"')?;
}

pub struct IdScalarMeta {
    pub raw: string = "";
    pub is_numeric: bool = false;
    pub len: usize = 0;

    pub static fn init(): IdScalarMeta { return IdScalarMeta{}; }

    pub fn withRaw(*_, val: string): *IdScalarMeta {
        _.raw = val;
        return _;
    }

    pub fn getRaw(): string {
        return _.raw;
    }

    pub fn withIsNumeric(*_, val: bool): *IdScalarMeta {
        _.is_numeric = val;
        return _;
    }

    pub fn getIsNumeric(): bool {
        return _.is_numeric;
    }

    pub fn withLen(*_, val: usize): *IdScalarMeta {
        _.len = val;
        return _;
    }

    pub fn getLen(): usize {
        return _.len;
    }

    pub fn reset(*_) {
        _.raw = "";
        _.is_numeric = false;
        _.len = 0;
    }

    pub fn eql(other: IdScalarMeta): bool {
        if (!std.mem.eql(u8, _.raw, other.raw)) { return false; }
        if (_.is_numeric != other.is_numeric) { return false; }
        if (_.len != other.len) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"raw\":")?;
        appendEscapedJsonOwned(&out, _.raw)?;
        out.appendByte(',')?;
        out.appendSlice("\"is_numeric\":")?;
        out.appendSlice(if (_.is_numeric) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"len\":")?;
        pushGqlU64(&out, _.len as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct JsonScalarMeta {
    pub raw_json: string = "null";
    pub byte_len: usize = 4;
    pub valid: bool = true;

    pub static fn init(): JsonScalarMeta { return JsonScalarMeta{}; }

    pub fn withRawJson(*_, val: string): *JsonScalarMeta {
        _.raw_json = val;
        return _;
    }

    pub fn getRawJson(): string {
        return _.raw_json;
    }

    pub fn withByteLen(*_, val: usize): *JsonScalarMeta {
        _.byte_len = val;
        return _;
    }

    pub fn getByteLen(): usize {
        return _.byte_len;
    }

    pub fn withValid(*_, val: bool): *JsonScalarMeta {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.raw_json = "null";
        _.byte_len = 4;
        _.valid = true;
    }

    pub fn eql(other: JsonScalarMeta): bool {
        if (!std.mem.eql(u8, _.raw_json, other.raw_json)) { return false; }
        if (_.byte_len != other.byte_len) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"raw_json\":")?;
        appendEscapedJsonOwned(&out, _.raw_json)?;
        out.appendByte(',')?;
        out.appendSlice("\"byte_len\":")?;
        pushGqlU64(&out, _.byte_len as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"valid\":")?;
        out.appendSlice(if (_.valid) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct MaybeUndefinedMeta {
    pub is_undefined: bool = true;
    pub is_null: bool = false;
    pub is_value: bool = false;

    pub static fn init(): MaybeUndefinedMeta { return MaybeUndefinedMeta{}; }

    pub fn withIsUndefined(*_, val: bool): *MaybeUndefinedMeta {
        _.is_undefined = val;
        return _;
    }

    pub fn getIsUndefined(): bool {
        return _.is_undefined;
    }

    pub fn withIsNull(*_, val: bool): *MaybeUndefinedMeta {
        _.is_null = val;
        return _;
    }

    pub fn getIsNull(): bool {
        return _.is_null;
    }

    pub fn withIsValue(*_, val: bool): *MaybeUndefinedMeta {
        _.is_value = val;
        return _;
    }

    pub fn getIsValue(): bool {
        return _.is_value;
    }

    pub fn reset(*_) {
        _.is_undefined = true;
        _.is_null = false;
        _.is_value = false;
    }

    pub fn eql(other: MaybeUndefinedMeta): bool {
        if (_.is_undefined != other.is_undefined) { return false; }
        if (_.is_null != other.is_null) { return false; }
        if (_.is_value != other.is_value) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"is_undefined\":")?;
        out.appendSlice(if (_.is_undefined) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"is_null\":")?;
        out.appendSlice(if (_.is_null) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"is_value\":")?;
        out.appendSlice(if (_.is_value) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DateTimeScalarMeta {
    pub rfc3339: string = "";
    pub unix_secs: i64 = 0;
    pub nanos: u32 = 0;

    pub static fn init(): DateTimeScalarMeta { return DateTimeScalarMeta{}; }

    pub fn withRfc3339(*_, val: string): *DateTimeScalarMeta {
        _.rfc3339 = val;
        return _;
    }

    pub fn getRfc3339(): string {
        return _.rfc3339;
    }

    pub fn withUnixSecs(*_, val: i64): *DateTimeScalarMeta {
        _.unix_secs = val;
        return _;
    }

    pub fn getUnixSecs(): i64 {
        return _.unix_secs;
    }

    pub fn withNanos(*_, val: u32): *DateTimeScalarMeta {
        _.nanos = val;
        return _;
    }

    pub fn getNanos(): u32 {
        return _.nanos;
    }

    pub fn reset(*_) {
        _.rfc3339 = "";
        _.unix_secs = 0;
        _.nanos = 0;
    }

    pub fn eql(other: DateTimeScalarMeta): bool {
        if (!std.mem.eql(u8, _.rfc3339, other.rfc3339)) { return false; }
        if (_.unix_secs != other.unix_secs) { return false; }
        if (_.nanos != other.nanos) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"rfc3339\":")?;
        appendEscapedJsonOwned(&out, _.rfc3339)?;
        out.appendByte(',')?;
        out.appendSlice("\"unix_secs\":")?;
        pushGqlI64(&out, _.unix_secs as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"nanos\":")?;
        pushGqlU64(&out, _.nanos as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct UuidScalarMeta {
    pub canonical: string = "";
    pub version: u8 = 4;
    pub valid: bool = false;

    pub static fn init(): UuidScalarMeta { return UuidScalarMeta{}; }

    pub fn withCanonical(*_, val: string): *UuidScalarMeta {
        _.canonical = val;
        return _;
    }

    pub fn getCanonical(): string {
        return _.canonical;
    }

    pub fn withVersion(*_, val: u8): *UuidScalarMeta {
        _.version = val;
        return _;
    }

    pub fn getVersion(): u8 {
        return _.version;
    }

    pub fn withValid(*_, val: bool): *UuidScalarMeta {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.canonical = "";
        _.version = 4;
        _.valid = false;
    }

    pub fn eql(other: UuidScalarMeta): bool {
        if (!std.mem.eql(u8, _.canonical, other.canonical)) { return false; }
        if (_.version != other.version) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"canonical\":")?;
        appendEscapedJsonOwned(&out, _.canonical)?;
        out.appendByte(',')?;
        out.appendSlice("\"version\":")?;
        pushGqlU64(&out, _.version as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"valid\":")?;
        out.appendSlice(if (_.valid) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DecimalScalarMeta {
    pub raw: string = "0";
    pub scale: u8 = 0;
    pub negative: bool = false;

    pub static fn init(): DecimalScalarMeta { return DecimalScalarMeta{}; }

    pub fn withRaw(*_, val: string): *DecimalScalarMeta {
        _.raw = val;
        return _;
    }

    pub fn getRaw(): string {
        return _.raw;
    }

    pub fn withScale(*_, val: u8): *DecimalScalarMeta {
        _.scale = val;
        return _;
    }

    pub fn getScale(): u8 {
        return _.scale;
    }

    pub fn withNegative(*_, val: bool): *DecimalScalarMeta {
        _.negative = val;
        return _;
    }

    pub fn getNegative(): bool {
        return _.negative;
    }

    pub fn reset(*_) {
        _.raw = "0";
        _.scale = 0;
        _.negative = false;
    }

    pub fn eql(other: DecimalScalarMeta): bool {
        if (!std.mem.eql(u8, _.raw, other.raw)) { return false; }
        if (_.scale != other.scale) { return false; }
        if (_.negative != other.negative) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"raw\":")?;
        appendEscapedJsonOwned(&out, _.raw)?;
        out.appendByte(',')?;
        out.appendSlice("\"scale\":")?;
        pushGqlU64(&out, _.scale as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"negative\":")?;
        out.appendSlice(if (_.negative) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct MergedObjectMeta {
    pub name: string = "";
    pub part_count: usize = 2;
    pub total_fields: usize = 0;

    pub static fn init(): MergedObjectMeta { return MergedObjectMeta{}; }

    pub fn withName(*_, val: string): *MergedObjectMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withPartCount(*_, val: usize): *MergedObjectMeta {
        _.part_count = val;
        return _;
    }

    pub fn getPartCount(): usize {
        return _.part_count;
    }

    pub fn withTotalFields(*_, val: usize): *MergedObjectMeta {
        _.total_fields = val;
        return _;
    }

    pub fn getTotalFields(): usize {
        return _.total_fields;
    }

    pub fn reset(*_) {
        _.name = "";
        _.part_count = 2;
        _.total_fields = 0;
    }

    pub fn eql(other: MergedObjectMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.part_count != other.part_count) { return false; }
        if (_.total_fields != other.total_fields) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"part_count\":")?;
        pushGqlU64(&out, _.part_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_fields\":")?;
        pushGqlU64(&out, _.total_fields as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct MergedSubscriptionMeta {
    pub name: string = "";
    pub part_count: usize = 2;
    pub total_streams: usize = 0;

    pub static fn init(): MergedSubscriptionMeta { return MergedSubscriptionMeta{}; }

    pub fn withName(*_, val: string): *MergedSubscriptionMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withPartCount(*_, val: usize): *MergedSubscriptionMeta {
        _.part_count = val;
        return _;
    }

    pub fn getPartCount(): usize {
        return _.part_count;
    }

    pub fn withTotalStreams(*_, val: usize): *MergedSubscriptionMeta {
        _.total_streams = val;
        return _;
    }

    pub fn getTotalStreams(): usize {
        return _.total_streams;
    }

    pub fn reset(*_) {
        _.name = "";
        _.part_count = 2;
        _.total_streams = 0;
    }

    pub fn eql(other: MergedSubscriptionMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.part_count != other.part_count) { return false; }
        if (_.total_streams != other.total_streams) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"part_count\":")?;
        pushGqlU64(&out, _.part_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_streams\":")?;
        pushGqlU64(&out, _.total_streams as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct OneOfObjectMeta {
    pub name: string = "";
    pub variant_count: usize = 0;
    pub active_variant: string = "";

    pub static fn init(): OneOfObjectMeta { return OneOfObjectMeta{}; }

    pub fn withName(*_, val: string): *OneOfObjectMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withVariantCount(*_, val: usize): *OneOfObjectMeta {
        _.variant_count = val;
        return _;
    }

    pub fn getVariantCount(): usize {
        return _.variant_count;
    }

    pub fn withActiveVariant(*_, val: string): *OneOfObjectMeta {
        _.active_variant = val;
        return _;
    }

    pub fn getActiveVariant(): string {
        return _.active_variant;
    }

    pub fn reset(*_) {
        _.name = "";
        _.variant_count = 0;
        _.active_variant = "";
    }

    pub fn eql(other: OneOfObjectMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.variant_count != other.variant_count) { return false; }
        if (!std.mem.eql(u8, _.active_variant, other.active_variant)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"variant_count\":")?;
        pushGqlU64(&out, _.variant_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"active_variant\":")?;
        appendEscapedJsonOwned(&out, _.active_variant)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct EnumItemMeta {
    pub name: string = "";
    pub rust_name: string = "";
    pub deprecated: bool = false;
    pub ordinal: usize = 0;

    pub static fn init(): EnumItemMeta { return EnumItemMeta{}; }

    pub fn withName(*_, val: string): *EnumItemMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withRustName(*_, val: string): *EnumItemMeta {
        _.rust_name = val;
        return _;
    }

    pub fn getRustName(): string {
        return _.rust_name;
    }

    pub fn withDeprecated(*_, val: bool): *EnumItemMeta {
        _.deprecated = val;
        return _;
    }

    pub fn getDeprecated(): bool {
        return _.deprecated;
    }

    pub fn withOrdinal(*_, val: usize): *EnumItemMeta {
        _.ordinal = val;
        return _;
    }

    pub fn getOrdinal(): usize {
        return _.ordinal;
    }

    pub fn reset(*_) {
        _.name = "";
        _.rust_name = "";
        _.deprecated = false;
        _.ordinal = 0;
    }

    pub fn eql(other: EnumItemMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.rust_name, other.rust_name)) { return false; }
        if (_.deprecated != other.deprecated) { return false; }
        if (_.ordinal != other.ordinal) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"rust_name\":")?;
        appendEscapedJsonOwned(&out, _.rust_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"deprecated\":")?;
        out.appendSlice(if (_.deprecated) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"ordinal\":")?;
        pushGqlU64(&out, _.ordinal as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

