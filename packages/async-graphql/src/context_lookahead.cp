// Resolver Context, LookAhead Selection Tree, Guards, Custom Directives, and Query Path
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

pub struct ContextSelectionMeta {
    pub field_name: string = "";
    pub alias: string = "";
    pub parent_type: string = "";
    pub return_type: string = "";
    pub depth: usize = 1;
    pub has_subselections: bool = false;

    pub static fn init(): ContextSelectionMeta { return ContextSelectionMeta{}; }

    pub fn withFieldName(*_, val: string): *ContextSelectionMeta {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withAlias(*_, val: string): *ContextSelectionMeta {
        _.alias = val;
        return _;
    }

    pub fn getAlias(): string {
        return _.alias;
    }

    pub fn withParentType(*_, val: string): *ContextSelectionMeta {
        _.parent_type = val;
        return _;
    }

    pub fn getParentType(): string {
        return _.parent_type;
    }

    pub fn withReturnType(*_, val: string): *ContextSelectionMeta {
        _.return_type = val;
        return _;
    }

    pub fn getReturnType(): string {
        return _.return_type;
    }

    pub fn withDepth(*_, val: usize): *ContextSelectionMeta {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn withHasSubselections(*_, val: bool): *ContextSelectionMeta {
        _.has_subselections = val;
        return _;
    }

    pub fn getHasSubselections(): bool {
        return _.has_subselections;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.alias = "";
        _.parent_type = "";
        _.return_type = "";
        _.depth = 1;
        _.has_subselections = false;
    }

    pub fn eql(other: ContextSelectionMeta): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.alias, other.alias)) { return false; }
        if (!std.mem.eql(u8, _.parent_type, other.parent_type)) { return false; }
        if (!std.mem.eql(u8, _.return_type, other.return_type)) { return false; }
        if (_.depth != other.depth) { return false; }
        if (_.has_subselections != other.has_subselections) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"alias\":")?;
        appendEscapedJsonString(alloc, &out, _.alias)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parent_type\":")?;
        appendEscapedJsonString(alloc, &out, _.parent_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"return_type\":")?;
        appendEscapedJsonString(alloc, &out, _.return_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_subselections\":")?;
        out.appendSlice(alloc, if (_.has_subselections) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct LookAheadQueryResult {
    pub target_field: string = "";
    pub found: bool = false;
    pub depth: usize = 0;
    pub arg_count: usize = 0;

    pub static fn init(): LookAheadQueryResult { return LookAheadQueryResult{}; }

    pub fn withTargetField(*_, val: string): *LookAheadQueryResult {
        _.target_field = val;
        return _;
    }

    pub fn getTargetField(): string {
        return _.target_field;
    }

    pub fn withFound(*_, val: bool): *LookAheadQueryResult {
        _.found = val;
        return _;
    }

    pub fn getFound(): bool {
        return _.found;
    }

    pub fn withDepth(*_, val: usize): *LookAheadQueryResult {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn withArgCount(*_, val: usize): *LookAheadQueryResult {
        _.arg_count = val;
        return _;
    }

    pub fn getArgCount(): usize {
        return _.arg_count;
    }

    pub fn reset(*_) {
        _.target_field = "";
        _.found = false;
        _.depth = 0;
        _.arg_count = 0;
    }

    pub fn eql(other: LookAheadQueryResult): bool {
        if (!std.mem.eql(u8, _.target_field, other.target_field)) { return false; }
        if (_.found != other.found) { return false; }
        if (_.depth != other.depth) { return false; }
        if (_.arg_count != other.arg_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"target_field\":")?;
        appendEscapedJsonString(alloc, &out, _.target_field)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"found\":")?;
        out.appendSlice(alloc, if (_.found) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_count\":")?;
        pushGqlU64(alloc, &out, _.arg_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct GuardEvaluationMeta {
    pub guard_name: string = "";
    pub field_name: string = "";
    pub allowed: bool = true;
    pub reason: string = "";

    pub static fn init(): GuardEvaluationMeta { return GuardEvaluationMeta{}; }

    pub fn withGuardName(*_, val: string): *GuardEvaluationMeta {
        _.guard_name = val;
        return _;
    }

    pub fn getGuardName(): string {
        return _.guard_name;
    }

    pub fn withFieldName(*_, val: string): *GuardEvaluationMeta {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withAllowed(*_, val: bool): *GuardEvaluationMeta {
        _.allowed = val;
        return _;
    }

    pub fn getAllowed(): bool {
        return _.allowed;
    }

    pub fn withReason(*_, val: string): *GuardEvaluationMeta {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn reset(*_) {
        _.guard_name = "";
        _.field_name = "";
        _.allowed = true;
        _.reason = "";
    }

    pub fn eql(other: GuardEvaluationMeta): bool {
        if (!std.mem.eql(u8, _.guard_name, other.guard_name)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.allowed != other.allowed) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"guard_name\":")?;
        appendEscapedJsonString(alloc, &out, _.guard_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allowed\":")?;
        out.appendSlice(alloc, if (_.allowed) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reason\":")?;
        appendEscapedJsonString(alloc, &out, _.reason)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CustomDirectiveMeta {
    pub name: string = "";
    pub arg_count: usize = 0;
    pub executed: bool = false;
    pub skipped_field: bool = false;

    pub static fn init(): CustomDirectiveMeta { return CustomDirectiveMeta{}; }

    pub fn withName(*_, val: string): *CustomDirectiveMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withArgCount(*_, val: usize): *CustomDirectiveMeta {
        _.arg_count = val;
        return _;
    }

    pub fn getArgCount(): usize {
        return _.arg_count;
    }

    pub fn withExecuted(*_, val: bool): *CustomDirectiveMeta {
        _.executed = val;
        return _;
    }

    pub fn getExecuted(): bool {
        return _.executed;
    }

    pub fn withSkippedField(*_, val: bool): *CustomDirectiveMeta {
        _.skipped_field = val;
        return _;
    }

    pub fn getSkippedField(): bool {
        return _.skipped_field;
    }

    pub fn reset(*_) {
        _.name = "";
        _.arg_count = 0;
        _.executed = false;
        _.skipped_field = false;
    }

    pub fn eql(other: CustomDirectiveMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.arg_count != other.arg_count) { return false; }
        if (_.executed != other.executed) { return false; }
        if (_.skipped_field != other.skipped_field) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_count\":")?;
        pushGqlU64(alloc, &out, _.arg_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"executed\":")?;
        out.appendSlice(alloc, if (_.executed) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"skipped_field\":")?;
        out.appendSlice(alloc, if (_.skipped_field) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DataContextSlotMeta {
    pub type_name: string = "";
    pub present: bool = true;
    pub scope_level: u8 = 0;

    pub static fn init(): DataContextSlotMeta { return DataContextSlotMeta{}; }

    pub fn withTypeName(*_, val: string): *DataContextSlotMeta {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withPresent(*_, val: bool): *DataContextSlotMeta {
        _.present = val;
        return _;
    }

    pub fn getPresent(): bool {
        return _.present;
    }

    pub fn withScopeLevel(*_, val: u8): *DataContextSlotMeta {
        _.scope_level = val;
        return _;
    }

    pub fn getScopeLevel(): u8 {
        return _.scope_level;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.present = true;
        _.scope_level = 0;
    }

    pub fn eql(other: DataContextSlotMeta): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.present != other.present) { return false; }
        if (_.scope_level != other.scope_level) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"present\":")?;
        out.appendSlice(alloc, if (_.present) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"scope_level\":")?;
        pushGqlU64(alloc, &out, _.scope_level as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct QueryPathSnapshot {
    pub depth: usize = 0;
    pub formatted_path: string = "";
    pub current_segment: string = "";

    pub static fn init(): QueryPathSnapshot { return QueryPathSnapshot{}; }

    pub fn withDepth(*_, val: usize): *QueryPathSnapshot {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn withFormattedPath(*_, val: string): *QueryPathSnapshot {
        _.formatted_path = val;
        return _;
    }

    pub fn getFormattedPath(): string {
        return _.formatted_path;
    }

    pub fn withCurrentSegment(*_, val: string): *QueryPathSnapshot {
        _.current_segment = val;
        return _;
    }

    pub fn getCurrentSegment(): string {
        return _.current_segment;
    }

    pub fn reset(*_) {
        _.depth = 0;
        _.formatted_path = "";
        _.current_segment = "";
    }

    pub fn eql(other: QueryPathSnapshot): bool {
        if (_.depth != other.depth) { return false; }
        if (!std.mem.eql(u8, _.formatted_path, other.formatted_path)) { return false; }
        if (!std.mem.eql(u8, _.current_segment, other.current_segment)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"formatted_path\":")?;
        appendEscapedJsonString(alloc, &out, _.formatted_path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"current_segment\":")?;
        appendEscapedJsonString(alloc, &out, _.current_segment)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ResolverExecutionStats {
    pub field_name: string = "";
    pub calls: u64 = 0;
    pub errors: u64 = 0;
    pub total_us: u64 = 0;

    pub static fn init(): ResolverExecutionStats { return ResolverExecutionStats{}; }

    pub fn withFieldName(*_, val: string): *ResolverExecutionStats {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withCalls(*_, val: u64): *ResolverExecutionStats {
        _.calls = val;
        return _;
    }

    pub fn getCalls(): u64 {
        return _.calls;
    }

    pub fn withErrors(*_, val: u64): *ResolverExecutionStats {
        _.errors = val;
        return _;
    }

    pub fn getErrors(): u64 {
        return _.errors;
    }

    pub fn withTotalUs(*_, val: u64): *ResolverExecutionStats {
        _.total_us = val;
        return _;
    }

    pub fn getTotalUs(): u64 {
        return _.total_us;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.calls = 0;
        _.errors = 0;
        _.total_us = 0;
    }

    pub fn eql(other: ResolverExecutionStats): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.calls != other.calls) { return false; }
        if (_.errors != other.errors) { return false; }
        if (_.total_us != other.total_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"calls\":")?;
        pushGqlU64(alloc, &out, _.calls as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"errors\":")?;
        pushGqlU64(alloc, &out, _.errors as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_us\":")?;
        pushGqlU64(alloc, &out, _.total_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SchemaDataStats {
    pub slot_count: usize = 0;
    pub lookups: u64 = 0;
    pub misses: u64 = 0;

    pub static fn init(): SchemaDataStats { return SchemaDataStats{}; }

    pub fn withSlotCount(*_, val: usize): *SchemaDataStats {
        _.slot_count = val;
        return _;
    }

    pub fn getSlotCount(): usize {
        return _.slot_count;
    }

    pub fn withLookups(*_, val: u64): *SchemaDataStats {
        _.lookups = val;
        return _;
    }

    pub fn getLookups(): u64 {
        return _.lookups;
    }

    pub fn withMisses(*_, val: u64): *SchemaDataStats {
        _.misses = val;
        return _;
    }

    pub fn getMisses(): u64 {
        return _.misses;
    }

    pub fn reset(*_) {
        _.slot_count = 0;
        _.lookups = 0;
        _.misses = 0;
    }

    pub fn eql(other: SchemaDataStats): bool {
        if (_.slot_count != other.slot_count) { return false; }
        if (_.lookups != other.lookups) { return false; }
        if (_.misses != other.misses) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"slot_count\":")?;
        pushGqlU64(alloc, &out, _.slot_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"lookups\":")?;
        pushGqlU64(alloc, &out, _.lookups as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"misses\":")?;
        pushGqlU64(alloc, &out, _.misses as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FieldCostAnnotation {
    pub field_name: string = "";
    pub base_cost: usize = 1;
    pub multiplier_arg: string = "";
    pub max_cost: usize = 100;

    pub static fn init(): FieldCostAnnotation { return FieldCostAnnotation{}; }

    pub fn withFieldName(*_, val: string): *FieldCostAnnotation {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withBaseCost(*_, val: usize): *FieldCostAnnotation {
        _.base_cost = val;
        return _;
    }

    pub fn getBaseCost(): usize {
        return _.base_cost;
    }

    pub fn withMultiplierArg(*_, val: string): *FieldCostAnnotation {
        _.multiplier_arg = val;
        return _;
    }

    pub fn getMultiplierArg(): string {
        return _.multiplier_arg;
    }

    pub fn withMaxCost(*_, val: usize): *FieldCostAnnotation {
        _.max_cost = val;
        return _;
    }

    pub fn getMaxCost(): usize {
        return _.max_cost;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.base_cost = 1;
        _.multiplier_arg = "";
        _.max_cost = 100;
    }

    pub fn eql(other: FieldCostAnnotation): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.base_cost != other.base_cost) { return false; }
        if (!std.mem.eql(u8, _.multiplier_arg, other.multiplier_arg)) { return false; }
        if (_.max_cost != other.max_cost) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"base_cost\":")?;
        pushGqlU64(alloc, &out, _.base_cost as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"multiplier_arg\":")?;
        appendEscapedJsonString(alloc, &out, _.multiplier_arg)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_cost\":")?;
        pushGqlU64(alloc, &out, _.max_cost as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveExecutionRecord {
    pub directive_name: string = "";
    pub location: string = "FIELD";
    pub duration_us: u64 = 0;

    pub static fn init(): DirectiveExecutionRecord { return DirectiveExecutionRecord{}; }

    pub fn withDirectiveName(*_, val: string): *DirectiveExecutionRecord {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withLocation(*_, val: string): *DirectiveExecutionRecord {
        _.location = val;
        return _;
    }

    pub fn getLocation(): string {
        return _.location;
    }

    pub fn withDurationUs(*_, val: u64): *DirectiveExecutionRecord {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn reset(*_) {
        _.directive_name = "";
        _.location = "FIELD";
        _.duration_us = 0;
    }

    pub fn eql(other: DirectiveExecutionRecord): bool {
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (!std.mem.eql(u8, _.location, other.location)) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"directive_name\":")?;
        appendEscapedJsonString(alloc, &out, _.directive_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"location\":")?;
        appendEscapedJsonString(alloc, &out, _.location)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

