// GraphQL Container, List, Parallel Execution Plan, and Field Resolver Dispatch DTOs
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

pub struct ContainerResolvePlan {
    pub type_name: string = "";
    pub field_count: usize = 0;
    pub parallel: bool = true;
    pub serial_mutation: bool = false;
    pub max_concurrency: usize = 16;

    pub static fn init(): ContainerResolvePlan { return ContainerResolvePlan{}; }

    pub fn withTypeName(*_, val: string): *ContainerResolvePlan {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFieldCount(*_, val: usize): *ContainerResolvePlan {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn withParallel(*_, val: bool): *ContainerResolvePlan {
        _.parallel = val;
        return _;
    }

    pub fn getParallel(): bool {
        return _.parallel;
    }

    pub fn withSerialMutation(*_, val: bool): *ContainerResolvePlan {
        _.serial_mutation = val;
        return _;
    }

    pub fn getSerialMutation(): bool {
        return _.serial_mutation;
    }

    pub fn withMaxConcurrency(*_, val: usize): *ContainerResolvePlan {
        _.max_concurrency = val;
        return _;
    }

    pub fn getMaxConcurrency(): usize {
        return _.max_concurrency;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.field_count = 0;
        _.parallel = true;
        _.serial_mutation = false;
        _.max_concurrency = 16;
    }

    pub fn eql(other: ContainerResolvePlan): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.field_count != other.field_count) { return false; }
        if (_.parallel != other.parallel) { return false; }
        if (_.serial_mutation != other.serial_mutation) { return false; }
        if (_.max_concurrency != other.max_concurrency) { return false; }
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
        out.appendSlice(alloc, "\"parallel\":")?;
        out.appendSlice(alloc, if (_.parallel) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"serial_mutation\":")?;
        out.appendSlice(alloc, if (_.serial_mutation) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_concurrency\":")?;
        pushGqlU64(alloc, &out, _.max_concurrency as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ListResolvePlan {
    pub field_name: string = "";
    pub item_count: usize = 0;
    pub item_non_null: bool = false;
    pub parallel_items: bool = true;
    pub null_bubbled: bool = false;

    pub static fn init(): ListResolvePlan { return ListResolvePlan{}; }

    pub fn withFieldName(*_, val: string): *ListResolvePlan {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withItemCount(*_, val: usize): *ListResolvePlan {
        _.item_count = val;
        return _;
    }

    pub fn getItemCount(): usize {
        return _.item_count;
    }

    pub fn withItemNonNull(*_, val: bool): *ListResolvePlan {
        _.item_non_null = val;
        return _;
    }

    pub fn getItemNonNull(): bool {
        return _.item_non_null;
    }

    pub fn withParallelItems(*_, val: bool): *ListResolvePlan {
        _.parallel_items = val;
        return _;
    }

    pub fn getParallelItems(): bool {
        return _.parallel_items;
    }

    pub fn withNullBubbled(*_, val: bool): *ListResolvePlan {
        _.null_bubbled = val;
        return _;
    }

    pub fn getNullBubbled(): bool {
        return _.null_bubbled;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.item_count = 0;
        _.item_non_null = false;
        _.parallel_items = true;
        _.null_bubbled = false;
    }

    pub fn eql(other: ListResolvePlan): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.item_count != other.item_count) { return false; }
        if (_.item_non_null != other.item_non_null) { return false; }
        if (_.parallel_items != other.parallel_items) { return false; }
        if (_.null_bubbled != other.null_bubbled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"item_count\":")?;
        pushGqlU64(alloc, &out, _.item_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"item_non_null\":")?;
        out.appendSlice(alloc, if (_.item_non_null) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parallel_items\":")?;
        out.appendSlice(alloc, if (_.parallel_items) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"null_bubbled\":")?;
        out.appendSlice(alloc, if (_.null_bubbled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FieldResolveTask {
    pub field_name: string = "";
    pub response_key: string = "";
    pub parent_type: string = "";
    pub started_us: u64 = 0;
    pub duration_us: u64 = 0;
    pub succeeded: bool = true;

    pub static fn init(): FieldResolveTask { return FieldResolveTask{}; }

    pub fn withFieldName(*_, val: string): *FieldResolveTask {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withResponseKey(*_, val: string): *FieldResolveTask {
        _.response_key = val;
        return _;
    }

    pub fn getResponseKey(): string {
        return _.response_key;
    }

    pub fn withParentType(*_, val: string): *FieldResolveTask {
        _.parent_type = val;
        return _;
    }

    pub fn getParentType(): string {
        return _.parent_type;
    }

    pub fn withStartedUs(*_, val: u64): *FieldResolveTask {
        _.started_us = val;
        return _;
    }

    pub fn getStartedUs(): u64 {
        return _.started_us;
    }

    pub fn withDurationUs(*_, val: u64): *FieldResolveTask {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn withSucceeded(*_, val: bool): *FieldResolveTask {
        _.succeeded = val;
        return _;
    }

    pub fn getSucceeded(): bool {
        return _.succeeded;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.response_key = "";
        _.parent_type = "";
        _.started_us = 0;
        _.duration_us = 0;
        _.succeeded = true;
    }

    pub fn eql(other: FieldResolveTask): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.response_key, other.response_key)) { return false; }
        if (!std.mem.eql(u8, _.parent_type, other.parent_type)) { return false; }
        if (_.started_us != other.started_us) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        if (_.succeeded != other.succeeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"response_key\":")?;
        appendEscapedJsonString(alloc, &out, _.response_key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parent_type\":")?;
        appendEscapedJsonString(alloc, &out, _.parent_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"started_us\":")?;
        pushGqlU64(alloc, &out, _.started_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"succeeded\":")?;
        out.appendSlice(alloc, if (_.succeeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ErrorPropagationState {
    pub path: string = "";
    pub field_non_null: bool = false;
    pub bubbled_to_parent: bool = false;
    pub nullified_root: bool = false;

    pub static fn init(): ErrorPropagationState { return ErrorPropagationState{}; }

    pub fn withPath(*_, val: string): *ErrorPropagationState {
        _.path = val;
        return _;
    }

    pub fn getPath(): string {
        return _.path;
    }

    pub fn withFieldNonNull(*_, val: bool): *ErrorPropagationState {
        _.field_non_null = val;
        return _;
    }

    pub fn getFieldNonNull(): bool {
        return _.field_non_null;
    }

    pub fn withBubbledToParent(*_, val: bool): *ErrorPropagationState {
        _.bubbled_to_parent = val;
        return _;
    }

    pub fn getBubbledToParent(): bool {
        return _.bubbled_to_parent;
    }

    pub fn withNullifiedRoot(*_, val: bool): *ErrorPropagationState {
        _.nullified_root = val;
        return _;
    }

    pub fn getNullifiedRoot(): bool {
        return _.nullified_root;
    }

    pub fn reset(*_) {
        _.path = "";
        _.field_non_null = false;
        _.bubbled_to_parent = false;
        _.nullified_root = false;
    }

    pub fn eql(other: ErrorPropagationState): bool {
        if (!std.mem.eql(u8, _.path, other.path)) { return false; }
        if (_.field_non_null != other.field_non_null) { return false; }
        if (_.bubbled_to_parent != other.bubbled_to_parent) { return false; }
        if (_.nullified_root != other.nullified_root) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"path\":")?;
        appendEscapedJsonString(alloc, &out, _.path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_non_null\":")?;
        out.appendSlice(alloc, if (_.field_non_null) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bubbled_to_parent\":")?;
        out.appendSlice(alloc, if (_.bubbled_to_parent) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"nullified_root\":")?;
        out.appendSlice(alloc, if (_.nullified_root) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MutationSerialQueue {
    pub operation_name: string = "";
    pub total_fields: usize = 0;
    pub completed_fields: usize = 0;
    pub aborted: bool = false;

    pub static fn init(): MutationSerialQueue { return MutationSerialQueue{}; }

    pub fn withOperationName(*_, val: string): *MutationSerialQueue {
        _.operation_name = val;
        return _;
    }

    pub fn getOperationName(): string {
        return _.operation_name;
    }

    pub fn withTotalFields(*_, val: usize): *MutationSerialQueue {
        _.total_fields = val;
        return _;
    }

    pub fn getTotalFields(): usize {
        return _.total_fields;
    }

    pub fn withCompletedFields(*_, val: usize): *MutationSerialQueue {
        _.completed_fields = val;
        return _;
    }

    pub fn getCompletedFields(): usize {
        return _.completed_fields;
    }

    pub fn withAborted(*_, val: bool): *MutationSerialQueue {
        _.aborted = val;
        return _;
    }

    pub fn getAborted(): bool {
        return _.aborted;
    }

    pub fn reset(*_) {
        _.operation_name = "";
        _.total_fields = 0;
        _.completed_fields = 0;
        _.aborted = false;
    }

    pub fn eql(other: MutationSerialQueue): bool {
        if (!std.mem.eql(u8, _.operation_name, other.operation_name)) { return false; }
        if (_.total_fields != other.total_fields) { return false; }
        if (_.completed_fields != other.completed_fields) { return false; }
        if (_.aborted != other.aborted) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"operation_name\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_fields\":")?;
        pushGqlU64(alloc, &out, _.total_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"completed_fields\":")?;
        pushGqlU64(alloc, &out, _.completed_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"aborted\":")?;
        out.appendSlice(alloc, if (_.aborted) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DeferPatchMeta {
    pub label: string = "";
    pub path: string = "";
    pub has_next: bool = false;
    pub chunk_index: usize = 0;
    pub payload_bytes: usize = 0;

    pub static fn init(): DeferPatchMeta { return DeferPatchMeta{}; }

    pub fn withLabel(*_, val: string): *DeferPatchMeta {
        _.label = val;
        return _;
    }

    pub fn getLabel(): string {
        return _.label;
    }

    pub fn withPath(*_, val: string): *DeferPatchMeta {
        _.path = val;
        return _;
    }

    pub fn getPath(): string {
        return _.path;
    }

    pub fn withHasNext(*_, val: bool): *DeferPatchMeta {
        _.has_next = val;
        return _;
    }

    pub fn getHasNext(): bool {
        return _.has_next;
    }

    pub fn withChunkIndex(*_, val: usize): *DeferPatchMeta {
        _.chunk_index = val;
        return _;
    }

    pub fn getChunkIndex(): usize {
        return _.chunk_index;
    }

    pub fn withPayloadBytes(*_, val: usize): *DeferPatchMeta {
        _.payload_bytes = val;
        return _;
    }

    pub fn getPayloadBytes(): usize {
        return _.payload_bytes;
    }

    pub fn reset(*_) {
        _.label = "";
        _.path = "";
        _.has_next = false;
        _.chunk_index = 0;
        _.payload_bytes = 0;
    }

    pub fn eql(other: DeferPatchMeta): bool {
        if (!std.mem.eql(u8, _.label, other.label)) { return false; }
        if (!std.mem.eql(u8, _.path, other.path)) { return false; }
        if (_.has_next != other.has_next) { return false; }
        if (_.chunk_index != other.chunk_index) { return false; }
        if (_.payload_bytes != other.payload_bytes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"label\":")?;
        appendEscapedJsonString(alloc, &out, _.label)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"path\":")?;
        appendEscapedJsonString(alloc, &out, _.path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_next\":")?;
        out.appendSlice(alloc, if (_.has_next) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunk_index\":")?;
        pushGqlU64(alloc, &out, _.chunk_index as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"payload_bytes\":")?;
        pushGqlU64(alloc, &out, _.payload_bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamItemPatchMeta {
    pub label: string = "";
    pub path: string = "";
    pub item_index: usize = 0;
    pub initial_count: usize = 0;
    pub has_next: bool = false;

    pub static fn init(): StreamItemPatchMeta { return StreamItemPatchMeta{}; }

    pub fn withLabel(*_, val: string): *StreamItemPatchMeta {
        _.label = val;
        return _;
    }

    pub fn getLabel(): string {
        return _.label;
    }

    pub fn withPath(*_, val: string): *StreamItemPatchMeta {
        _.path = val;
        return _;
    }

    pub fn getPath(): string {
        return _.path;
    }

    pub fn withItemIndex(*_, val: usize): *StreamItemPatchMeta {
        _.item_index = val;
        return _;
    }

    pub fn getItemIndex(): usize {
        return _.item_index;
    }

    pub fn withInitialCount(*_, val: usize): *StreamItemPatchMeta {
        _.initial_count = val;
        return _;
    }

    pub fn getInitialCount(): usize {
        return _.initial_count;
    }

    pub fn withHasNext(*_, val: bool): *StreamItemPatchMeta {
        _.has_next = val;
        return _;
    }

    pub fn getHasNext(): bool {
        return _.has_next;
    }

    pub fn reset(*_) {
        _.label = "";
        _.path = "";
        _.item_index = 0;
        _.initial_count = 0;
        _.has_next = false;
    }

    pub fn eql(other: StreamItemPatchMeta): bool {
        if (!std.mem.eql(u8, _.label, other.label)) { return false; }
        if (!std.mem.eql(u8, _.path, other.path)) { return false; }
        if (_.item_index != other.item_index) { return false; }
        if (_.initial_count != other.initial_count) { return false; }
        if (_.has_next != other.has_next) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"label\":")?;
        appendEscapedJsonString(alloc, &out, _.label)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"path\":")?;
        appendEscapedJsonString(alloc, &out, _.path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"item_index\":")?;
        pushGqlU64(alloc, &out, _.item_index as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"initial_count\":")?;
        pushGqlU64(alloc, &out, _.initial_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_next\":")?;
        out.appendSlice(alloc, if (_.has_next) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ResolverContextCache {
    pub type_name: string = "";
    pub cached_fields: usize = 0;
    pub hits: u64 = 0;
    pub misses: u64 = 0;

    pub static fn init(): ResolverContextCache { return ResolverContextCache{}; }

    pub fn withTypeName(*_, val: string): *ResolverContextCache {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withCachedFields(*_, val: usize): *ResolverContextCache {
        _.cached_fields = val;
        return _;
    }

    pub fn getCachedFields(): usize {
        return _.cached_fields;
    }

    pub fn withHits(*_, val: u64): *ResolverContextCache {
        _.hits = val;
        return _;
    }

    pub fn getHits(): u64 {
        return _.hits;
    }

    pub fn withMisses(*_, val: u64): *ResolverContextCache {
        _.misses = val;
        return _;
    }

    pub fn getMisses(): u64 {
        return _.misses;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.cached_fields = 0;
        _.hits = 0;
        _.misses = 0;
    }

    pub fn eql(other: ResolverContextCache): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.cached_fields != other.cached_fields) { return false; }
        if (_.hits != other.hits) { return false; }
        if (_.misses != other.misses) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cached_fields\":")?;
        pushGqlU64(alloc, &out, _.cached_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hits\":")?;
        pushGqlU64(alloc, &out, _.hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"misses\":")?;
        pushGqlU64(alloc, &out, _.misses as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ExecutionBatchSummary {
    pub operations_run: usize = 0;
    pub total_fields: usize = 0;
    pub total_errors: usize = 0;
    pub elapsed_us: u64 = 0;

    pub static fn init(): ExecutionBatchSummary { return ExecutionBatchSummary{}; }

    pub fn withOperationsRun(*_, val: usize): *ExecutionBatchSummary {
        _.operations_run = val;
        return _;
    }

    pub fn getOperationsRun(): usize {
        return _.operations_run;
    }

    pub fn withTotalFields(*_, val: usize): *ExecutionBatchSummary {
        _.total_fields = val;
        return _;
    }

    pub fn getTotalFields(): usize {
        return _.total_fields;
    }

    pub fn withTotalErrors(*_, val: usize): *ExecutionBatchSummary {
        _.total_errors = val;
        return _;
    }

    pub fn getTotalErrors(): usize {
        return _.total_errors;
    }

    pub fn withElapsedUs(*_, val: u64): *ExecutionBatchSummary {
        _.elapsed_us = val;
        return _;
    }

    pub fn getElapsedUs(): u64 {
        return _.elapsed_us;
    }

    pub fn reset(*_) {
        _.operations_run = 0;
        _.total_fields = 0;
        _.total_errors = 0;
        _.elapsed_us = 0;
    }

    pub fn eql(other: ExecutionBatchSummary): bool {
        if (_.operations_run != other.operations_run) { return false; }
        if (_.total_fields != other.total_fields) { return false; }
        if (_.total_errors != other.total_errors) { return false; }
        if (_.elapsed_us != other.elapsed_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"operations_run\":")?;
        pushGqlU64(alloc, &out, _.operations_run as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_fields\":")?;
        pushGqlU64(alloc, &out, _.total_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_errors\":")?;
        pushGqlU64(alloc, &out, _.total_errors as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"elapsed_us\":")?;
        pushGqlU64(alloc, &out, _.elapsed_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionDispatch {
    pub requested_schema: bool = false;
    pub requested_type: string = "";
    pub requested_typename: bool = false;
    pub allowed: bool = true;

    pub static fn init(): IntrospectionDispatch { return IntrospectionDispatch{}; }

    pub fn withRequestedSchema(*_, val: bool): *IntrospectionDispatch {
        _.requested_schema = val;
        return _;
    }

    pub fn getRequestedSchema(): bool {
        return _.requested_schema;
    }

    pub fn withRequestedType(*_, val: string): *IntrospectionDispatch {
        _.requested_type = val;
        return _;
    }

    pub fn getRequestedType(): string {
        return _.requested_type;
    }

    pub fn withRequestedTypename(*_, val: bool): *IntrospectionDispatch {
        _.requested_typename = val;
        return _;
    }

    pub fn getRequestedTypename(): bool {
        return _.requested_typename;
    }

    pub fn withAllowed(*_, val: bool): *IntrospectionDispatch {
        _.allowed = val;
        return _;
    }

    pub fn getAllowed(): bool {
        return _.allowed;
    }

    pub fn reset(*_) {
        _.requested_schema = false;
        _.requested_type = "";
        _.requested_typename = false;
        _.allowed = true;
    }

    pub fn eql(other: IntrospectionDispatch): bool {
        if (_.requested_schema != other.requested_schema) { return false; }
        if (!std.mem.eql(u8, _.requested_type, other.requested_type)) { return false; }
        if (_.requested_typename != other.requested_typename) { return false; }
        if (_.allowed != other.allowed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"requested_schema\":")?;
        out.appendSlice(alloc, if (_.requested_schema) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"requested_type\":")?;
        appendEscapedJsonString(alloc, &out, _.requested_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"requested_typename\":")?;
        out.appendSlice(alloc, if (_.requested_typename) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allowed\":")?;
        out.appendSlice(alloc, if (_.allowed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct InterfaceResolveMeta {
    pub interface_name: string = "";
    pub concrete_type: string = "";
    pub matched_fragments: usize = 0;

    pub static fn init(): InterfaceResolveMeta { return InterfaceResolveMeta{}; }

    pub fn withInterfaceName(*_, val: string): *InterfaceResolveMeta {
        _.interface_name = val;
        return _;
    }

    pub fn getInterfaceName(): string {
        return _.interface_name;
    }

    pub fn withConcreteType(*_, val: string): *InterfaceResolveMeta {
        _.concrete_type = val;
        return _;
    }

    pub fn getConcreteType(): string {
        return _.concrete_type;
    }

    pub fn withMatchedFragments(*_, val: usize): *InterfaceResolveMeta {
        _.matched_fragments = val;
        return _;
    }

    pub fn getMatchedFragments(): usize {
        return _.matched_fragments;
    }

    pub fn reset(*_) {
        _.interface_name = "";
        _.concrete_type = "";
        _.matched_fragments = 0;
    }

    pub fn eql(other: InterfaceResolveMeta): bool {
        if (!std.mem.eql(u8, _.interface_name, other.interface_name)) { return false; }
        if (!std.mem.eql(u8, _.concrete_type, other.concrete_type)) { return false; }
        if (_.matched_fragments != other.matched_fragments) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"interface_name\":")?;
        appendEscapedJsonString(alloc, &out, _.interface_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"concrete_type\":")?;
        appendEscapedJsonString(alloc, &out, _.concrete_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"matched_fragments\":")?;
        pushGqlU64(alloc, &out, _.matched_fragments as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UnionResolveMeta {
    pub union_name: string = "";
    pub concrete_type: string = "";
    pub matched_member: bool = true;

    pub static fn init(): UnionResolveMeta { return UnionResolveMeta{}; }

    pub fn withUnionName(*_, val: string): *UnionResolveMeta {
        _.union_name = val;
        return _;
    }

    pub fn getUnionName(): string {
        return _.union_name;
    }

    pub fn withConcreteType(*_, val: string): *UnionResolveMeta {
        _.concrete_type = val;
        return _;
    }

    pub fn getConcreteType(): string {
        return _.concrete_type;
    }

    pub fn withMatchedMember(*_, val: bool): *UnionResolveMeta {
        _.matched_member = val;
        return _;
    }

    pub fn getMatchedMember(): bool {
        return _.matched_member;
    }

    pub fn reset(*_) {
        _.union_name = "";
        _.concrete_type = "";
        _.matched_member = true;
    }

    pub fn eql(other: UnionResolveMeta): bool {
        if (!std.mem.eql(u8, _.union_name, other.union_name)) { return false; }
        if (!std.mem.eql(u8, _.concrete_type, other.concrete_type)) { return false; }
        if (_.matched_member != other.matched_member) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"union_name\":")?;
        appendEscapedJsonString(alloc, &out, _.union_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"concrete_type\":")?;
        appendEscapedJsonString(alloc, &out, _.concrete_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"matched_member\":")?;
        out.appendSlice(alloc, if (_.matched_member) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubscriptionResolvePlan {
    pub root_field: string = "";
    pub stream_active: bool = true;
    pub buffer_size: usize = 64;
    pub emitted_count: u64 = 0;

    pub static fn init(): SubscriptionResolvePlan { return SubscriptionResolvePlan{}; }

    pub fn withRootField(*_, val: string): *SubscriptionResolvePlan {
        _.root_field = val;
        return _;
    }

    pub fn getRootField(): string {
        return _.root_field;
    }

    pub fn withStreamActive(*_, val: bool): *SubscriptionResolvePlan {
        _.stream_active = val;
        return _;
    }

    pub fn getStreamActive(): bool {
        return _.stream_active;
    }

    pub fn withBufferSize(*_, val: usize): *SubscriptionResolvePlan {
        _.buffer_size = val;
        return _;
    }

    pub fn getBufferSize(): usize {
        return _.buffer_size;
    }

    pub fn withEmittedCount(*_, val: u64): *SubscriptionResolvePlan {
        _.emitted_count = val;
        return _;
    }

    pub fn getEmittedCount(): u64 {
        return _.emitted_count;
    }

    pub fn reset(*_) {
        _.root_field = "";
        _.stream_active = true;
        _.buffer_size = 64;
        _.emitted_count = 0;
    }

    pub fn eql(other: SubscriptionResolvePlan): bool {
        if (!std.mem.eql(u8, _.root_field, other.root_field)) { return false; }
        if (_.stream_active != other.stream_active) { return false; }
        if (_.buffer_size != other.buffer_size) { return false; }
        if (_.emitted_count != other.emitted_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"root_field\":")?;
        appendEscapedJsonString(alloc, &out, _.root_field)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stream_active\":")?;
        out.appendSlice(alloc, if (_.stream_active) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"buffer_size\":")?;
        pushGqlU64(alloc, &out, _.buffer_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"emitted_count\":")?;
        pushGqlU64(alloc, &out, _.emitted_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FieldMiddlewareChain {
    pub field_name: string = "";
    pub middleware_count: usize = 0;
    pub short_circuited: bool = false;
    pub elapsed_us: u64 = 0;

    pub static fn init(): FieldMiddlewareChain { return FieldMiddlewareChain{}; }

    pub fn withFieldName(*_, val: string): *FieldMiddlewareChain {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withMiddlewareCount(*_, val: usize): *FieldMiddlewareChain {
        _.middleware_count = val;
        return _;
    }

    pub fn getMiddlewareCount(): usize {
        return _.middleware_count;
    }

    pub fn withShortCircuited(*_, val: bool): *FieldMiddlewareChain {
        _.short_circuited = val;
        return _;
    }

    pub fn getShortCircuited(): bool {
        return _.short_circuited;
    }

    pub fn withElapsedUs(*_, val: u64): *FieldMiddlewareChain {
        _.elapsed_us = val;
        return _;
    }

    pub fn getElapsedUs(): u64 {
        return _.elapsed_us;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.middleware_count = 0;
        _.short_circuited = false;
        _.elapsed_us = 0;
    }

    pub fn eql(other: FieldMiddlewareChain): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.middleware_count != other.middleware_count) { return false; }
        if (_.short_circuited != other.short_circuited) { return false; }
        if (_.elapsed_us != other.elapsed_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"middleware_count\":")?;
        pushGqlU64(alloc, &out, _.middleware_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"short_circuited\":")?;
        out.appendSlice(alloc, if (_.short_circuited) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"elapsed_us\":")?;
        pushGqlU64(alloc, &out, _.elapsed_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct NullBubblingReport {
    pub origin_path: string = "";
    pub stopped_at_path: string = "";
    pub levels_bubbled: usize = 0;

    pub static fn init(): NullBubblingReport { return NullBubblingReport{}; }

    pub fn withOriginPath(*_, val: string): *NullBubblingReport {
        _.origin_path = val;
        return _;
    }

    pub fn getOriginPath(): string {
        return _.origin_path;
    }

    pub fn withStoppedAtPath(*_, val: string): *NullBubblingReport {
        _.stopped_at_path = val;
        return _;
    }

    pub fn getStoppedAtPath(): string {
        return _.stopped_at_path;
    }

    pub fn withLevelsBubbled(*_, val: usize): *NullBubblingReport {
        _.levels_bubbled = val;
        return _;
    }

    pub fn getLevelsBubbled(): usize {
        return _.levels_bubbled;
    }

    pub fn reset(*_) {
        _.origin_path = "";
        _.stopped_at_path = "";
        _.levels_bubbled = 0;
    }

    pub fn eql(other: NullBubblingReport): bool {
        if (!std.mem.eql(u8, _.origin_path, other.origin_path)) { return false; }
        if (!std.mem.eql(u8, _.stopped_at_path, other.stopped_at_path)) { return false; }
        if (_.levels_bubbled != other.levels_bubbled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"origin_path\":")?;
        appendEscapedJsonString(alloc, &out, _.origin_path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stopped_at_path\":")?;
        appendEscapedJsonString(alloc, &out, _.stopped_at_path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"levels_bubbled\":")?;
        pushGqlU64(alloc, &out, _.levels_bubbled as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ExecutionMemoryBudget {
    pub max_nodes: usize = 100000;
    pub allocated_nodes: usize = 0;
    pub max_response_bytes: usize = 16777216;
    pub exceeded: bool = false;

    pub static fn init(): ExecutionMemoryBudget { return ExecutionMemoryBudget{}; }

    pub fn withMaxNodes(*_, val: usize): *ExecutionMemoryBudget {
        _.max_nodes = val;
        return _;
    }

    pub fn getMaxNodes(): usize {
        return _.max_nodes;
    }

    pub fn withAllocatedNodes(*_, val: usize): *ExecutionMemoryBudget {
        _.allocated_nodes = val;
        return _;
    }

    pub fn getAllocatedNodes(): usize {
        return _.allocated_nodes;
    }

    pub fn withMaxResponseBytes(*_, val: usize): *ExecutionMemoryBudget {
        _.max_response_bytes = val;
        return _;
    }

    pub fn getMaxResponseBytes(): usize {
        return _.max_response_bytes;
    }

    pub fn withExceeded(*_, val: bool): *ExecutionMemoryBudget {
        _.exceeded = val;
        return _;
    }

    pub fn getExceeded(): bool {
        return _.exceeded;
    }

    pub fn reset(*_) {
        _.max_nodes = 100000;
        _.allocated_nodes = 0;
        _.max_response_bytes = 16777216;
        _.exceeded = false;
    }

    pub fn eql(other: ExecutionMemoryBudget): bool {
        if (_.max_nodes != other.max_nodes) { return false; }
        if (_.allocated_nodes != other.allocated_nodes) { return false; }
        if (_.max_response_bytes != other.max_response_bytes) { return false; }
        if (_.exceeded != other.exceeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_nodes\":")?;
        pushGqlU64(alloc, &out, _.max_nodes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allocated_nodes\":")?;
        pushGqlU64(alloc, &out, _.allocated_nodes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_response_bytes\":")?;
        pushGqlU64(alloc, &out, _.max_response_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exceeded\":")?;
        out.appendSlice(alloc, if (_.exceeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

