// GraphQL Query Complexity, Depth, Alias Count, and DoS Protection Cost Calculators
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

pub struct QueryCostConfig {
    pub max_depth: usize = 32;
    pub max_complexity: usize = 1000;
    pub max_aliases: usize = 64;
    pub max_directives: usize = 64;
    pub max_tokens: usize = 10000;

    pub static fn init(): QueryCostConfig { return QueryCostConfig{}; }

    pub fn withMaxDepth(*_, val: usize): *QueryCostConfig {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn withMaxComplexity(*_, val: usize): *QueryCostConfig {
        _.max_complexity = val;
        return _;
    }

    pub fn getMaxComplexity(): usize {
        return _.max_complexity;
    }

    pub fn withMaxAliases(*_, val: usize): *QueryCostConfig {
        _.max_aliases = val;
        return _;
    }

    pub fn getMaxAliases(): usize {
        return _.max_aliases;
    }

    pub fn withMaxDirectives(*_, val: usize): *QueryCostConfig {
        _.max_directives = val;
        return _;
    }

    pub fn getMaxDirectives(): usize {
        return _.max_directives;
    }

    pub fn withMaxTokens(*_, val: usize): *QueryCostConfig {
        _.max_tokens = val;
        return _;
    }

    pub fn getMaxTokens(): usize {
        return _.max_tokens;
    }

    pub fn reset(*_) {
        _.max_depth = 32;
        _.max_complexity = 1000;
        _.max_aliases = 64;
        _.max_directives = 64;
        _.max_tokens = 10000;
    }

    pub fn eql(other: QueryCostConfig): bool {
        if (_.max_depth != other.max_depth) { return false; }
        if (_.max_complexity != other.max_complexity) { return false; }
        if (_.max_aliases != other.max_aliases) { return false; }
        if (_.max_directives != other.max_directives) { return false; }
        if (_.max_tokens != other.max_tokens) { return false; }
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
        out.appendSlice(alloc, "\"max_aliases\":")?;
        pushGqlU64(alloc, &out, _.max_aliases as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_directives\":")?;
        pushGqlU64(alloc, &out, _.max_directives as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_tokens\":")?;
        pushGqlU64(alloc, &out, _.max_tokens as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct QueryCostBreakdown {
    pub depth: usize = 0;
    pub complexity: usize = 0;
    pub alias_count: usize = 0;
    pub directive_count: usize = 0;
    pub fragment_spreads: usize = 0;
    pub allowed: bool = true;

    pub static fn init(): QueryCostBreakdown { return QueryCostBreakdown{}; }

    pub fn withDepth(*_, val: usize): *QueryCostBreakdown {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn withComplexity(*_, val: usize): *QueryCostBreakdown {
        _.complexity = val;
        return _;
    }

    pub fn getComplexity(): usize {
        return _.complexity;
    }

    pub fn withAliasCount(*_, val: usize): *QueryCostBreakdown {
        _.alias_count = val;
        return _;
    }

    pub fn getAliasCount(): usize {
        return _.alias_count;
    }

    pub fn withDirectiveCount(*_, val: usize): *QueryCostBreakdown {
        _.directive_count = val;
        return _;
    }

    pub fn getDirectiveCount(): usize {
        return _.directive_count;
    }

    pub fn withFragmentSpreads(*_, val: usize): *QueryCostBreakdown {
        _.fragment_spreads = val;
        return _;
    }

    pub fn getFragmentSpreads(): usize {
        return _.fragment_spreads;
    }

    pub fn withAllowed(*_, val: bool): *QueryCostBreakdown {
        _.allowed = val;
        return _;
    }

    pub fn getAllowed(): bool {
        return _.allowed;
    }

    pub fn reset(*_) {
        _.depth = 0;
        _.complexity = 0;
        _.alias_count = 0;
        _.directive_count = 0;
        _.fragment_spreads = 0;
        _.allowed = true;
    }

    pub fn eql(other: QueryCostBreakdown): bool {
        if (_.depth != other.depth) { return false; }
        if (_.complexity != other.complexity) { return false; }
        if (_.alias_count != other.alias_count) { return false; }
        if (_.directive_count != other.directive_count) { return false; }
        if (_.fragment_spreads != other.fragment_spreads) { return false; }
        if (_.allowed != other.allowed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"complexity\":")?;
        pushGqlU64(alloc, &out, _.complexity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"alias_count\":")?;
        pushGqlU64(alloc, &out, _.alias_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directive_count\":")?;
        pushGqlU64(alloc, &out, _.directive_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fragment_spreads\":")?;
        pushGqlU64(alloc, &out, _.fragment_spreads as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allowed\":")?;
        out.appendSlice(alloc, if (_.allowed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FieldWeightSpec {
    pub type_name: string = "";
    pub field_name: string = "";
    pub fixed_cost: usize = 1;
    pub multiplier_arg: string = "";
    pub default_mult: usize = 10;

    pub static fn init(): FieldWeightSpec { return FieldWeightSpec{}; }

    pub fn withTypeName(*_, val: string): *FieldWeightSpec {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFieldName(*_, val: string): *FieldWeightSpec {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withFixedCost(*_, val: usize): *FieldWeightSpec {
        _.fixed_cost = val;
        return _;
    }

    pub fn getFixedCost(): usize {
        return _.fixed_cost;
    }

    pub fn withMultiplierArg(*_, val: string): *FieldWeightSpec {
        _.multiplier_arg = val;
        return _;
    }

    pub fn getMultiplierArg(): string {
        return _.multiplier_arg;
    }

    pub fn withDefaultMult(*_, val: usize): *FieldWeightSpec {
        _.default_mult = val;
        return _;
    }

    pub fn getDefaultMult(): usize {
        return _.default_mult;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.field_name = "";
        _.fixed_cost = 1;
        _.multiplier_arg = "";
        _.default_mult = 10;
    }

    pub fn eql(other: FieldWeightSpec): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.fixed_cost != other.fixed_cost) { return false; }
        if (!std.mem.eql(u8, _.multiplier_arg, other.multiplier_arg)) { return false; }
        if (_.default_mult != other.default_mult) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fixed_cost\":")?;
        pushGqlU64(alloc, &out, _.fixed_cost as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"multiplier_arg\":")?;
        appendEscapedJsonString(alloc, &out, _.multiplier_arg)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"default_mult\":")?;
        pushGqlU64(alloc, &out, _.default_mult as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AliasLimitCheck {
    pub alias_count: usize = 0;
    pub max_aliases: usize = 64;
    pub exceeded: bool = false;

    pub static fn init(): AliasLimitCheck { return AliasLimitCheck{}; }

    pub fn withAliasCount(*_, val: usize): *AliasLimitCheck {
        _.alias_count = val;
        return _;
    }

    pub fn getAliasCount(): usize {
        return _.alias_count;
    }

    pub fn withMaxAliases(*_, val: usize): *AliasLimitCheck {
        _.max_aliases = val;
        return _;
    }

    pub fn getMaxAliases(): usize {
        return _.max_aliases;
    }

    pub fn withExceeded(*_, val: bool): *AliasLimitCheck {
        _.exceeded = val;
        return _;
    }

    pub fn getExceeded(): bool {
        return _.exceeded;
    }

    pub fn reset(*_) {
        _.alias_count = 0;
        _.max_aliases = 64;
        _.exceeded = false;
    }

    pub fn eql(other: AliasLimitCheck): bool {
        if (_.alias_count != other.alias_count) { return false; }
        if (_.max_aliases != other.max_aliases) { return false; }
        if (_.exceeded != other.exceeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"alias_count\":")?;
        pushGqlU64(alloc, &out, _.alias_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_aliases\":")?;
        pushGqlU64(alloc, &out, _.max_aliases as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exceeded\":")?;
        out.appendSlice(alloc, if (_.exceeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct TokenBudgetCheck {
    pub token_count: usize = 0;
    pub max_tokens: usize = 10000;
    pub exceeded: bool = false;

    pub static fn init(): TokenBudgetCheck { return TokenBudgetCheck{}; }

    pub fn withTokenCount(*_, val: usize): *TokenBudgetCheck {
        _.token_count = val;
        return _;
    }

    pub fn getTokenCount(): usize {
        return _.token_count;
    }

    pub fn withMaxTokens(*_, val: usize): *TokenBudgetCheck {
        _.max_tokens = val;
        return _;
    }

    pub fn getMaxTokens(): usize {
        return _.max_tokens;
    }

    pub fn withExceeded(*_, val: bool): *TokenBudgetCheck {
        _.exceeded = val;
        return _;
    }

    pub fn getExceeded(): bool {
        return _.exceeded;
    }

    pub fn reset(*_) {
        _.token_count = 0;
        _.max_tokens = 10000;
        _.exceeded = false;
    }

    pub fn eql(other: TokenBudgetCheck): bool {
        if (_.token_count != other.token_count) { return false; }
        if (_.max_tokens != other.max_tokens) { return false; }
        if (_.exceeded != other.exceeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"token_count\":")?;
        pushGqlU64(alloc, &out, _.token_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_tokens\":")?;
        pushGqlU64(alloc, &out, _.max_tokens as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exceeded\":")?;
        out.appendSlice(alloc, if (_.exceeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FragmentExpansionGuard {
    pub expanded_nodes: usize = 0;
    pub max_expanded_nodes: usize = 50000;
    pub exceeded: bool = false;

    pub static fn init(): FragmentExpansionGuard { return FragmentExpansionGuard{}; }

    pub fn withExpandedNodes(*_, val: usize): *FragmentExpansionGuard {
        _.expanded_nodes = val;
        return _;
    }

    pub fn getExpandedNodes(): usize {
        return _.expanded_nodes;
    }

    pub fn withMaxExpandedNodes(*_, val: usize): *FragmentExpansionGuard {
        _.max_expanded_nodes = val;
        return _;
    }

    pub fn getMaxExpandedNodes(): usize {
        return _.max_expanded_nodes;
    }

    pub fn withExceeded(*_, val: bool): *FragmentExpansionGuard {
        _.exceeded = val;
        return _;
    }

    pub fn getExceeded(): bool {
        return _.exceeded;
    }

    pub fn reset(*_) {
        _.expanded_nodes = 0;
        _.max_expanded_nodes = 50000;
        _.exceeded = false;
    }

    pub fn eql(other: FragmentExpansionGuard): bool {
        if (_.expanded_nodes != other.expanded_nodes) { return false; }
        if (_.max_expanded_nodes != other.max_expanded_nodes) { return false; }
        if (_.exceeded != other.exceeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"expanded_nodes\":")?;
        pushGqlU64(alloc, &out, _.expanded_nodes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_expanded_nodes\":")?;
        pushGqlU64(alloc, &out, _.max_expanded_nodes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exceeded\":")?;
        out.appendSlice(alloc, if (_.exceeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchCostSummary {
    pub operations: usize = 0;
    pub total_complexity: usize = 0;
    pub max_batch_complexity: usize = 5000;
    pub allowed: bool = true;

    pub static fn init(): BatchCostSummary { return BatchCostSummary{}; }

    pub fn withOperations(*_, val: usize): *BatchCostSummary {
        _.operations = val;
        return _;
    }

    pub fn getOperations(): usize {
        return _.operations;
    }

    pub fn withTotalComplexity(*_, val: usize): *BatchCostSummary {
        _.total_complexity = val;
        return _;
    }

    pub fn getTotalComplexity(): usize {
        return _.total_complexity;
    }

    pub fn withMaxBatchComplexity(*_, val: usize): *BatchCostSummary {
        _.max_batch_complexity = val;
        return _;
    }

    pub fn getMaxBatchComplexity(): usize {
        return _.max_batch_complexity;
    }

    pub fn withAllowed(*_, val: bool): *BatchCostSummary {
        _.allowed = val;
        return _;
    }

    pub fn getAllowed(): bool {
        return _.allowed;
    }

    pub fn reset(*_) {
        _.operations = 0;
        _.total_complexity = 0;
        _.max_batch_complexity = 5000;
        _.allowed = true;
    }

    pub fn eql(other: BatchCostSummary): bool {
        if (_.operations != other.operations) { return false; }
        if (_.total_complexity != other.total_complexity) { return false; }
        if (_.max_batch_complexity != other.max_batch_complexity) { return false; }
        if (_.allowed != other.allowed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"operations\":")?;
        pushGqlU64(alloc, &out, _.operations as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_complexity\":")?;
        pushGqlU64(alloc, &out, _.total_complexity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_batch_complexity\":")?;
        pushGqlU64(alloc, &out, _.max_batch_complexity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allowed\":")?;
        out.appendSlice(alloc, if (_.allowed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IntrospectionThrottle {
    pub enabled: bool = true;
    pub max_depth: usize = 16;
    pub requests_seen: u64 = 0;
    pub blocked: u64 = 0;

    pub static fn init(): IntrospectionThrottle { return IntrospectionThrottle{}; }

    pub fn withEnabled(*_, val: bool): *IntrospectionThrottle {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn withMaxDepth(*_, val: usize): *IntrospectionThrottle {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn withRequestsSeen(*_, val: u64): *IntrospectionThrottle {
        _.requests_seen = val;
        return _;
    }

    pub fn getRequestsSeen(): u64 {
        return _.requests_seen;
    }

    pub fn withBlocked(*_, val: u64): *IntrospectionThrottle {
        _.blocked = val;
        return _;
    }

    pub fn getBlocked(): u64 {
        return _.blocked;
    }

    pub fn reset(*_) {
        _.enabled = true;
        _.max_depth = 16;
        _.requests_seen = 0;
        _.blocked = 0;
    }

    pub fn eql(other: IntrospectionThrottle): bool {
        if (_.enabled != other.enabled) { return false; }
        if (_.max_depth != other.max_depth) { return false; }
        if (_.requests_seen != other.requests_seen) { return false; }
        if (_.blocked != other.blocked) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_depth\":")?;
        pushGqlU64(alloc, &out, _.max_depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"requests_seen\":")?;
        pushGqlU64(alloc, &out, _.requests_seen as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"blocked\":")?;
        pushGqlU64(alloc, &out, _.blocked as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RecursiveTypeGuard {
    pub type_name: string = "";
    pub nesting_level: usize = 0;
    pub max_nesting: usize = 8;
    pub exceeded: bool = false;

    pub static fn init(): RecursiveTypeGuard { return RecursiveTypeGuard{}; }

    pub fn withTypeName(*_, val: string): *RecursiveTypeGuard {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withNestingLevel(*_, val: usize): *RecursiveTypeGuard {
        _.nesting_level = val;
        return _;
    }

    pub fn getNestingLevel(): usize {
        return _.nesting_level;
    }

    pub fn withMaxNesting(*_, val: usize): *RecursiveTypeGuard {
        _.max_nesting = val;
        return _;
    }

    pub fn getMaxNesting(): usize {
        return _.max_nesting;
    }

    pub fn withExceeded(*_, val: bool): *RecursiveTypeGuard {
        _.exceeded = val;
        return _;
    }

    pub fn getExceeded(): bool {
        return _.exceeded;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.nesting_level = 0;
        _.max_nesting = 8;
        _.exceeded = false;
    }

    pub fn eql(other: RecursiveTypeGuard): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.nesting_level != other.nesting_level) { return false; }
        if (_.max_nesting != other.max_nesting) { return false; }
        if (_.exceeded != other.exceeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"nesting_level\":")?;
        pushGqlU64(alloc, &out, _.nesting_level as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_nesting\":")?;
        pushGqlU64(alloc, &out, _.max_nesting as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exceeded\":")?;
        out.appendSlice(alloc, if (_.exceeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ComplexityAuditEvent {
    pub operation_name: string = "";
    pub depth: usize = 0;
    pub complexity: usize = 0;
    pub rejected: bool = false;

    pub static fn init(): ComplexityAuditEvent { return ComplexityAuditEvent{}; }

    pub fn withOperationName(*_, val: string): *ComplexityAuditEvent {
        _.operation_name = val;
        return _;
    }

    pub fn getOperationName(): string {
        return _.operation_name;
    }

    pub fn withDepth(*_, val: usize): *ComplexityAuditEvent {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn withComplexity(*_, val: usize): *ComplexityAuditEvent {
        _.complexity = val;
        return _;
    }

    pub fn getComplexity(): usize {
        return _.complexity;
    }

    pub fn withRejected(*_, val: bool): *ComplexityAuditEvent {
        _.rejected = val;
        return _;
    }

    pub fn getRejected(): bool {
        return _.rejected;
    }

    pub fn reset(*_) {
        _.operation_name = "";
        _.depth = 0;
        _.complexity = 0;
        _.rejected = false;
    }

    pub fn eql(other: ComplexityAuditEvent): bool {
        if (!std.mem.eql(u8, _.operation_name, other.operation_name)) { return false; }
        if (_.depth != other.depth) { return false; }
        if (_.complexity != other.complexity) { return false; }
        if (_.rejected != other.rejected) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"operation_name\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"complexity\":")?;
        pushGqlU64(alloc, &out, _.complexity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"rejected\":")?;
        out.appendSlice(alloc, if (_.rejected) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveBudgetCheck {
    pub directive_count: usize = 0;
    pub max_directives: usize = 64;
    pub exceeded: bool = false;

    pub static fn init(): DirectiveBudgetCheck { return DirectiveBudgetCheck{}; }

    pub fn withDirectiveCount(*_, val: usize): *DirectiveBudgetCheck {
        _.directive_count = val;
        return _;
    }

    pub fn getDirectiveCount(): usize {
        return _.directive_count;
    }

    pub fn withMaxDirectives(*_, val: usize): *DirectiveBudgetCheck {
        _.max_directives = val;
        return _;
    }

    pub fn getMaxDirectives(): usize {
        return _.max_directives;
    }

    pub fn withExceeded(*_, val: bool): *DirectiveBudgetCheck {
        _.exceeded = val;
        return _;
    }

    pub fn getExceeded(): bool {
        return _.exceeded;
    }

    pub fn reset(*_) {
        _.directive_count = 0;
        _.max_directives = 64;
        _.exceeded = false;
    }

    pub fn eql(other: DirectiveBudgetCheck): bool {
        if (_.directive_count != other.directive_count) { return false; }
        if (_.max_directives != other.max_directives) { return false; }
        if (_.exceeded != other.exceeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"directive_count\":")?;
        pushGqlU64(alloc, &out, _.directive_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_directives\":")?;
        pushGqlU64(alloc, &out, _.max_directives as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exceeded\":")?;
        out.appendSlice(alloc, if (_.exceeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SelectionSetStats {
    pub total_fields: usize = 0;
    pub inline_fragments: usize = 0;
    pub named_spreads: usize = 0;
    pub max_width: usize = 0;

    pub static fn init(): SelectionSetStats { return SelectionSetStats{}; }

    pub fn withTotalFields(*_, val: usize): *SelectionSetStats {
        _.total_fields = val;
        return _;
    }

    pub fn getTotalFields(): usize {
        return _.total_fields;
    }

    pub fn withInlineFragments(*_, val: usize): *SelectionSetStats {
        _.inline_fragments = val;
        return _;
    }

    pub fn getInlineFragments(): usize {
        return _.inline_fragments;
    }

    pub fn withNamedSpreads(*_, val: usize): *SelectionSetStats {
        _.named_spreads = val;
        return _;
    }

    pub fn getNamedSpreads(): usize {
        return _.named_spreads;
    }

    pub fn withMaxWidth(*_, val: usize): *SelectionSetStats {
        _.max_width = val;
        return _;
    }

    pub fn getMaxWidth(): usize {
        return _.max_width;
    }

    pub fn reset(*_) {
        _.total_fields = 0;
        _.inline_fragments = 0;
        _.named_spreads = 0;
        _.max_width = 0;
    }

    pub fn eql(other: SelectionSetStats): bool {
        if (_.total_fields != other.total_fields) { return false; }
        if (_.inline_fragments != other.inline_fragments) { return false; }
        if (_.named_spreads != other.named_spreads) { return false; }
        if (_.max_width != other.max_width) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total_fields\":")?;
        pushGqlU64(alloc, &out, _.total_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inline_fragments\":")?;
        pushGqlU64(alloc, &out, _.inline_fragments as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"named_spreads\":")?;
        pushGqlU64(alloc, &out, _.named_spreads as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_width\":")?;
        pushGqlU64(alloc, &out, _.max_width as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct VariableSizeGuard {
    pub variable_count: usize = 0;
    pub total_bytes: usize = 0;
    pub max_bytes: usize = 1048576;
    pub exceeded: bool = false;

    pub static fn init(): VariableSizeGuard { return VariableSizeGuard{}; }

    pub fn withVariableCount(*_, val: usize): *VariableSizeGuard {
        _.variable_count = val;
        return _;
    }

    pub fn getVariableCount(): usize {
        return _.variable_count;
    }

    pub fn withTotalBytes(*_, val: usize): *VariableSizeGuard {
        _.total_bytes = val;
        return _;
    }

    pub fn getTotalBytes(): usize {
        return _.total_bytes;
    }

    pub fn withMaxBytes(*_, val: usize): *VariableSizeGuard {
        _.max_bytes = val;
        return _;
    }

    pub fn getMaxBytes(): usize {
        return _.max_bytes;
    }

    pub fn withExceeded(*_, val: bool): *VariableSizeGuard {
        _.exceeded = val;
        return _;
    }

    pub fn getExceeded(): bool {
        return _.exceeded;
    }

    pub fn reset(*_) {
        _.variable_count = 0;
        _.total_bytes = 0;
        _.max_bytes = 1048576;
        _.exceeded = false;
    }

    pub fn eql(other: VariableSizeGuard): bool {
        if (_.variable_count != other.variable_count) { return false; }
        if (_.total_bytes != other.total_bytes) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.exceeded != other.exceeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"variable_count\":")?;
        pushGqlU64(alloc, &out, _.variable_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_bytes\":")?;
        pushGqlU64(alloc, &out, _.total_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        pushGqlU64(alloc, &out, _.max_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exceeded\":")?;
        out.appendSlice(alloc, if (_.exceeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct QuerySecurityPolicy {
    pub allow_introspection: bool = true;
    pub allow_mutations: bool = true;
    pub allow_subscriptions: bool = true;
    pub require_persisted: bool = false;

    pub static fn init(): QuerySecurityPolicy { return QuerySecurityPolicy{}; }

    pub fn withAllowIntrospection(*_, val: bool): *QuerySecurityPolicy {
        _.allow_introspection = val;
        return _;
    }

    pub fn getAllowIntrospection(): bool {
        return _.allow_introspection;
    }

    pub fn withAllowMutations(*_, val: bool): *QuerySecurityPolicy {
        _.allow_mutations = val;
        return _;
    }

    pub fn getAllowMutations(): bool {
        return _.allow_mutations;
    }

    pub fn withAllowSubscriptions(*_, val: bool): *QuerySecurityPolicy {
        _.allow_subscriptions = val;
        return _;
    }

    pub fn getAllowSubscriptions(): bool {
        return _.allow_subscriptions;
    }

    pub fn withRequirePersisted(*_, val: bool): *QuerySecurityPolicy {
        _.require_persisted = val;
        return _;
    }

    pub fn getRequirePersisted(): bool {
        return _.require_persisted;
    }

    pub fn reset(*_) {
        _.allow_introspection = true;
        _.allow_mutations = true;
        _.allow_subscriptions = true;
        _.require_persisted = false;
    }

    pub fn eql(other: QuerySecurityPolicy): bool {
        if (_.allow_introspection != other.allow_introspection) { return false; }
        if (_.allow_mutations != other.allow_mutations) { return false; }
        if (_.allow_subscriptions != other.allow_subscriptions) { return false; }
        if (_.require_persisted != other.require_persisted) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"allow_introspection\":")?;
        out.appendSlice(alloc, if (_.allow_introspection) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_mutations\":")?;
        out.appendSlice(alloc, if (_.allow_mutations) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_subscriptions\":")?;
        out.appendSlice(alloc, if (_.allow_subscriptions) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"require_persisted\":")?;
        out.appendSlice(alloc, if (_.require_persisted) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

