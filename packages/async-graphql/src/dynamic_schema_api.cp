// Dynamic GraphQL Schema Builder DTOs (Object, Field, Interface, Union, Enum, InputObject, Scalar)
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

pub struct DynamicObjectMeta {
    pub name: string = "";
    pub description: string = "";
    pub field_count: usize = 0;
    pub interface_count: usize = 0;
    pub inaccessible: bool = false;
    pub shareable: bool = false;
    pub external: bool = false;

    pub static fn init(): DynamicObjectMeta { return DynamicObjectMeta{}; }

    pub fn withName(*_, val: string): *DynamicObjectMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *DynamicObjectMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withFieldCount(*_, val: usize): *DynamicObjectMeta {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn withInterfaceCount(*_, val: usize): *DynamicObjectMeta {
        _.interface_count = val;
        return _;
    }

    pub fn getInterfaceCount(): usize {
        return _.interface_count;
    }

    pub fn withInaccessible(*_, val: bool): *DynamicObjectMeta {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn withShareable(*_, val: bool): *DynamicObjectMeta {
        _.shareable = val;
        return _;
    }

    pub fn getShareable(): bool {
        return _.shareable;
    }

    pub fn withExternal(*_, val: bool): *DynamicObjectMeta {
        _.external = val;
        return _;
    }

    pub fn getExternal(): bool {
        return _.external;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.field_count = 0;
        _.interface_count = 0;
        _.inaccessible = false;
        _.shareable = false;
        _.external = false;
    }

    pub fn eql(other: DynamicObjectMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.field_count != other.field_count) { return false; }
        if (_.interface_count != other.interface_count) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        if (_.shareable != other.shareable) { return false; }
        if (_.external != other.external) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"field_count\":")?;
        pushGqlU64(&out, _.field_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"interface_count\":")?;
        pushGqlU64(&out, _.interface_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"inaccessible\":")?;
        out.appendSlice(if (_.inaccessible) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"shareable\":")?;
        out.appendSlice(if (_.shareable) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"external\":")?;
        out.appendSlice(if (_.external) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicFieldMeta {
    pub name: string = "";
    pub type_ref: string = "String";
    pub description: string = "";
    pub deprecated_reason: string = "";
    pub arg_count: usize = 0;
    pub cost: usize = 1;
    pub inaccessible: bool = false;

    pub static fn init(): DynamicFieldMeta { return DynamicFieldMeta{}; }

    pub fn withName(*_, val: string): *DynamicFieldMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withTypeRef(*_, val: string): *DynamicFieldMeta {
        _.type_ref = val;
        return _;
    }

    pub fn getTypeRef(): string {
        return _.type_ref;
    }

    pub fn withDescription(*_, val: string): *DynamicFieldMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withDeprecatedReason(*_, val: string): *DynamicFieldMeta {
        _.deprecated_reason = val;
        return _;
    }

    pub fn getDeprecatedReason(): string {
        return _.deprecated_reason;
    }

    pub fn withArgCount(*_, val: usize): *DynamicFieldMeta {
        _.arg_count = val;
        return _;
    }

    pub fn getArgCount(): usize {
        return _.arg_count;
    }

    pub fn withCost(*_, val: usize): *DynamicFieldMeta {
        _.cost = val;
        return _;
    }

    pub fn getCost(): usize {
        return _.cost;
    }

    pub fn withInaccessible(*_, val: bool): *DynamicFieldMeta {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn reset(*_) {
        _.name = "";
        _.type_ref = "String";
        _.description = "";
        _.deprecated_reason = "";
        _.arg_count = 0;
        _.cost = 1;
        _.inaccessible = false;
    }

    pub fn eql(other: DynamicFieldMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.type_ref, other.type_ref)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.deprecated_reason, other.deprecated_reason)) { return false; }
        if (_.arg_count != other.arg_count) { return false; }
        if (_.cost != other.cost) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"type_ref\":")?;
        appendEscapedJsonOwned(&out, _.type_ref)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"deprecated_reason\":")?;
        appendEscapedJsonOwned(&out, _.deprecated_reason)?;
        out.appendByte(',')?;
        out.appendSlice("\"arg_count\":")?;
        pushGqlU64(&out, _.arg_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"cost\":")?;
        pushGqlU64(&out, _.cost as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"inaccessible\":")?;
        out.appendSlice(if (_.inaccessible) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicInputValueMeta {
    pub name: string = "";
    pub type_ref: string = "String";
    pub description: string = "";
    pub default_value: string = "";
    pub inaccessible: bool = false;
    pub secret: bool = false;

    pub static fn init(): DynamicInputValueMeta { return DynamicInputValueMeta{}; }

    pub fn withName(*_, val: string): *DynamicInputValueMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withTypeRef(*_, val: string): *DynamicInputValueMeta {
        _.type_ref = val;
        return _;
    }

    pub fn getTypeRef(): string {
        return _.type_ref;
    }

    pub fn withDescription(*_, val: string): *DynamicInputValueMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withDefaultValue(*_, val: string): *DynamicInputValueMeta {
        _.default_value = val;
        return _;
    }

    pub fn getDefaultValue(): string {
        return _.default_value;
    }

    pub fn withInaccessible(*_, val: bool): *DynamicInputValueMeta {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn withSecret(*_, val: bool): *DynamicInputValueMeta {
        _.secret = val;
        return _;
    }

    pub fn getSecret(): bool {
        return _.secret;
    }

    pub fn reset(*_) {
        _.name = "";
        _.type_ref = "String";
        _.description = "";
        _.default_value = "";
        _.inaccessible = false;
        _.secret = false;
    }

    pub fn eql(other: DynamicInputValueMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.type_ref, other.type_ref)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.default_value, other.default_value)) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        if (_.secret != other.secret) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"type_ref\":")?;
        appendEscapedJsonOwned(&out, _.type_ref)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"default_value\":")?;
        appendEscapedJsonOwned(&out, _.default_value)?;
        out.appendByte(',')?;
        out.appendSlice("\"inaccessible\":")?;
        out.appendSlice(if (_.inaccessible) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"secret\":")?;
        out.appendSlice(if (_.secret) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicInterfaceMeta {
    pub name: string = "";
    pub description: string = "";
    pub field_count: usize = 0;
    pub implementor_count: usize = 0;
    pub inaccessible: bool = false;

    pub static fn init(): DynamicInterfaceMeta { return DynamicInterfaceMeta{}; }

    pub fn withName(*_, val: string): *DynamicInterfaceMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *DynamicInterfaceMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withFieldCount(*_, val: usize): *DynamicInterfaceMeta {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn withImplementorCount(*_, val: usize): *DynamicInterfaceMeta {
        _.implementor_count = val;
        return _;
    }

    pub fn getImplementorCount(): usize {
        return _.implementor_count;
    }

    pub fn withInaccessible(*_, val: bool): *DynamicInterfaceMeta {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.field_count = 0;
        _.implementor_count = 0;
        _.inaccessible = false;
    }

    pub fn eql(other: DynamicInterfaceMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.field_count != other.field_count) { return false; }
        if (_.implementor_count != other.implementor_count) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"field_count\":")?;
        pushGqlU64(&out, _.field_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"implementor_count\":")?;
        pushGqlU64(&out, _.implementor_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"inaccessible\":")?;
        out.appendSlice(if (_.inaccessible) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicUnionMeta {
    pub name: string = "";
    pub description: string = "";
    pub member_count: usize = 0;
    pub inaccessible: bool = false;

    pub static fn init(): DynamicUnionMeta { return DynamicUnionMeta{}; }

    pub fn withName(*_, val: string): *DynamicUnionMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *DynamicUnionMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withMemberCount(*_, val: usize): *DynamicUnionMeta {
        _.member_count = val;
        return _;
    }

    pub fn getMemberCount(): usize {
        return _.member_count;
    }

    pub fn withInaccessible(*_, val: bool): *DynamicUnionMeta {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.member_count = 0;
        _.inaccessible = false;
    }

    pub fn eql(other: DynamicUnionMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.member_count != other.member_count) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"member_count\":")?;
        pushGqlU64(&out, _.member_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"inaccessible\":")?;
        out.appendSlice(if (_.inaccessible) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicEnumMeta {
    pub name: string = "";
    pub description: string = "";
    pub item_count: usize = 0;
    pub inaccessible: bool = false;

    pub static fn init(): DynamicEnumMeta { return DynamicEnumMeta{}; }

    pub fn withName(*_, val: string): *DynamicEnumMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *DynamicEnumMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withItemCount(*_, val: usize): *DynamicEnumMeta {
        _.item_count = val;
        return _;
    }

    pub fn getItemCount(): usize {
        return _.item_count;
    }

    pub fn withInaccessible(*_, val: bool): *DynamicEnumMeta {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.item_count = 0;
        _.inaccessible = false;
    }

    pub fn eql(other: DynamicEnumMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.item_count != other.item_count) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"item_count\":")?;
        pushGqlU64(&out, _.item_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"inaccessible\":")?;
        out.appendSlice(if (_.inaccessible) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicInputObjectMeta {
    pub name: string = "";
    pub description: string = "";
    pub field_count: usize = 0;
    pub oneof: bool = false;
    pub inaccessible: bool = false;

    pub static fn init(): DynamicInputObjectMeta { return DynamicInputObjectMeta{}; }

    pub fn withName(*_, val: string): *DynamicInputObjectMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *DynamicInputObjectMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withFieldCount(*_, val: usize): *DynamicInputObjectMeta {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn withOneof(*_, val: bool): *DynamicInputObjectMeta {
        _.oneof = val;
        return _;
    }

    pub fn getOneof(): bool {
        return _.oneof;
    }

    pub fn withInaccessible(*_, val: bool): *DynamicInputObjectMeta {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.field_count = 0;
        _.oneof = false;
        _.inaccessible = false;
    }

    pub fn eql(other: DynamicInputObjectMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.field_count != other.field_count) { return false; }
        if (_.oneof != other.oneof) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"field_count\":")?;
        pushGqlU64(&out, _.field_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"oneof\":")?;
        out.appendSlice(if (_.oneof) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"inaccessible\":")?;
        out.appendSlice(if (_.inaccessible) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicScalarMeta {
    pub name: string = "";
    pub description: string = "";
    pub specified_by_url: string = "";
    pub inaccessible: bool = false;

    pub static fn init(): DynamicScalarMeta { return DynamicScalarMeta{}; }

    pub fn withName(*_, val: string): *DynamicScalarMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *DynamicScalarMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withSpecifiedByUrl(*_, val: string): *DynamicScalarMeta {
        _.specified_by_url = val;
        return _;
    }

    pub fn getSpecifiedByUrl(): string {
        return _.specified_by_url;
    }

    pub fn withInaccessible(*_, val: bool): *DynamicScalarMeta {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.specified_by_url = "";
        _.inaccessible = false;
    }

    pub fn eql(other: DynamicScalarMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.specified_by_url, other.specified_by_url)) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"specified_by_url\":")?;
        appendEscapedJsonOwned(&out, _.specified_by_url)?;
        out.appendByte(',')?;
        out.appendSlice("\"inaccessible\":")?;
        out.appendSlice(if (_.inaccessible) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicSubscriptionMeta {
    pub name: string = "";
    pub description: string = "";
    pub field_count: usize = 0;
    pub max_subscribers: usize = 1024;

    pub static fn init(): DynamicSubscriptionMeta { return DynamicSubscriptionMeta{}; }

    pub fn withName(*_, val: string): *DynamicSubscriptionMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *DynamicSubscriptionMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withFieldCount(*_, val: usize): *DynamicSubscriptionMeta {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn withMaxSubscribers(*_, val: usize): *DynamicSubscriptionMeta {
        _.max_subscribers = val;
        return _;
    }

    pub fn getMaxSubscribers(): usize {
        return _.max_subscribers;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.field_count = 0;
        _.max_subscribers = 1024;
    }

    pub fn eql(other: DynamicSubscriptionMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.field_count != other.field_count) { return false; }
        if (_.max_subscribers != other.max_subscribers) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendEscapedJsonOwned(&out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendEscapedJsonOwned(&out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"field_count\":")?;
        pushGqlU64(&out, _.field_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_subscribers\":")?;
        pushGqlU64(&out, _.max_subscribers as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct DynamicSchemaConfig {
    pub query_type: string = "Query";
    pub mutation_type: string = "";
    pub subscription_type: string = "";
    pub enable_federation: bool = false;
    pub max_depth: usize = 32;
    pub max_complexity: usize = 1000;
    pub disable_introspection: bool = false;

    pub static fn init(): DynamicSchemaConfig { return DynamicSchemaConfig{}; }

    pub fn withQueryType(*_, val: string): *DynamicSchemaConfig {
        _.query_type = val;
        return _;
    }

    pub fn getQueryType(): string {
        return _.query_type;
    }

    pub fn withMutationType(*_, val: string): *DynamicSchemaConfig {
        _.mutation_type = val;
        return _;
    }

    pub fn getMutationType(): string {
        return _.mutation_type;
    }

    pub fn withSubscriptionType(*_, val: string): *DynamicSchemaConfig {
        _.subscription_type = val;
        return _;
    }

    pub fn getSubscriptionType(): string {
        return _.subscription_type;
    }

    pub fn withEnableFederation(*_, val: bool): *DynamicSchemaConfig {
        _.enable_federation = val;
        return _;
    }

    pub fn getEnableFederation(): bool {
        return _.enable_federation;
    }

    pub fn withMaxDepth(*_, val: usize): *DynamicSchemaConfig {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn withMaxComplexity(*_, val: usize): *DynamicSchemaConfig {
        _.max_complexity = val;
        return _;
    }

    pub fn getMaxComplexity(): usize {
        return _.max_complexity;
    }

    pub fn withDisableIntrospection(*_, val: bool): *DynamicSchemaConfig {
        _.disable_introspection = val;
        return _;
    }

    pub fn getDisableIntrospection(): bool {
        return _.disable_introspection;
    }

    pub fn reset(*_) {
        _.query_type = "Query";
        _.mutation_type = "";
        _.subscription_type = "";
        _.enable_federation = false;
        _.max_depth = 32;
        _.max_complexity = 1000;
        _.disable_introspection = false;
    }

    pub fn eql(other: DynamicSchemaConfig): bool {
        if (!std.mem.eql(u8, _.query_type, other.query_type)) { return false; }
        if (!std.mem.eql(u8, _.mutation_type, other.mutation_type)) { return false; }
        if (!std.mem.eql(u8, _.subscription_type, other.subscription_type)) { return false; }
        if (_.enable_federation != other.enable_federation) { return false; }
        if (_.max_depth != other.max_depth) { return false; }
        if (_.max_complexity != other.max_complexity) { return false; }
        if (_.disable_introspection != other.disable_introspection) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"query_type\":")?;
        appendEscapedJsonOwned(&out, _.query_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"mutation_type\":")?;
        appendEscapedJsonOwned(&out, _.mutation_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"subscription_type\":")?;
        appendEscapedJsonOwned(&out, _.subscription_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"enable_federation\":")?;
        out.appendSlice(if (_.enable_federation) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"max_depth\":")?;
        pushGqlU64(&out, _.max_depth as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_complexity\":")?;
        pushGqlU64(&out, _.max_complexity as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"disable_introspection\":")?;
        out.appendSlice(if (_.disable_introspection) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

