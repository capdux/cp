// GraphQL Introspection System Model (__Schema, __Type, __Field, __InputValue, __EnumValue, __Directive)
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

pub struct IntrospectionSchema {
    pub description: string = "";
    pub query_type_name: string = "Query";
    pub mutation_type_name: string = "";
    pub subscription_type_name: string = "";
    pub type_count: usize = 0;
    pub directive_count: usize = 0;

    pub static fn init(): IntrospectionSchema { return IntrospectionSchema{}; }

    pub fn withDescription(*_, val: string): *IntrospectionSchema {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withQueryTypeName(*_, val: string): *IntrospectionSchema {
        _.query_type_name = val;
        return _;
    }

    pub fn getQueryTypeName(): string {
        return _.query_type_name;
    }

    pub fn withMutationTypeName(*_, val: string): *IntrospectionSchema {
        _.mutation_type_name = val;
        return _;
    }

    pub fn getMutationTypeName(): string {
        return _.mutation_type_name;
    }

    pub fn withSubscriptionTypeName(*_, val: string): *IntrospectionSchema {
        _.subscription_type_name = val;
        return _;
    }

    pub fn getSubscriptionTypeName(): string {
        return _.subscription_type_name;
    }

    pub fn withTypeCount(*_, val: usize): *IntrospectionSchema {
        _.type_count = val;
        return _;
    }

    pub fn getTypeCount(): usize {
        return _.type_count;
    }

    pub fn withDirectiveCount(*_, val: usize): *IntrospectionSchema {
        _.directive_count = val;
        return _;
    }

    pub fn getDirectiveCount(): usize {
        return _.directive_count;
    }

    pub fn reset(*_) {
        _.description = "";
        _.query_type_name = "Query";
        _.mutation_type_name = "";
        _.subscription_type_name = "";
        _.type_count = 0;
        _.directive_count = 0;
    }

    pub fn eql(other: IntrospectionSchema): bool {
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.query_type_name, other.query_type_name)) { return false; }
        if (!std.mem.eql(u8, _.mutation_type_name, other.mutation_type_name)) { return false; }
        if (!std.mem.eql(u8, _.subscription_type_name, other.subscription_type_name)) { return false; }
        if (_.type_count != other.type_count) { return false; }
        if (_.directive_count != other.directive_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendEscapedJsonString(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"query_type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.query_type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"mutation_type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.mutation_type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscription_type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.subscription_type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_count\":")?;
        pushGqlU64(alloc, &out, _.type_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directive_count\":")?;
        pushGqlU64(alloc, &out, _.directive_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionType {
    pub kind: string = "OBJECT";
    pub name: string = "";
    pub description: string = "";
    pub specified_by_url: string = "";
    pub is_one_of: bool = false;
    pub field_count: usize = 0;

    pub static fn init(): IntrospectionType { return IntrospectionType{}; }

    pub fn withKind(*_, val: string): *IntrospectionType {
        _.kind = val;
        return _;
    }

    pub fn getKind(): string {
        return _.kind;
    }

    pub fn withName(*_, val: string): *IntrospectionType {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *IntrospectionType {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withSpecifiedByUrl(*_, val: string): *IntrospectionType {
        _.specified_by_url = val;
        return _;
    }

    pub fn getSpecifiedByUrl(): string {
        return _.specified_by_url;
    }

    pub fn withIsOneOf(*_, val: bool): *IntrospectionType {
        _.is_one_of = val;
        return _;
    }

    pub fn getIsOneOf(): bool {
        return _.is_one_of;
    }

    pub fn withFieldCount(*_, val: usize): *IntrospectionType {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn reset(*_) {
        _.kind = "OBJECT";
        _.name = "";
        _.description = "";
        _.specified_by_url = "";
        _.is_one_of = false;
        _.field_count = 0;
    }

    pub fn eql(other: IntrospectionType): bool {
        if (!std.mem.eql(u8, _.kind, other.kind)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.specified_by_url, other.specified_by_url)) { return false; }
        if (_.is_one_of != other.is_one_of) { return false; }
        if (_.field_count != other.field_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"kind\":")?;
        appendEscapedJsonString(alloc, &out, _.kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendEscapedJsonString(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"specified_by_url\":")?;
        appendEscapedJsonString(alloc, &out, _.specified_by_url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_one_of\":")?;
        out.appendSlice(alloc, if (_.is_one_of) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_count\":")?;
        pushGqlU64(alloc, &out, _.field_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionField {
    pub name: string = "";
    pub description: string = "";
    pub type_name: string = "";
    pub is_deprecated: bool = false;
    pub deprecation_reason: string = "";
    pub arg_count: usize = 0;

    pub static fn init(): IntrospectionField { return IntrospectionField{}; }

    pub fn withName(*_, val: string): *IntrospectionField {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *IntrospectionField {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withTypeName(*_, val: string): *IntrospectionField {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withIsDeprecated(*_, val: bool): *IntrospectionField {
        _.is_deprecated = val;
        return _;
    }

    pub fn getIsDeprecated(): bool {
        return _.is_deprecated;
    }

    pub fn withDeprecationReason(*_, val: string): *IntrospectionField {
        _.deprecation_reason = val;
        return _;
    }

    pub fn getDeprecationReason(): string {
        return _.deprecation_reason;
    }

    pub fn withArgCount(*_, val: usize): *IntrospectionField {
        _.arg_count = val;
        return _;
    }

    pub fn getArgCount(): usize {
        return _.arg_count;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.type_name = "";
        _.is_deprecated = false;
        _.deprecation_reason = "";
        _.arg_count = 0;
    }

    pub fn eql(other: IntrospectionField): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.is_deprecated != other.is_deprecated) { return false; }
        if (!std.mem.eql(u8, _.deprecation_reason, other.deprecation_reason)) { return false; }
        if (_.arg_count != other.arg_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendEscapedJsonString(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_deprecated\":")?;
        out.appendSlice(alloc, if (_.is_deprecated) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deprecation_reason\":")?;
        appendEscapedJsonString(alloc, &out, _.deprecation_reason)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_count\":")?;
        pushGqlU64(alloc, &out, _.arg_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionInputValue {
    pub name: string = "";
    pub description: string = "";
    pub type_name: string = "";
    pub default_value: string = "";
    pub is_deprecated: bool = false;
    pub deprecation_reason: string = "";

    pub static fn init(): IntrospectionInputValue { return IntrospectionInputValue{}; }

    pub fn withName(*_, val: string): *IntrospectionInputValue {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *IntrospectionInputValue {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withTypeName(*_, val: string): *IntrospectionInputValue {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withDefaultValue(*_, val: string): *IntrospectionInputValue {
        _.default_value = val;
        return _;
    }

    pub fn getDefaultValue(): string {
        return _.default_value;
    }

    pub fn withIsDeprecated(*_, val: bool): *IntrospectionInputValue {
        _.is_deprecated = val;
        return _;
    }

    pub fn getIsDeprecated(): bool {
        return _.is_deprecated;
    }

    pub fn withDeprecationReason(*_, val: string): *IntrospectionInputValue {
        _.deprecation_reason = val;
        return _;
    }

    pub fn getDeprecationReason(): string {
        return _.deprecation_reason;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.type_name = "";
        _.default_value = "";
        _.is_deprecated = false;
        _.deprecation_reason = "";
    }

    pub fn eql(other: IntrospectionInputValue): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.default_value, other.default_value)) { return false; }
        if (_.is_deprecated != other.is_deprecated) { return false; }
        if (!std.mem.eql(u8, _.deprecation_reason, other.deprecation_reason)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendEscapedJsonString(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"default_value\":")?;
        appendEscapedJsonString(alloc, &out, _.default_value)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_deprecated\":")?;
        out.appendSlice(alloc, if (_.is_deprecated) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deprecation_reason\":")?;
        appendEscapedJsonString(alloc, &out, _.deprecation_reason)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionEnumValue {
    pub name: string = "";
    pub description: string = "";
    pub is_deprecated: bool = false;
    pub deprecation_reason: string = "";

    pub static fn init(): IntrospectionEnumValue { return IntrospectionEnumValue{}; }

    pub fn withName(*_, val: string): *IntrospectionEnumValue {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *IntrospectionEnumValue {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withIsDeprecated(*_, val: bool): *IntrospectionEnumValue {
        _.is_deprecated = val;
        return _;
    }

    pub fn getIsDeprecated(): bool {
        return _.is_deprecated;
    }

    pub fn withDeprecationReason(*_, val: string): *IntrospectionEnumValue {
        _.deprecation_reason = val;
        return _;
    }

    pub fn getDeprecationReason(): string {
        return _.deprecation_reason;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.is_deprecated = false;
        _.deprecation_reason = "";
    }

    pub fn eql(other: IntrospectionEnumValue): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.is_deprecated != other.is_deprecated) { return false; }
        if (!std.mem.eql(u8, _.deprecation_reason, other.deprecation_reason)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendEscapedJsonString(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_deprecated\":")?;
        out.appendSlice(alloc, if (_.is_deprecated) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deprecation_reason\":")?;
        appendEscapedJsonString(alloc, &out, _.deprecation_reason)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionDirective {
    pub name: string = "";
    pub description: string = "";
    pub is_repeatable: bool = false;
    pub arg_count: usize = 0;
    pub location_mask: u32 = 0;

    pub static fn init(): IntrospectionDirective { return IntrospectionDirective{}; }

    pub fn withName(*_, val: string): *IntrospectionDirective {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *IntrospectionDirective {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withIsRepeatable(*_, val: bool): *IntrospectionDirective {
        _.is_repeatable = val;
        return _;
    }

    pub fn getIsRepeatable(): bool {
        return _.is_repeatable;
    }

    pub fn withArgCount(*_, val: usize): *IntrospectionDirective {
        _.arg_count = val;
        return _;
    }

    pub fn getArgCount(): usize {
        return _.arg_count;
    }

    pub fn withLocationMask(*_, val: u32): *IntrospectionDirective {
        _.location_mask = val;
        return _;
    }

    pub fn getLocationMask(): u32 {
        return _.location_mask;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.is_repeatable = false;
        _.arg_count = 0;
        _.location_mask = 0;
    }

    pub fn eql(other: IntrospectionDirective): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.is_repeatable != other.is_repeatable) { return false; }
        if (_.arg_count != other.arg_count) { return false; }
        if (_.location_mask != other.location_mask) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendEscapedJsonString(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_repeatable\":")?;
        out.appendSlice(alloc, if (_.is_repeatable) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_count\":")?;
        pushGqlU64(alloc, &out, _.arg_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"location_mask\":")?;
        pushGqlU64(alloc, &out, _.location_mask as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionTypeRef {
    pub kind: string = "SCALAR";
    pub name: string = "String";
    pub non_null: bool = false;
    pub is_list: bool = false;
    pub item_non_null: bool = false;

    pub static fn init(): IntrospectionTypeRef { return IntrospectionTypeRef{}; }

    pub fn withKind(*_, val: string): *IntrospectionTypeRef {
        _.kind = val;
        return _;
    }

    pub fn getKind(): string {
        return _.kind;
    }

    pub fn withName(*_, val: string): *IntrospectionTypeRef {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withNonNull(*_, val: bool): *IntrospectionTypeRef {
        _.non_null = val;
        return _;
    }

    pub fn getNonNull(): bool {
        return _.non_null;
    }

    pub fn withIsList(*_, val: bool): *IntrospectionTypeRef {
        _.is_list = val;
        return _;
    }

    pub fn getIsList(): bool {
        return _.is_list;
    }

    pub fn withItemNonNull(*_, val: bool): *IntrospectionTypeRef {
        _.item_non_null = val;
        return _;
    }

    pub fn getItemNonNull(): bool {
        return _.item_non_null;
    }

    pub fn reset(*_) {
        _.kind = "SCALAR";
        _.name = "String";
        _.non_null = false;
        _.is_list = false;
        _.item_non_null = false;
    }

    pub fn eql(other: IntrospectionTypeRef): bool {
        if (!std.mem.eql(u8, _.kind, other.kind)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.non_null != other.non_null) { return false; }
        if (_.is_list != other.is_list) { return false; }
        if (_.item_non_null != other.item_non_null) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"kind\":")?;
        appendEscapedJsonString(alloc, &out, _.kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"non_null\":")?;
        out.appendSlice(alloc, if (_.non_null) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_list\":")?;
        out.appendSlice(alloc, if (_.is_list) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"item_non_null\":")?;
        out.appendSlice(alloc, if (_.item_non_null) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionConfig {
    pub enabled: bool = true;
    pub include_deprecated: bool = false;
    pub federation_enabled: bool = false;
    pub max_depth: usize = 16;

    pub static fn init(): IntrospectionConfig { return IntrospectionConfig{}; }

    pub fn withEnabled(*_, val: bool): *IntrospectionConfig {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn withIncludeDeprecated(*_, val: bool): *IntrospectionConfig {
        _.include_deprecated = val;
        return _;
    }

    pub fn getIncludeDeprecated(): bool {
        return _.include_deprecated;
    }

    pub fn withFederationEnabled(*_, val: bool): *IntrospectionConfig {
        _.federation_enabled = val;
        return _;
    }

    pub fn getFederationEnabled(): bool {
        return _.federation_enabled;
    }

    pub fn withMaxDepth(*_, val: usize): *IntrospectionConfig {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn reset(*_) {
        _.enabled = true;
        _.include_deprecated = false;
        _.federation_enabled = false;
        _.max_depth = 16;
    }

    pub fn eql(other: IntrospectionConfig): bool {
        if (_.enabled != other.enabled) { return false; }
        if (_.include_deprecated != other.include_deprecated) { return false; }
        if (_.federation_enabled != other.federation_enabled) { return false; }
        if (_.max_depth != other.max_depth) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_deprecated\":")?;
        out.appendSlice(alloc, if (_.include_deprecated) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"federation_enabled\":")?;
        out.appendSlice(alloc, if (_.federation_enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_depth\":")?;
        pushGqlU64(alloc, &out, _.max_depth as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionCacheStats {
    pub queries_served: u64 = 0;
    pub cache_hits: u64 = 0;
    pub schema_hash: u64 = 0;
    pub payload_bytes: usize = 0;

    pub static fn init(): IntrospectionCacheStats { return IntrospectionCacheStats{}; }

    pub fn withQueriesServed(*_, val: u64): *IntrospectionCacheStats {
        _.queries_served = val;
        return _;
    }

    pub fn getQueriesServed(): u64 {
        return _.queries_served;
    }

    pub fn withCacheHits(*_, val: u64): *IntrospectionCacheStats {
        _.cache_hits = val;
        return _;
    }

    pub fn getCacheHits(): u64 {
        return _.cache_hits;
    }

    pub fn withSchemaHash(*_, val: u64): *IntrospectionCacheStats {
        _.schema_hash = val;
        return _;
    }

    pub fn getSchemaHash(): u64 {
        return _.schema_hash;
    }

    pub fn withPayloadBytes(*_, val: usize): *IntrospectionCacheStats {
        _.payload_bytes = val;
        return _;
    }

    pub fn getPayloadBytes(): usize {
        return _.payload_bytes;
    }

    pub fn reset(*_) {
        _.queries_served = 0;
        _.cache_hits = 0;
        _.schema_hash = 0;
        _.payload_bytes = 0;
    }

    pub fn eql(other: IntrospectionCacheStats): bool {
        if (_.queries_served != other.queries_served) { return false; }
        if (_.cache_hits != other.cache_hits) { return false; }
        if (_.schema_hash != other.schema_hash) { return false; }
        if (_.payload_bytes != other.payload_bytes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"queries_served\":")?;
        pushGqlU64(alloc, &out, _.queries_served as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_hits\":")?;
        pushGqlU64(alloc, &out, _.cache_hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"schema_hash\":")?;
        pushGqlU64(alloc, &out, _.schema_hash as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"payload_bytes\":")?;
        pushGqlU64(alloc, &out, _.payload_bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveLocationFlags {
    pub query: bool = false;
    pub mutation: bool = false;
    pub subscription: bool = false;
    pub field: bool = true;
    pub fragment_spread: bool = false;
    pub inline_fragment: bool = false;
    pub object: bool = false;

    pub static fn init(): DirectiveLocationFlags { return DirectiveLocationFlags{}; }

    pub fn withQuery(*_, val: bool): *DirectiveLocationFlags {
        _.query = val;
        return _;
    }

    pub fn getQuery(): bool {
        return _.query;
    }

    pub fn withMutation(*_, val: bool): *DirectiveLocationFlags {
        _.mutation = val;
        return _;
    }

    pub fn getMutation(): bool {
        return _.mutation;
    }

    pub fn withSubscription(*_, val: bool): *DirectiveLocationFlags {
        _.subscription = val;
        return _;
    }

    pub fn getSubscription(): bool {
        return _.subscription;
    }

    pub fn withField(*_, val: bool): *DirectiveLocationFlags {
        _.field = val;
        return _;
    }

    pub fn getField(): bool {
        return _.field;
    }

    pub fn withFragmentSpread(*_, val: bool): *DirectiveLocationFlags {
        _.fragment_spread = val;
        return _;
    }

    pub fn getFragmentSpread(): bool {
        return _.fragment_spread;
    }

    pub fn withInlineFragment(*_, val: bool): *DirectiveLocationFlags {
        _.inline_fragment = val;
        return _;
    }

    pub fn getInlineFragment(): bool {
        return _.inline_fragment;
    }

    pub fn withObject(*_, val: bool): *DirectiveLocationFlags {
        _.object = val;
        return _;
    }

    pub fn getObject(): bool {
        return _.object;
    }

    pub fn reset(*_) {
        _.query = false;
        _.mutation = false;
        _.subscription = false;
        _.field = true;
        _.fragment_spread = false;
        _.inline_fragment = false;
        _.object = false;
    }

    pub fn eql(other: DirectiveLocationFlags): bool {
        if (_.query != other.query) { return false; }
        if (_.mutation != other.mutation) { return false; }
        if (_.subscription != other.subscription) { return false; }
        if (_.field != other.field) { return false; }
        if (_.fragment_spread != other.fragment_spread) { return false; }
        if (_.inline_fragment != other.inline_fragment) { return false; }
        if (_.object != other.object) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"query\":")?;
        out.appendSlice(alloc, if (_.query) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"mutation\":")?;
        out.appendSlice(alloc, if (_.mutation) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscription\":")?;
        out.appendSlice(alloc, if (_.subscription) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field\":")?;
        out.appendSlice(alloc, if (_.field) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fragment_spread\":")?;
        out.appendSlice(alloc, if (_.fragment_spread) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inline_fragment\":")?;
        out.appendSlice(alloc, if (_.inline_fragment) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"object\":")?;
        out.appendSlice(alloc, if (_.object) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

