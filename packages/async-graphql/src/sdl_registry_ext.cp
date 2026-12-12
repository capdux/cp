// SDL Export Options, Schema Builder Configuration, Deprecation Info, and Schema Diffing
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

pub struct SdlExportOptionsDto {
    pub sorted_fields: bool = false;
    pub sorted_arguments: bool = false;
    pub sorted_enum_items: bool = false;
    pub federation: bool = false;
    pub prefer_single_line_descriptions: bool = false;
    pub include_specified_by: bool = true;

    pub static fn init(): SdlExportOptionsDto { return SdlExportOptionsDto{}; }

    pub fn withSortedFields(*_, val: bool): *SdlExportOptionsDto {
        _.sorted_fields = val;
        return _;
    }

    pub fn getSortedFields(): bool {
        return _.sorted_fields;
    }

    pub fn withSortedArguments(*_, val: bool): *SdlExportOptionsDto {
        _.sorted_arguments = val;
        return _;
    }

    pub fn getSortedArguments(): bool {
        return _.sorted_arguments;
    }

    pub fn withSortedEnumItems(*_, val: bool): *SdlExportOptionsDto {
        _.sorted_enum_items = val;
        return _;
    }

    pub fn getSortedEnumItems(): bool {
        return _.sorted_enum_items;
    }

    pub fn withFederation(*_, val: bool): *SdlExportOptionsDto {
        _.federation = val;
        return _;
    }

    pub fn getFederation(): bool {
        return _.federation;
    }

    pub fn withPreferSingleLineDescriptions(*_, val: bool): *SdlExportOptionsDto {
        _.prefer_single_line_descriptions = val;
        return _;
    }

    pub fn getPreferSingleLineDescriptions(): bool {
        return _.prefer_single_line_descriptions;
    }

    pub fn withIncludeSpecifiedBy(*_, val: bool): *SdlExportOptionsDto {
        _.include_specified_by = val;
        return _;
    }

    pub fn getIncludeSpecifiedBy(): bool {
        return _.include_specified_by;
    }

    pub fn reset(*_) {
        _.sorted_fields = false;
        _.sorted_arguments = false;
        _.sorted_enum_items = false;
        _.federation = false;
        _.prefer_single_line_descriptions = false;
        _.include_specified_by = true;
    }

