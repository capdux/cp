// Dynamic GraphQL Resolver Contexts, Input Accessors, and Subscription Stream Dispatch DTOs
const std = @import("std");
import { GqlErr, appendEscapedJsonString } from "./value.cp";

fn pushGqlU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushGqlI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct DynFieldContextMeta {
    pub parent_type: string = "";
    pub field_name: string = "";
    pub arg_count: usize = 0;
    pub has_parent_val: bool = true;
    pub depth: usize = 1;

    pub static fn init(): DynFieldContextMeta { return DynFieldContextMeta{}; }

    pub fn withParentType(*_, val: string): *DynFieldContextMeta {
        _.parent_type = val;
        return _;
    }

    pub fn getParentType(): string {
        return _.parent_type;
    }

    pub fn withFieldName(*_, val: string): *DynFieldContextMeta {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withArgCount(*_, val: usize): *DynFieldContextMeta {
        _.arg_count = val;
        return _;
    }

    pub fn getArgCount(): usize {
        return _.arg_count;
    }

    pub fn withHasParentVal(*_, val: bool): *DynFieldContextMeta {
        _.has_parent_val = val;
        return _;
    }

    pub fn getHasParentVal(): bool {
        return _.has_parent_val;
    }

    pub fn withDepth(*_, val: usize): *DynFieldContextMeta {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn reset(*_) {
        _.parent_type = "";
        _.field_name = "";
        _.arg_count = 0;
        _.has_parent_val = true;
        _.depth = 1;
    }

    pub fn eql(other: DynFieldContextMeta): bool {
        if (!std.mem.eql(u8, _.parent_type, other.parent_type)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.arg_count != other.arg_count) { return false; }
        if (_.has_parent_val != other.has_parent_val) { return false; }
        if (_.depth != other.depth) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"parent_type\":")?;
        appendEscapedJsonString(alloc, &out, _.parent_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_count\":")?;
        pushGqlU64(alloc, &out, _.arg_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_parent_val\":")?;
        out.appendSlice(alloc, if (_.has_parent_val) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynArgAccessorMeta {
    pub arg_name: string = "";
    pub type_name: string = "String";
    pub present: bool = true;
    pub is_null: bool = false;
    pub used_default: bool = false;

    pub static fn init(): DynArgAccessorMeta { return DynArgAccessorMeta{}; }

    pub fn withArgName(*_, val: string): *DynArgAccessorMeta {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn withTypeName(*_, val: string): *DynArgAccessorMeta {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withPresent(*_, val: bool): *DynArgAccessorMeta {
        _.present = val;
        return _;
    }

    pub fn getPresent(): bool {
        return _.present;
    }

    pub fn withIsNull(*_, val: bool): *DynArgAccessorMeta {
        _.is_null = val;
        return _;
    }

    pub fn getIsNull(): bool {
        return _.is_null;
    }

    pub fn withUsedDefault(*_, val: bool): *DynArgAccessorMeta {
        _.used_default = val;
        return _;
    }

    pub fn getUsedDefault(): bool {
        return _.used_default;
    }

    pub fn reset(*_) {
        _.arg_name = "";
        _.type_name = "String";
        _.present = true;
        _.is_null = false;
        _.used_default = false;
    }

    pub fn eql(other: DynArgAccessorMeta): bool {
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.present != other.present) { return false; }
        if (_.is_null != other.is_null) { return false; }
        if (_.used_default != other.used_default) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"arg_name\":")?;
        appendEscapedJsonString(alloc, &out, _.arg_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"present\":")?;
        out.appendSlice(alloc, if (_.present) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_null\":")?;
        out.appendSlice(alloc, if (_.is_null) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"used_default\":")?;
        out.appendSlice(alloc, if (_.used_default) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynParentValueMeta {
    pub type_name: string = "";
    pub is_object: bool = true;
    pub is_list: bool = false;
    pub field_count: usize = 0;

    pub static fn init(): DynParentValueMeta { return DynParentValueMeta{}; }

    pub fn withTypeName(*_, val: string): *DynParentValueMeta {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withIsObject(*_, val: bool): *DynParentValueMeta {
        _.is_object = val;
        return _;
    }

    pub fn getIsObject(): bool {
        return _.is_object;
    }

    pub fn withIsList(*_, val: bool): *DynParentValueMeta {
        _.is_list = val;
        return _;
    }

    pub fn getIsList(): bool {
        return _.is_list;
    }

    pub fn withFieldCount(*_, val: usize): *DynParentValueMeta {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.is_object = true;
        _.is_list = false;
        _.field_count = 0;
    }

    pub fn eql(other: DynParentValueMeta): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.is_object != other.is_object) { return false; }
        if (_.is_list != other.is_list) { return false; }
        if (_.field_count != other.field_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_object\":")?;
        out.appendSlice(alloc, if (_.is_object) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_list\":")?;
        out.appendSlice(alloc, if (_.is_list) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_count\":")?;
        pushGqlU64(alloc, &out, _.field_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynResolveResultMeta {
    pub field_name: string = "";
    pub ok: bool = true;
    pub is_null: bool = false;
    pub duration_us: u64 = 0;

    pub static fn init(): DynResolveResultMeta { return DynResolveResultMeta{}; }

    pub fn withFieldName(*_, val: string): *DynResolveResultMeta {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withOk(*_, val: bool): *DynResolveResultMeta {
        _.ok = val;
        return _;
    }

    pub fn getOk(): bool {
        return _.ok;
    }

    pub fn withIsNull(*_, val: bool): *DynResolveResultMeta {
        _.is_null = val;
        return _;
    }

    pub fn getIsNull(): bool {
        return _.is_null;
    }

    pub fn withDurationUs(*_, val: u64): *DynResolveResultMeta {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.ok = true;
        _.is_null = false;
        _.duration_us = 0;
    }

    pub fn eql(other: DynResolveResultMeta): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.ok != other.ok) { return false; }
        if (_.is_null != other.is_null) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ok\":")?;
        out.appendSlice(alloc, if (_.ok) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_null\":")?;
        out.appendSlice(alloc, if (_.is_null) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynSubscriptionStream {
    pub field_name: string = "";
    pub subscriber_id: string = "";
    pub active: bool = true;
    pub items_sent: u64 = 0;

    pub static fn init(): DynSubscriptionStream { return DynSubscriptionStream{}; }

    pub fn withFieldName(*_, val: string): *DynSubscriptionStream {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withSubscriberId(*_, val: string): *DynSubscriptionStream {
        _.subscriber_id = val;
        return _;
    }

    pub fn getSubscriberId(): string {
        return _.subscriber_id;
    }

    pub fn withActive(*_, val: bool): *DynSubscriptionStream {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn withItemsSent(*_, val: u64): *DynSubscriptionStream {
        _.items_sent = val;
        return _;
    }

    pub fn getItemsSent(): u64 {
        return _.items_sent;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.subscriber_id = "";
        _.active = true;
        _.items_sent = 0;
    }

    pub fn eql(other: DynSubscriptionStream): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.subscriber_id, other.subscriber_id)) { return false; }
        if (_.active != other.active) { return false; }
        if (_.items_sent != other.items_sent) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscriber_id\":")?;
        appendEscapedJsonString(alloc, &out, _.subscriber_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active\":")?;
        out.appendSlice(alloc, if (_.active) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"items_sent\":")?;
        pushGqlU64(alloc, &out, _.items_sent as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynInterfaceDispatch {
    pub interface_name: string = "";
    pub resolved_type: string = "";
    pub valid_impl: bool = true;

    pub static fn init(): DynInterfaceDispatch { return DynInterfaceDispatch{}; }

    pub fn withInterfaceName(*_, val: string): *DynInterfaceDispatch {
        _.interface_name = val;
        return _;
    }

    pub fn getInterfaceName(): string {
        return _.interface_name;
    }

    pub fn withResolvedType(*_, val: string): *DynInterfaceDispatch {
        _.resolved_type = val;
        return _;
    }

    pub fn getResolvedType(): string {
        return _.resolved_type;
    }

    pub fn withValidImpl(*_, val: bool): *DynInterfaceDispatch {
        _.valid_impl = val;
        return _;
    }

    pub fn getValidImpl(): bool {
        return _.valid_impl;
    }

    pub fn reset(*_) {
        _.interface_name = "";
        _.resolved_type = "";
        _.valid_impl = true;
    }

    pub fn eql(other: DynInterfaceDispatch): bool {
        if (!std.mem.eql(u8, _.interface_name, other.interface_name)) { return false; }
        if (!std.mem.eql(u8, _.resolved_type, other.resolved_type)) { return false; }
        if (_.valid_impl != other.valid_impl) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"interface_name\":")?;
        appendEscapedJsonString(alloc, &out, _.interface_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resolved_type\":")?;
        appendEscapedJsonString(alloc, &out, _.resolved_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid_impl\":")?;
        out.appendSlice(alloc, if (_.valid_impl) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynUnionDispatch {
    pub union_name: string = "";
    pub resolved_type: string = "";
    pub valid_member: bool = true;

    pub static fn init(): DynUnionDispatch { return DynUnionDispatch{}; }

    pub fn withUnionName(*_, val: string): *DynUnionDispatch {
        _.union_name = val;
        return _;
    }

    pub fn getUnionName(): string {
        return _.union_name;
    }

    pub fn withResolvedType(*_, val: string): *DynUnionDispatch {
        _.resolved_type = val;
        return _;
    }

    pub fn getResolvedType(): string {
        return _.resolved_type;
    }

    pub fn withValidMember(*_, val: bool): *DynUnionDispatch {
        _.valid_member = val;
        return _;
    }

    pub fn getValidMember(): bool {
        return _.valid_member;
    }

    pub fn reset(*_) {
        _.union_name = "";
        _.resolved_type = "";
        _.valid_member = true;
    }

    pub fn eql(other: DynUnionDispatch): bool {
        if (!std.mem.eql(u8, _.union_name, other.union_name)) { return false; }
        if (!std.mem.eql(u8, _.resolved_type, other.resolved_type)) { return false; }
        if (_.valid_member != other.valid_member) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"union_name\":")?;
        appendEscapedJsonString(alloc, &out, _.union_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resolved_type\":")?;
        appendEscapedJsonString(alloc, &out, _.resolved_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid_member\":")?;
        out.appendSlice(alloc, if (_.valid_member) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynInputObjectReader {
    pub type_name: string = "";
    pub field_count: usize = 0;
    pub oneof_active: bool = false;
    pub valid: bool = true;

    pub static fn init(): DynInputObjectReader { return DynInputObjectReader{}; }

    pub fn withTypeName(*_, val: string): *DynInputObjectReader {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFieldCount(*_, val: usize): *DynInputObjectReader {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn withOneofActive(*_, val: bool): *DynInputObjectReader {
        _.oneof_active = val;
        return _;
    }

    pub fn getOneofActive(): bool {
        return _.oneof_active;
    }

    pub fn withValid(*_, val: bool): *DynInputObjectReader {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.field_count = 0;
        _.oneof_active = false;
        _.valid = true;
    }

    pub fn eql(other: DynInputObjectReader): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.field_count != other.field_count) { return false; }
        if (_.oneof_active != other.oneof_active) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_count\":")?;
        pushGqlU64(alloc, &out, _.field_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"oneof_active\":")?;
        out.appendSlice(alloc, if (_.oneof_active) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynEnumValidator {
    pub enum_name: string = "";
    pub value_name: string = "";
    pub valid: bool = true;

    pub static fn init(): DynEnumValidator { return DynEnumValidator{}; }

    pub fn withEnumName(*_, val: string): *DynEnumValidator {
        _.enum_name = val;
        return _;
    }

    pub fn getEnumName(): string {
        return _.enum_name;
    }

    pub fn withValueName(*_, val: string): *DynEnumValidator {
        _.value_name = val;
        return _;
    }

    pub fn getValueName(): string {
        return _.value_name;
    }

    pub fn withValid(*_, val: bool): *DynEnumValidator {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.enum_name = "";
        _.value_name = "";
        _.valid = true;
    }

    pub fn eql(other: DynEnumValidator): bool {
        if (!std.mem.eql(u8, _.enum_name, other.enum_name)) { return false; }
        if (!std.mem.eql(u8, _.value_name, other.value_name)) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"enum_name\":")?;
        appendEscapedJsonString(alloc, &out, _.enum_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"value_name\":")?;
        appendEscapedJsonString(alloc, &out, _.value_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynScalarValidator {
    pub scalar_name: string = "";
    pub raw_len: usize = 0;
    pub valid: bool = true;

    pub static fn init(): DynScalarValidator { return DynScalarValidator{}; }

    pub fn withScalarName(*_, val: string): *DynScalarValidator {
        _.scalar_name = val;
        return _;
    }

    pub fn getScalarName(): string {
        return _.scalar_name;
    }

    pub fn withRawLen(*_, val: usize): *DynScalarValidator {
        _.raw_len = val;
        return _;
    }

    pub fn getRawLen(): usize {
        return _.raw_len;
    }

    pub fn withValid(*_, val: bool): *DynScalarValidator {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.scalar_name = "";
        _.raw_len = 0;
        _.valid = true;
    }

    pub fn eql(other: DynScalarValidator): bool {
        if (!std.mem.eql(u8, _.scalar_name, other.scalar_name)) { return false; }
        if (_.raw_len != other.raw_len) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"scalar_name\":")?;
        appendEscapedJsonString(alloc, &out, _.scalar_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"raw_len\":")?;
        pushGqlU64(alloc, &out, _.raw_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynSchemaBuildStats {
    pub objects: usize = 0;
    pub interfaces: usize = 0;
    pub unions: usize = 0;
    pub enums: usize = 0;
    pub scalars: usize = 0;
    pub inputs: usize = 0;

    pub static fn init(): DynSchemaBuildStats { return DynSchemaBuildStats{}; }

    pub fn withObjects(*_, val: usize): *DynSchemaBuildStats {
        _.objects = val;
        return _;
    }

    pub fn getObjects(): usize {
        return _.objects;
    }

    pub fn withInterfaces(*_, val: usize): *DynSchemaBuildStats {
        _.interfaces = val;
        return _;
    }

    pub fn getInterfaces(): usize {
        return _.interfaces;
    }

    pub fn withUnions(*_, val: usize): *DynSchemaBuildStats {
        _.unions = val;
        return _;
    }

    pub fn getUnions(): usize {
        return _.unions;
    }

    pub fn withEnums(*_, val: usize): *DynSchemaBuildStats {
        _.enums = val;
        return _;
    }

    pub fn getEnums(): usize {
        return _.enums;
    }

    pub fn withScalars(*_, val: usize): *DynSchemaBuildStats {
        _.scalars = val;
        return _;
    }

    pub fn getScalars(): usize {
        return _.scalars;
    }

    pub fn withInputs(*_, val: usize): *DynSchemaBuildStats {
        _.inputs = val;
        return _;
    }

    pub fn getInputs(): usize {
        return _.inputs;
    }

    pub fn reset(*_) {
        _.objects = 0;
        _.interfaces = 0;
        _.unions = 0;
        _.enums = 0;
        _.scalars = 0;
        _.inputs = 0;
    }

    pub fn eql(other: DynSchemaBuildStats): bool {
        if (_.objects != other.objects) { return false; }
        if (_.interfaces != other.interfaces) { return false; }
        if (_.unions != other.unions) { return false; }
        if (_.enums != other.enums) { return false; }
        if (_.scalars != other.scalars) { return false; }
        if (_.inputs != other.inputs) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"objects\":")?;
        pushGqlU64(alloc, &out, _.objects as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"interfaces\":")?;
        pushGqlU64(alloc, &out, _.interfaces as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unions\":")?;
        pushGqlU64(alloc, &out, _.unions as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enums\":")?;
        pushGqlU64(alloc, &out, _.enums as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"scalars\":")?;
        pushGqlU64(alloc, &out, _.scalars as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inputs\":")?;
        pushGqlU64(alloc, &out, _.inputs as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynEntityResolverMeta {
    pub typename: string = "";
    pub key_count: usize = 1;
    pub resolved: bool = true;
    pub duration_us: u64 = 0;

    pub static fn init(): DynEntityResolverMeta { return DynEntityResolverMeta{}; }

    pub fn withTypename(*_, val: string): *DynEntityResolverMeta {
        _.typename = val;
        return _;
    }

    pub fn getTypename(): string {
        return _.typename;
    }

    pub fn withKeyCount(*_, val: usize): *DynEntityResolverMeta {
        _.key_count = val;
        return _;
    }

    pub fn getKeyCount(): usize {
        return _.key_count;
    }

    pub fn withResolved(*_, val: bool): *DynEntityResolverMeta {
        _.resolved = val;
        return _;
    }

    pub fn getResolved(): bool {
        return _.resolved;
    }

    pub fn withDurationUs(*_, val: u64): *DynEntityResolverMeta {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn reset(*_) {
        _.typename = "";
        _.key_count = 1;
        _.resolved = true;
        _.duration_us = 0;
    }

    pub fn eql(other: DynEntityResolverMeta): bool {
        if (!std.mem.eql(u8, _.typename, other.typename)) { return false; }
        if (_.key_count != other.key_count) { return false; }
        if (_.resolved != other.resolved) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"typename\":")?;
        appendEscapedJsonString(alloc, &out, _.typename)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key_count\":")?;
        pushGqlU64(alloc, &out, _.key_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resolved\":")?;
        out.appendSlice(alloc, if (_.resolved) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynDirectiveHookMeta {
    pub directive_name: string = "";
    pub target_field: string = "";
    pub invoked: bool = false;
    pub modified: bool = false;

    pub static fn init(): DynDirectiveHookMeta { return DynDirectiveHookMeta{}; }

    pub fn withDirectiveName(*_, val: string): *DynDirectiveHookMeta {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withTargetField(*_, val: string): *DynDirectiveHookMeta {
        _.target_field = val;
        return _;
    }

    pub fn getTargetField(): string {
        return _.target_field;
    }

    pub fn withInvoked(*_, val: bool): *DynDirectiveHookMeta {
        _.invoked = val;
        return _;
    }

    pub fn getInvoked(): bool {
        return _.invoked;
    }

    pub fn withModified(*_, val: bool): *DynDirectiveHookMeta {
        _.modified = val;
        return _;
    }

    pub fn getModified(): bool {
        return _.modified;
    }

    pub fn reset(*_) {
        _.directive_name = "";
        _.target_field = "";
        _.invoked = false;
        _.modified = false;
    }

    pub fn eql(other: DynDirectiveHookMeta): bool {
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (!std.mem.eql(u8, _.target_field, other.target_field)) { return false; }
        if (_.invoked != other.invoked) { return false; }
        if (_.modified != other.modified) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"directive_name\":")?;
        appendEscapedJsonString(alloc, &out, _.directive_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"target_field\":")?;
        appendEscapedJsonString(alloc, &out, _.target_field)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"invoked\":")?;
        out.appendSlice(alloc, if (_.invoked) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"modified\":")?;
        out.appendSlice(alloc, if (_.modified) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DynBatchResolverMeta {
    pub field_name: string = "";
    pub batch_size: usize = 0;
    pub duration_us: u64 = 0;
    pub cache_hits: usize = 0;

    pub static fn init(): DynBatchResolverMeta { return DynBatchResolverMeta{}; }

    pub fn withFieldName(*_, val: string): *DynBatchResolverMeta {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withBatchSize(*_, val: usize): *DynBatchResolverMeta {
        _.batch_size = val;
        return _;
    }

    pub fn getBatchSize(): usize {
        return _.batch_size;
    }

    pub fn withDurationUs(*_, val: u64): *DynBatchResolverMeta {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn withCacheHits(*_, val: usize): *DynBatchResolverMeta {
        _.cache_hits = val;
        return _;
    }

    pub fn getCacheHits(): usize {
        return _.cache_hits;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.batch_size = 0;
        _.duration_us = 0;
        _.cache_hits = 0;
    }

    pub fn eql(other: DynBatchResolverMeta): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.batch_size != other.batch_size) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        if (_.cache_hits != other.cache_hits) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batch_size\":")?;
        pushGqlU64(alloc, &out, _.batch_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_hits\":")?;
        pushGqlU64(alloc, &out, _.cache_hits as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