    pub fn eql(other: SdlExportOptionsDto): bool {
        if (_.sorted_fields != other.sorted_fields) { return false; }
        if (_.sorted_arguments != other.sorted_arguments) { return false; }
        if (_.sorted_enum_items != other.sorted_enum_items) { return false; }
        if (_.federation != other.federation) { return false; }
        if (_.prefer_single_line_descriptions != other.prefer_single_line_descriptions) { return false; }
        if (_.include_specified_by != other.include_specified_by) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"sorted_fields\":")?;
        out.appendSlice(alloc, if (_.sorted_fields) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sorted_arguments\":")?;
        out.appendSlice(alloc, if (_.sorted_arguments) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sorted_enum_items\":")?;
        out.appendSlice(alloc, if (_.sorted_enum_items) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"federation\":")?;
        out.appendSlice(alloc, if (_.federation) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"prefer_single_line_descriptions\":")?;
        out.appendSlice(alloc, if (_.prefer_single_line_descriptions) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_specified_by\":")?;
        out.appendSlice(alloc, if (_.include_specified_by) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SchemaBuilderConfigDto {
    pub max_depth: usize = 32;
    pub max_complexity: usize = 1000;
    pub max_directives: usize = 64;
    pub enable_federation: bool = false;
    pub enable_subscription_in_federation: bool = false;
    pub disable_introspection: bool = false;
    pub disable_suggestions: bool = false;
    pub validation_mode_fast: bool = false;

    pub static fn init(): SchemaBuilderConfigDto { return SchemaBuilderConfigDto{}; }

    pub fn withMaxDepth(*_, val: usize): *SchemaBuilderConfigDto {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn withMaxComplexity(*_, val: usize): *SchemaBuilderConfigDto {
        _.max_complexity = val;
        return _;
    }

    pub fn getMaxComplexity(): usize {
        return _.max_complexity;
    }

    pub fn withMaxDirectives(*_, val: usize): *SchemaBuilderConfigDto {
        _.max_directives = val;
        return _;
    }

    pub fn getMaxDirectives(): usize {
        return _.max_directives;
    }

    pub fn withEnableFederation(*_, val: bool): *SchemaBuilderConfigDto {
        _.enable_federation = val;
        return _;
    }

    pub fn getEnableFederation(): bool {
        return _.enable_federation;
    }

    pub fn withEnableSubscriptionInFederation(*_, val: bool): *SchemaBuilderConfigDto {
        _.enable_subscription_in_federation = val;
        return _;
    }

    pub fn getEnableSubscriptionInFederation(): bool {
        return _.enable_subscription_in_federation;
    }

    pub fn withDisableIntrospection(*_, val: bool): *SchemaBuilderConfigDto {
        _.disable_introspection = val;
        return _;
    }

    pub fn getDisableIntrospection(): bool {
        return _.disable_introspection;
    }

    pub fn withDisableSuggestions(*_, val: bool): *SchemaBuilderConfigDto {
        _.disable_suggestions = val;
        return _;
    }

    pub fn getDisableSuggestions(): bool {
        return _.disable_suggestions;
    }

    pub fn withValidationModeFast(*_, val: bool): *SchemaBuilderConfigDto {
        _.validation_mode_fast = val;
        return _;
    }

    pub fn getValidationModeFast(): bool {
        return _.validation_mode_fast;
    }

    pub fn reset(*_) {
        _.max_depth = 32;
        _.max_complexity = 1000;
        _.max_directives = 64;
        _.enable_federation = false;
        _.enable_subscription_in_federation = false;
        _.disable_introspection = false;
        _.disable_suggestions = false;
        _.validation_mode_fast = false;
    }

    pub fn eql(other: SchemaBuilderConfigDto): bool {
        if (_.max_depth != other.max_depth) { return false; }
        if (_.max_complexity != other.max_complexity) { return false; }
        if (_.max_directives != other.max_directives) { return false; }
        if (_.enable_federation != other.enable_federation) { return false; }
        if (_.enable_subscription_in_federation != other.enable_subscription_in_federation) { return false; }
        if (_.disable_introspection != other.disable_introspection) { return false; }
        if (_.disable_suggestions != other.disable_suggestions) { return false; }
        if (_.validation_mode_fast != other.validation_mode_fast) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_depth\":")?;
        pushGqlU64(alloc, &out, _.max_depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_complexity\":")?;
        pushGqlU64(alloc, &out, _.max_complexity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_directives\":")?;
        pushGqlU64(alloc, &out, _.max_directives as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enable_federation\":")?;
        out.appendSlice(alloc, if (_.enable_federation) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enable_subscription_in_federation\":")?;
        out.appendSlice(alloc, if (_.enable_subscription_in_federation) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"disable_introspection\":")?;
        out.appendSlice(alloc, if (_.disable_introspection) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"disable_suggestions\":")?;
        out.appendSlice(alloc, if (_.disable_suggestions) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"validation_mode_fast\":")?;
        out.appendSlice(alloc, if (_.validation_mode_fast) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DeprecationRecord {
    pub type_name: string = "";
    pub member_name: string = "";
    pub reason: string = "No longer supported";
    pub is_deprecated: bool = true;

    pub static fn init(): DeprecationRecord { return DeprecationRecord{}; }

    pub fn withTypeName(*_, val: string): *DeprecationRecord {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withMemberName(*_, val: string): *DeprecationRecord {
        _.member_name = val;
        return _;
    }

    pub fn getMemberName(): string {
        return _.member_name;
    }

    pub fn withReason(*_, val: string): *DeprecationRecord {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn withIsDeprecated(*_, val: bool): *DeprecationRecord {
        _.is_deprecated = val;
        return _;
    }

    pub fn getIsDeprecated(): bool {
        return _.is_deprecated;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.member_name = "";
        _.reason = "No longer supported";
        _.is_deprecated = true;
    }

    pub fn eql(other: DeprecationRecord): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.member_name, other.member_name)) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        if (_.is_deprecated != other.is_deprecated) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"member_name\":")?;
        appendEscapedJsonString(alloc, &out, _.member_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reason\":")?;
        appendEscapedJsonString(alloc, &out, _.reason)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_deprecated\":")?;
        out.appendSlice(alloc, if (_.is_deprecated) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct TypeUsageStats {
    pub type_name: string = "";
    pub referenced_by_fields: usize = 0;
    pub referenced_by_args: usize = 0;
    pub reachable: bool = true;

    pub static fn init(): TypeUsageStats { return TypeUsageStats{}; }

    pub fn withTypeName(*_, val: string): *TypeUsageStats {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withReferencedByFields(*_, val: usize): *TypeUsageStats {
        _.referenced_by_fields = val;
        return _;
    }

    pub fn getReferencedByFields(): usize {
        return _.referenced_by_fields;
    }

    pub fn withReferencedByArgs(*_, val: usize): *TypeUsageStats {
        _.referenced_by_args = val;
        return _;
    }

    pub fn getReferencedByArgs(): usize {
        return _.referenced_by_args;
    }

    pub fn withReachable(*_, val: bool): *TypeUsageStats {
        _.reachable = val;
        return _;
    }

    pub fn getReachable(): bool {
        return _.reachable;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.referenced_by_fields = 0;
        _.referenced_by_args = 0;
        _.reachable = true;
    }

    pub fn eql(other: TypeUsageStats): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.referenced_by_fields != other.referenced_by_fields) { return false; }
        if (_.referenced_by_args != other.referenced_by_args) { return false; }
        if (_.reachable != other.reachable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"referenced_by_fields\":")?;
        pushGqlU64(alloc, &out, _.referenced_by_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"referenced_by_args\":")?;
        pushGqlU64(alloc, &out, _.referenced_by_args as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reachable\":")?;
        out.appendSlice(alloc, if (_.reachable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SchemaDiffEntry {
    pub change_kind: string = "ADDED";
    pub path: string = "";
    pub breaking: bool = false;
    pub description: string = "";

    pub static fn init(): SchemaDiffEntry { return SchemaDiffEntry{}; }

    pub fn withChangeKind(*_, val: string): *SchemaDiffEntry {
        _.change_kind = val;
        return _;
    }

    pub fn getChangeKind(): string {
        return _.change_kind;
    }

    pub fn withPath(*_, val: string): *SchemaDiffEntry {
        _.path = val;
        return _;
    }

    pub fn getPath(): string {
        return _.path;
    }

    pub fn withBreaking(*_, val: bool): *SchemaDiffEntry {
        _.breaking = val;
        return _;
    }

    pub fn getBreaking(): bool {
        return _.breaking;
    }

    pub fn withDescription(*_, val: string): *SchemaDiffEntry {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn reset(*_) {
        _.change_kind = "ADDED";
        _.path = "";
        _.breaking = false;
        _.description = "";
    }

    pub fn eql(other: SchemaDiffEntry): bool {
        if (!std.mem.eql(u8, _.change_kind, other.change_kind)) { return false; }
        if (!std.mem.eql(u8, _.path, other.path)) { return false; }
        if (_.breaking != other.breaking) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"change_kind\":")?;
        appendEscapedJsonString(alloc, &out, _.change_kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"path\":")?;
        appendEscapedJsonString(alloc, &out, _.path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"breaking\":")?;
        out.appendSlice(alloc, if (_.breaking) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendEscapedJsonString(alloc, &out, _.description)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ExecutableDocStats {
    pub operations: usize = 0;
    pub fragments: usize = 0;
    pub total_fields: usize = 0;
    pub max_depth: usize = 0;
    pub variables: usize = 0;

    pub static fn init(): ExecutableDocStats { return ExecutableDocStats{}; }

    pub fn withOperations(*_, val: usize): *ExecutableDocStats {
        _.operations = val;
        return _;
    }

    pub fn getOperations(): usize {
        return _.operations;
    }

    pub fn withFragments(*_, val: usize): *ExecutableDocStats {
        _.fragments = val;
        return _;
    }

    pub fn getFragments(): usize {
        return _.fragments;
    }

    pub fn withTotalFields(*_, val: usize): *ExecutableDocStats {
        _.total_fields = val;
        return _;
    }

    pub fn getTotalFields(): usize {
        return _.total_fields;
    }

    pub fn withMaxDepth(*_, val: usize): *ExecutableDocStats {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn withVariables(*_, val: usize): *ExecutableDocStats {
        _.variables = val;
        return _;
    }

    pub fn getVariables(): usize {
        return _.variables;
    }

    pub fn reset(*_) {
        _.operations = 0;
        _.fragments = 0;
        _.total_fields = 0;
        _.max_depth = 0;
        _.variables = 0;
    }

    pub fn eql(other: ExecutableDocStats): bool {
        if (_.operations != other.operations) { return false; }
        if (_.fragments != other.fragments) { return false; }
        if (_.total_fields != other.total_fields) { return false; }
        if (_.max_depth != other.max_depth) { return false; }
        if (_.variables != other.variables) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"operations\":")?;
        pushGqlU64(alloc, &out, _.operations as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fragments\":")?;
        pushGqlU64(alloc, &out, _.fragments as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_fields\":")?;
        pushGqlU64(alloc, &out, _.total_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_depth\":")?;
        pushGqlU64(alloc, &out, _.max_depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"variables\":")?;
        pushGqlU64(alloc, &out, _.variables as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ParsedOperationMeta {
    pub op_type: string = "query";
    pub name: string = "";
    pub var_count: usize = 0;
    pub selection_count: usize = 0;
    pub directive_count: usize = 0;

    pub static fn init(): ParsedOperationMeta { return ParsedOperationMeta{}; }

    pub fn withOpType(*_, val: string): *ParsedOperationMeta {
        _.op_type = val;
        return _;
    }

    pub fn getOpType(): string {
        return _.op_type;
    }

    pub fn withName(*_, val: string): *ParsedOperationMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withVarCount(*_, val: usize): *ParsedOperationMeta {
        _.var_count = val;
        return _;
    }

    pub fn getVarCount(): usize {
        return _.var_count;
    }

    pub fn withSelectionCount(*_, val: usize): *ParsedOperationMeta {
        _.selection_count = val;
        return _;
    }

    pub fn getSelectionCount(): usize {
        return _.selection_count;
    }

    pub fn withDirectiveCount(*_, val: usize): *ParsedOperationMeta {
        _.directive_count = val;
        return _;
    }

    pub fn getDirectiveCount(): usize {
        return _.directive_count;
    }

    pub fn reset(*_) {
        _.op_type = "query";
        _.name = "";
        _.var_count = 0;
        _.selection_count = 0;
        _.directive_count = 0;
    }

    pub fn eql(other: ParsedOperationMeta): bool {
        if (!std.mem.eql(u8, _.op_type, other.op_type)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.var_count != other.var_count) { return false; }
        if (_.selection_count != other.selection_count) { return false; }
        if (_.directive_count != other.directive_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"op_type\":")?;
        appendEscapedJsonString(alloc, &out, _.op_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"var_count\":")?;
        pushGqlU64(alloc, &out, _.var_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"selection_count\":")?;
        pushGqlU64(alloc, &out, _.selection_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directive_count\":")?;
        pushGqlU64(alloc, &out, _.directive_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RegistryStatsDto {
    pub total_types: usize = 0;
    pub objects: usize = 0;
    pub interfaces: usize = 0;
    pub unions: usize = 0;
    pub enums: usize = 0;
    pub input_objects: usize = 0;
    pub scalars: usize = 0;

    pub static fn init(): RegistryStatsDto { return RegistryStatsDto{}; }

    pub fn withTotalTypes(*_, val: usize): *RegistryStatsDto {
        _.total_types = val;
        return _;
    }

    pub fn getTotalTypes(): usize {
        return _.total_types;
    }

    pub fn withObjects(*_, val: usize): *RegistryStatsDto {
        _.objects = val;
        return _;
    }

    pub fn getObjects(): usize {
        return _.objects;
    }

    pub fn withInterfaces(*_, val: usize): *RegistryStatsDto {
        _.interfaces = val;
        return _;
    }

    pub fn getInterfaces(): usize {
        return _.interfaces;
    }

    pub fn withUnions(*_, val: usize): *RegistryStatsDto {
        _.unions = val;
        return _;
    }

    pub fn getUnions(): usize {
        return _.unions;
    }

    pub fn withEnums(*_, val: usize): *RegistryStatsDto {
        _.enums = val;
        return _;
    }

    pub fn getEnums(): usize {
        return _.enums;
    }

    pub fn withInputObjects(*_, val: usize): *RegistryStatsDto {
        _.input_objects = val;
        return _;
    }

    pub fn getInputObjects(): usize {
        return _.input_objects;
    }

    pub fn withScalars(*_, val: usize): *RegistryStatsDto {
        _.scalars = val;
        return _;
    }

    pub fn getScalars(): usize {
        return _.scalars;
    }

    pub fn reset(*_) {
        _.total_types = 0;
        _.objects = 0;
        _.interfaces = 0;
        _.unions = 0;
        _.enums = 0;
        _.input_objects = 0;
        _.scalars = 0;
    }

    pub fn eql(other: RegistryStatsDto): bool {
        if (_.total_types != other.total_types) { return false; }
        if (_.objects != other.objects) { return false; }
        if (_.interfaces != other.interfaces) { return false; }
        if (_.unions != other.unions) { return false; }
        if (_.enums != other.enums) { return false; }
        if (_.input_objects != other.input_objects) { return false; }
        if (_.scalars != other.scalars) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total_types\":")?;
        pushGqlU64(alloc, &out, _.total_types as u64)?;
        out.append(alloc, ',')?;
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
        out.appendSlice(alloc, "\"input_objects\":")?;
        pushGqlU64(alloc, &out, _.input_objects as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"scalars\":")?;
        pushGqlU64(alloc, &out, _.scalars as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveDefMeta {
    pub name: string = "";
    pub description: string = "";
    pub is_repeatable: bool = false;
    pub arg_count: usize = 0;

    pub static fn init(): DirectiveDefMeta { return DirectiveDefMeta{}; }

    pub fn withName(*_, val: string): *DirectiveDefMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withDescription(*_, val: string): *DirectiveDefMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn withIsRepeatable(*_, val: bool): *DirectiveDefMeta {
        _.is_repeatable = val;
        return _;
    }

    pub fn getIsRepeatable(): bool {
        return _.is_repeatable;
    }

    pub fn withArgCount(*_, val: usize): *DirectiveDefMeta {
        _.arg_count = val;
        return _;
    }

    pub fn getArgCount(): usize {
        return _.arg_count;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.is_repeatable = false;
        _.arg_count = 0;
    }

    pub fn eql(other: DirectiveDefMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.is_repeatable != other.is_repeatable) { return false; }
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
        out.appendSlice(alloc, "\"is_repeatable\":")?;
        out.appendSlice(alloc, if (_.is_repeatable) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_count\":")?;
        pushGqlU64(alloc, &out, _.arg_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SchemaFingerprintDto {
    pub sdl_len: usize = 0;
    pub type_count: usize = 0;
    pub fnv64_hash: u64 = 0;

    pub static fn init(): SchemaFingerprintDto { return SchemaFingerprintDto{}; }

    pub fn withSdlLen(*_, val: usize): *SchemaFingerprintDto {
        _.sdl_len = val;
        return _;
    }

    pub fn getSdlLen(): usize {
        return _.sdl_len;
    }

    pub fn withTypeCount(*_, val: usize): *SchemaFingerprintDto {
        _.type_count = val;
        return _;
    }

    pub fn getTypeCount(): usize {
        return _.type_count;
    }

    pub fn withFnv64Hash(*_, val: u64): *SchemaFingerprintDto {
        _.fnv64_hash = val;
        return _;
    }

    pub fn getFnv64Hash(): u64 {
        return _.fnv64_hash;
    }

    pub fn reset(*_) {
        _.sdl_len = 0;
        _.type_count = 0;
        _.fnv64_hash = 0;
    }

    pub fn eql(other: SchemaFingerprintDto): bool {
        if (_.sdl_len != other.sdl_len) { return false; }
        if (_.type_count != other.type_count) { return false; }
        if (_.fnv64_hash != other.fnv64_hash) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"sdl_len\":")?;
        pushGqlU64(alloc, &out, _.sdl_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_count\":")?;
        pushGqlU64(alloc, &out, _.type_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fnv64_hash\":")?;
        pushGqlU64(alloc, &out, _.fnv64_hash as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

