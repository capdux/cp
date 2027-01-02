// Apollo Federation v2.3-v2.9 Directives, Auth Scopes, Cost/ListSize, and Query Plan DTOs
const std = @import("std");
import { OwnedBytes } from "cap:col";
import { GqlErr, appendEscapedJsonString } from "./value.cp";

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

pub struct FedAuthenticatedDir {
    pub target_type: string = "";
    pub target_field: string = "";
    pub required: bool = true;

    pub static fn init(): FedAuthenticatedDir { return FedAuthenticatedDir{}; }

    pub fn withTargetType(*_, val: string): *FedAuthenticatedDir {
        _.target_type = val;
        return _;
    }

    pub fn getTargetType(): string {
        return _.target_type;
    }

    pub fn withTargetField(*_, val: string): *FedAuthenticatedDir {
        _.target_field = val;
        return _;
    }

    pub fn getTargetField(): string {
        return _.target_field;
    }

    pub fn withRequired(*_, val: bool): *FedAuthenticatedDir {
        _.required = val;
        return _;
    }

    pub fn getRequired(): bool {
        return _.required;
    }

    pub fn reset(*_) {
        _.target_type = "";
        _.target_field = "";
        _.required = true;
    }

    pub fn eql(other: FedAuthenticatedDir): bool {
        if (!std.mem.eql(u8, _.target_type, other.target_type)) { return false; }
        if (!std.mem.eql(u8, _.target_field, other.target_field)) { return false; }
        if (_.required != other.required) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"target_type\":")?;
        appendEscapedJsonString(&out, _.target_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"target_field\":")?;
        appendEscapedJsonString(&out, _.target_field)?;
        out.appendByte(',')?;
        out.appendSlice("\"required\":")?;
        out.appendSlice(if (_.required) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedRequiresScopesDir {
    pub target_type: string = "";
    pub target_field: string = "";
    pub scope_expr: string = "";
    pub scope_count: usize = 1;

    pub static fn init(): FedRequiresScopesDir { return FedRequiresScopesDir{}; }

    pub fn withTargetType(*_, val: string): *FedRequiresScopesDir {
        _.target_type = val;
        return _;
    }

    pub fn getTargetType(): string {
        return _.target_type;
    }

    pub fn withTargetField(*_, val: string): *FedRequiresScopesDir {
        _.target_field = val;
        return _;
    }

    pub fn getTargetField(): string {
        return _.target_field;
    }

    pub fn withScopeExpr(*_, val: string): *FedRequiresScopesDir {
        _.scope_expr = val;
        return _;
    }

    pub fn getScopeExpr(): string {
        return _.scope_expr;
    }

    pub fn withScopeCount(*_, val: usize): *FedRequiresScopesDir {
        _.scope_count = val;
        return _;
    }

    pub fn getScopeCount(): usize {
        return _.scope_count;
    }

    pub fn reset(*_) {
        _.target_type = "";
        _.target_field = "";
        _.scope_expr = "";
        _.scope_count = 1;
    }

    pub fn eql(other: FedRequiresScopesDir): bool {
        if (!std.mem.eql(u8, _.target_type, other.target_type)) { return false; }
        if (!std.mem.eql(u8, _.target_field, other.target_field)) { return false; }
        if (!std.mem.eql(u8, _.scope_expr, other.scope_expr)) { return false; }
        if (_.scope_count != other.scope_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"target_type\":")?;
        appendEscapedJsonString(&out, _.target_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"target_field\":")?;
        appendEscapedJsonString(&out, _.target_field)?;
        out.appendByte(',')?;
        out.appendSlice("\"scope_expr\":")?;
        appendEscapedJsonString(&out, _.scope_expr)?;
        out.appendByte(',')?;
        out.appendSlice("\"scope_count\":")?;
        pushGqlU64(&out, _.scope_count as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedPolicyDir {
    pub target_type: string = "";
    pub target_field: string = "";
    pub policy_name: string = "";
    pub policy_count: usize = 1;

    pub static fn init(): FedPolicyDir { return FedPolicyDir{}; }

    pub fn withTargetType(*_, val: string): *FedPolicyDir {
        _.target_type = val;
        return _;
    }

    pub fn getTargetType(): string {
        return _.target_type;
    }

    pub fn withTargetField(*_, val: string): *FedPolicyDir {
        _.target_field = val;
        return _;
    }

    pub fn getTargetField(): string {
        return _.target_field;
    }

    pub fn withPolicyName(*_, val: string): *FedPolicyDir {
        _.policy_name = val;
        return _;
    }

    pub fn getPolicyName(): string {
        return _.policy_name;
    }

    pub fn withPolicyCount(*_, val: usize): *FedPolicyDir {
        _.policy_count = val;
        return _;
    }

    pub fn getPolicyCount(): usize {
        return _.policy_count;
    }

    pub fn reset(*_) {
        _.target_type = "";
        _.target_field = "";
        _.policy_name = "";
        _.policy_count = 1;
    }

    pub fn eql(other: FedPolicyDir): bool {
        if (!std.mem.eql(u8, _.target_type, other.target_type)) { return false; }
        if (!std.mem.eql(u8, _.target_field, other.target_field)) { return false; }
        if (!std.mem.eql(u8, _.policy_name, other.policy_name)) { return false; }
        if (_.policy_count != other.policy_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"target_type\":")?;
        appendEscapedJsonString(&out, _.target_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"target_field\":")?;
        appendEscapedJsonString(&out, _.target_field)?;
        out.appendByte(',')?;
        out.appendSlice("\"policy_name\":")?;
        appendEscapedJsonString(&out, _.policy_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"policy_count\":")?;
        pushGqlU64(&out, _.policy_count as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedContextDir {
    pub type_name: string = "";
    pub context_name: string = "";
    pub active: bool = true;

    pub static fn init(): FedContextDir { return FedContextDir{}; }

    pub fn withTypeName(*_, val: string): *FedContextDir {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withContextName(*_, val: string): *FedContextDir {
        _.context_name = val;
        return _;
    }

    pub fn getContextName(): string {
        return _.context_name;
    }

    pub fn withActive(*_, val: bool): *FedContextDir {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.context_name = "";
        _.active = true;
    }

    pub fn eql(other: FedContextDir): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.context_name, other.context_name)) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"type_name\":")?;
        appendEscapedJsonString(&out, _.type_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"context_name\":")?;
        appendEscapedJsonString(&out, _.context_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"active\":")?;
        out.appendSlice(if (_.active) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedFromContextDir {
    pub field_name: string = "";
    pub arg_name: string = "";
    pub selection: string = "";

    pub static fn init(): FedFromContextDir { return FedFromContextDir{}; }

    pub fn withFieldName(*_, val: string): *FedFromContextDir {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withArgName(*_, val: string): *FedFromContextDir {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn withSelection(*_, val: string): *FedFromContextDir {
        _.selection = val;
        return _;
    }

    pub fn getSelection(): string {
        return _.selection;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.arg_name = "";
        _.selection = "";
    }

    pub fn eql(other: FedFromContextDir): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        if (!std.mem.eql(u8, _.selection, other.selection)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"field_name\":")?;
        appendEscapedJsonString(&out, _.field_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"arg_name\":")?;
        appendEscapedJsonString(&out, _.arg_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"selection\":")?;
        appendEscapedJsonString(&out, _.selection)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedCostDirective {
    pub target_name: string = "";
    pub weight: i32 = 1;
    pub is_type_cost: bool = false;

    pub static fn init(): FedCostDirective { return FedCostDirective{}; }

    pub fn withTargetName(*_, val: string): *FedCostDirective {
        _.target_name = val;
        return _;
    }

    pub fn getTargetName(): string {
        return _.target_name;
    }

    pub fn withWeight(*_, val: i32): *FedCostDirective {
        _.weight = val;
        return _;
    }

    pub fn getWeight(): i32 {
        return _.weight;
    }

    pub fn withIsTypeCost(*_, val: bool): *FedCostDirective {
        _.is_type_cost = val;
        return _;
    }

    pub fn getIsTypeCost(): bool {
        return _.is_type_cost;
    }

    pub fn reset(*_) {
        _.target_name = "";
        _.weight = 1;
        _.is_type_cost = false;
    }

    pub fn eql(other: FedCostDirective): bool {
        if (!std.mem.eql(u8, _.target_name, other.target_name)) { return false; }
        if (_.weight != other.weight) { return false; }
        if (_.is_type_cost != other.is_type_cost) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"target_name\":")?;
        appendEscapedJsonString(&out, _.target_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"weight\":")?;
        pushGqlI64(&out, _.weight as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"is_type_cost\":")?;
        out.appendSlice(if (_.is_type_cost) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedListSizeDirective {
    pub field_name: string = "";
    pub assumed_size: usize = 10;
    pub slicing_arg: string = "first";
    pub require_one_slicing_arg: bool = true;

    pub static fn init(): FedListSizeDirective { return FedListSizeDirective{}; }

    pub fn withFieldName(*_, val: string): *FedListSizeDirective {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withAssumedSize(*_, val: usize): *FedListSizeDirective {
        _.assumed_size = val;
        return _;
    }

    pub fn getAssumedSize(): usize {
        return _.assumed_size;
    }

    pub fn withSlicingArg(*_, val: string): *FedListSizeDirective {
        _.slicing_arg = val;
        return _;
    }

    pub fn getSlicingArg(): string {
        return _.slicing_arg;
    }

    pub fn withRequireOneSlicingArg(*_, val: bool): *FedListSizeDirective {
        _.require_one_slicing_arg = val;
        return _;
    }

    pub fn getRequireOneSlicingArg(): bool {
        return _.require_one_slicing_arg;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.assumed_size = 10;
        _.slicing_arg = "first";
        _.require_one_slicing_arg = true;
    }

    pub fn eql(other: FedListSizeDirective): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.assumed_size != other.assumed_size) { return false; }
        if (!std.mem.eql(u8, _.slicing_arg, other.slicing_arg)) { return false; }
        if (_.require_one_slicing_arg != other.require_one_slicing_arg) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"field_name\":")?;
        appendEscapedJsonString(&out, _.field_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"assumed_size\":")?;
        pushGqlU64(&out, _.assumed_size as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"slicing_arg\":")?;
        appendEscapedJsonString(&out, _.slicing_arg)?;
        out.appendByte(',')?;
        out.appendSlice("\"require_one_slicing_arg\":")?;
        out.appendSlice(if (_.require_one_slicing_arg) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct SubgraphCompositionMeta {
    pub subgraph_name: string = "";
    pub routing_url: string = "";
    pub fed_version: string = "2.7";
    pub entity_count: usize = 0;
    pub composed: bool = true;

    pub static fn init(): SubgraphCompositionMeta { return SubgraphCompositionMeta{}; }

    pub fn withSubgraphName(*_, val: string): *SubgraphCompositionMeta {
        _.subgraph_name = val;
        return _;
    }

    pub fn getSubgraphName(): string {
        return _.subgraph_name;
    }

    pub fn withRoutingUrl(*_, val: string): *SubgraphCompositionMeta {
        _.routing_url = val;
        return _;
    }

    pub fn getRoutingUrl(): string {
        return _.routing_url;
    }

    pub fn withFedVersion(*_, val: string): *SubgraphCompositionMeta {
        _.fed_version = val;
        return _;
    }

    pub fn getFedVersion(): string {
        return _.fed_version;
    }

    pub fn withEntityCount(*_, val: usize): *SubgraphCompositionMeta {
        _.entity_count = val;
        return _;
    }

    pub fn getEntityCount(): usize {
        return _.entity_count;
    }

    pub fn withComposed(*_, val: bool): *SubgraphCompositionMeta {
        _.composed = val;
        return _;
    }

    pub fn getComposed(): bool {
        return _.composed;
    }

    pub fn reset(*_) {
        _.subgraph_name = "";
        _.routing_url = "";
        _.fed_version = "2.7";
        _.entity_count = 0;
        _.composed = true;
    }

    pub fn eql(other: SubgraphCompositionMeta): bool {
        if (!std.mem.eql(u8, _.subgraph_name, other.subgraph_name)) { return false; }
        if (!std.mem.eql(u8, _.routing_url, other.routing_url)) { return false; }
        if (!std.mem.eql(u8, _.fed_version, other.fed_version)) { return false; }
        if (_.entity_count != other.entity_count) { return false; }
        if (_.composed != other.composed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"subgraph_name\":")?;
        appendEscapedJsonString(&out, _.subgraph_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"routing_url\":")?;
        appendEscapedJsonString(&out, _.routing_url)?;
        out.appendByte(',')?;
        out.appendSlice("\"fed_version\":")?;
        appendEscapedJsonString(&out, _.fed_version)?;
        out.appendByte(',')?;
        out.appendSlice("\"entity_count\":")?;
        pushGqlU64(&out, _.entity_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"composed\":")?;
        out.appendSlice(if (_.composed) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct QueryPlanFetchNode {
    pub service_name: string = "";
    pub requires_count: usize = 0;
    pub operation_bytes: usize = 0;
    pub estimated_cost: usize = 1;

    pub static fn init(): QueryPlanFetchNode { return QueryPlanFetchNode{}; }

    pub fn withServiceName(*_, val: string): *QueryPlanFetchNode {
        _.service_name = val;
        return _;
    }

    pub fn getServiceName(): string {
        return _.service_name;
    }

    pub fn withRequiresCount(*_, val: usize): *QueryPlanFetchNode {
        _.requires_count = val;
        return _;
    }

    pub fn getRequiresCount(): usize {
        return _.requires_count;
    }

    pub fn withOperationBytes(*_, val: usize): *QueryPlanFetchNode {
        _.operation_bytes = val;
        return _;
    }

    pub fn getOperationBytes(): usize {
        return _.operation_bytes;
    }

    pub fn withEstimatedCost(*_, val: usize): *QueryPlanFetchNode {
        _.estimated_cost = val;
        return _;
    }

    pub fn getEstimatedCost(): usize {
        return _.estimated_cost;
    }

    pub fn reset(*_) {
        _.service_name = "";
        _.requires_count = 0;
        _.operation_bytes = 0;
        _.estimated_cost = 1;
    }

    pub fn eql(other: QueryPlanFetchNode): bool {
        if (!std.mem.eql(u8, _.service_name, other.service_name)) { return false; }
        if (_.requires_count != other.requires_count) { return false; }
        if (_.operation_bytes != other.operation_bytes) { return false; }
        if (_.estimated_cost != other.estimated_cost) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"service_name\":")?;
        appendEscapedJsonString(&out, _.service_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"requires_count\":")?;
        pushGqlU64(&out, _.requires_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"operation_bytes\":")?;
        pushGqlU64(&out, _.operation_bytes as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"estimated_cost\":")?;
        pushGqlU64(&out, _.estimated_cost as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct QueryPlanSequence {
    pub step_count: usize = 0;
    pub parallel_branches: usize = 0;
    pub total_fetches: usize = 0;
    pub plan_us: u64 = 0;

    pub static fn init(): QueryPlanSequence { return QueryPlanSequence{}; }

    pub fn withStepCount(*_, val: usize): *QueryPlanSequence {
        _.step_count = val;
        return _;
    }

    pub fn getStepCount(): usize {
        return _.step_count;
    }

    pub fn withParallelBranches(*_, val: usize): *QueryPlanSequence {
        _.parallel_branches = val;
        return _;
    }

    pub fn getParallelBranches(): usize {
        return _.parallel_branches;
    }

    pub fn withTotalFetches(*_, val: usize): *QueryPlanSequence {
        _.total_fetches = val;
        return _;
    }

    pub fn getTotalFetches(): usize {
        return _.total_fetches;
    }

    pub fn withPlanUs(*_, val: u64): *QueryPlanSequence {
        _.plan_us = val;
        return _;
    }

    pub fn getPlanUs(): u64 {
        return _.plan_us;
    }

    pub fn reset(*_) {
        _.step_count = 0;
        _.parallel_branches = 0;
        _.total_fetches = 0;
        _.plan_us = 0;
    }

    pub fn eql(other: QueryPlanSequence): bool {
        if (_.step_count != other.step_count) { return false; }
        if (_.parallel_branches != other.parallel_branches) { return false; }
        if (_.total_fetches != other.total_fetches) { return false; }
        if (_.plan_us != other.plan_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"step_count\":")?;
        pushGqlU64(&out, _.step_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"parallel_branches\":")?;
        pushGqlU64(&out, _.parallel_branches as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_fetches\":")?;
        pushGqlU64(&out, _.total_fetches as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"plan_us\":")?;
        pushGqlU64(&out, _.plan_us as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct EntityKeyMatchResult {
    pub typename: string = "";
    pub key_fields: string = "id";
    pub matched: bool = true;
    pub resolvable: bool = true;

    pub static fn init(): EntityKeyMatchResult { return EntityKeyMatchResult{}; }

    pub fn withTypename(*_, val: string): *EntityKeyMatchResult {
        _.typename = val;
        return _;
    }

    pub fn getTypename(): string {
        return _.typename;
    }

    pub fn withKeyFields(*_, val: string): *EntityKeyMatchResult {
        _.key_fields = val;
        return _;
    }

    pub fn getKeyFields(): string {
        return _.key_fields;
    }

    pub fn withMatched(*_, val: bool): *EntityKeyMatchResult {
        _.matched = val;
        return _;
    }

    pub fn getMatched(): bool {
        return _.matched;
    }

    pub fn withResolvable(*_, val: bool): *EntityKeyMatchResult {
        _.resolvable = val;
        return _;
    }

    pub fn getResolvable(): bool {
        return _.resolvable;
    }

    pub fn reset(*_) {
        _.typename = "";
        _.key_fields = "id";
        _.matched = true;
        _.resolvable = true;
    }

    pub fn eql(other: EntityKeyMatchResult): bool {
        if (!std.mem.eql(u8, _.typename, other.typename)) { return false; }
        if (!std.mem.eql(u8, _.key_fields, other.key_fields)) { return false; }
        if (_.matched != other.matched) { return false; }
        if (_.resolvable != other.resolvable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"typename\":")?;
        appendEscapedJsonString(&out, _.typename)?;
        out.appendByte(',')?;
        out.appendSlice("\"key_fields\":")?;
        appendEscapedJsonString(&out, _.key_fields)?;
        out.appendByte(',')?;
        out.appendSlice("\"matched\":")?;
        out.appendSlice(if (_.matched) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"resolvable\":")?;
        out.appendSlice(if (_.resolvable) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct SubgraphOverrideMeta {
    pub field_name: string = "";
    pub from_subgraph: string = "";
    pub label: string = "";
    pub percentage: u8 = 100;

    pub static fn init(): SubgraphOverrideMeta { return SubgraphOverrideMeta{}; }

    pub fn withFieldName(*_, val: string): *SubgraphOverrideMeta {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withFromSubgraph(*_, val: string): *SubgraphOverrideMeta {
        _.from_subgraph = val;
        return _;
    }

    pub fn getFromSubgraph(): string {
        return _.from_subgraph;
    }

    pub fn withLabel(*_, val: string): *SubgraphOverrideMeta {
        _.label = val;
        return _;
    }

    pub fn getLabel(): string {
        return _.label;
    }

    pub fn withPercentage(*_, val: u8): *SubgraphOverrideMeta {
        _.percentage = val;
        return _;
    }

    pub fn getPercentage(): u8 {
        return _.percentage;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.from_subgraph = "";
        _.label = "";
        _.percentage = 100;
    }

    pub fn eql(other: SubgraphOverrideMeta): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.from_subgraph, other.from_subgraph)) { return false; }
        if (!std.mem.eql(u8, _.label, other.label)) { return false; }
        if (_.percentage != other.percentage) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"field_name\":")?;
        appendEscapedJsonString(&out, _.field_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"from_subgraph\":")?;
        appendEscapedJsonString(&out, _.from_subgraph)?;
        out.appendByte(',')?;
        out.appendSlice("\"label\":")?;
        appendEscapedJsonString(&out, _.label)?;
        out.appendByte(',')?;
        out.appendSlice("\"percentage\":")?;
        pushGqlU64(&out, _.percentage as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct SupergraphMetadata {
    pub subgraph_count: usize = 0;
    pub type_count: usize = 0;
    pub entity_count: usize = 0;
    pub schema_hash: u64 = 0;

    pub static fn init(): SupergraphMetadata { return SupergraphMetadata{}; }

    pub fn withSubgraphCount(*_, val: usize): *SupergraphMetadata {
        _.subgraph_count = val;
        return _;
    }

    pub fn getSubgraphCount(): usize {
        return _.subgraph_count;
    }

    pub fn withTypeCount(*_, val: usize): *SupergraphMetadata {
        _.type_count = val;
        return _;
    }

    pub fn getTypeCount(): usize {
        return _.type_count;
    }

    pub fn withEntityCount(*_, val: usize): *SupergraphMetadata {
        _.entity_count = val;
        return _;
    }

    pub fn getEntityCount(): usize {
        return _.entity_count;
    }

    pub fn withSchemaHash(*_, val: u64): *SupergraphMetadata {
        _.schema_hash = val;
        return _;
    }

    pub fn getSchemaHash(): u64 {
        return _.schema_hash;
    }

    pub fn reset(*_) {
        _.subgraph_count = 0;
        _.type_count = 0;
        _.entity_count = 0;
        _.schema_hash = 0;
    }

    pub fn eql(other: SupergraphMetadata): bool {
        if (_.subgraph_count != other.subgraph_count) { return false; }
        if (_.type_count != other.type_count) { return false; }
        if (_.entity_count != other.entity_count) { return false; }
        if (_.schema_hash != other.schema_hash) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"subgraph_count\":")?;
        pushGqlU64(&out, _.subgraph_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"type_count\":")?;
        pushGqlU64(&out, _.type_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"entity_count\":")?;
        pushGqlU64(&out, _.entity_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"schema_hash\":")?;
        pushGqlU64(&out, _.schema_hash as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedExternalFieldCheck {
    pub type_name: string = "";
    pub field_name: string = "";
    pub provided_by_key: bool = false;
    pub valid: bool = true;

    pub static fn init(): FedExternalFieldCheck { return FedExternalFieldCheck{}; }

    pub fn withTypeName(*_, val: string): *FedExternalFieldCheck {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFieldName(*_, val: string): *FedExternalFieldCheck {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withProvidedByKey(*_, val: bool): *FedExternalFieldCheck {
        _.provided_by_key = val;
        return _;
    }

    pub fn getProvidedByKey(): bool {
        return _.provided_by_key;
    }

    pub fn withValid(*_, val: bool): *FedExternalFieldCheck {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.field_name = "";
        _.provided_by_key = false;
        _.valid = true;
    }

    pub fn eql(other: FedExternalFieldCheck): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.provided_by_key != other.provided_by_key) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"type_name\":")?;
        appendEscapedJsonString(&out, _.type_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"field_name\":")?;
        appendEscapedJsonString(&out, _.field_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"provided_by_key\":")?;
        out.appendSlice(if (_.provided_by_key) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"valid\":")?;
        out.appendSlice(if (_.valid) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedShareableCheck {
    pub type_name: string = "";
    pub field_name: string = "";
    pub owner_count: usize = 1;
    pub conflict: bool = false;

    pub static fn init(): FedShareableCheck { return FedShareableCheck{}; }

    pub fn withTypeName(*_, val: string): *FedShareableCheck {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFieldName(*_, val: string): *FedShareableCheck {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withOwnerCount(*_, val: usize): *FedShareableCheck {
        _.owner_count = val;
        return _;
    }

    pub fn getOwnerCount(): usize {
        return _.owner_count;
    }

    pub fn withConflict(*_, val: bool): *FedShareableCheck {
        _.conflict = val;
        return _;
    }

    pub fn getConflict(): bool {
        return _.conflict;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.field_name = "";
        _.owner_count = 1;
        _.conflict = false;
    }

    pub fn eql(other: FedShareableCheck): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.owner_count != other.owner_count) { return false; }
        if (_.conflict != other.conflict) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"type_name\":")?;
        appendEscapedJsonString(&out, _.type_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"field_name\":")?;
        appendEscapedJsonString(&out, _.field_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"owner_count\":")?;
        pushGqlU64(&out, _.owner_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"conflict\":")?;
        out.appendSlice(if (_.conflict) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct FedInaccessibleFilter {
    pub hidden_types: usize = 0;
    pub hidden_fields: usize = 0;
    pub hidden_args: usize = 0;
    pub hidden_enum_vals: usize = 0;

    pub static fn init(): FedInaccessibleFilter { return FedInaccessibleFilter{}; }

    pub fn withHiddenTypes(*_, val: usize): *FedInaccessibleFilter {
        _.hidden_types = val;
        return _;
    }

    pub fn getHiddenTypes(): usize {
        return _.hidden_types;
    }

    pub fn withHiddenFields(*_, val: usize): *FedInaccessibleFilter {
        _.hidden_fields = val;
        return _;
    }

    pub fn getHiddenFields(): usize {
        return _.hidden_fields;
    }

    pub fn withHiddenArgs(*_, val: usize): *FedInaccessibleFilter {
        _.hidden_args = val;
        return _;
    }

    pub fn getHiddenArgs(): usize {
        return _.hidden_args;
    }

    pub fn withHiddenEnumVals(*_, val: usize): *FedInaccessibleFilter {
        _.hidden_enum_vals = val;
        return _;
    }

    pub fn getHiddenEnumVals(): usize {
        return _.hidden_enum_vals;
    }

    pub fn reset(*_) {
        _.hidden_types = 0;
        _.hidden_fields = 0;
        _.hidden_args = 0;
        _.hidden_enum_vals = 0;
    }

    pub fn eql(other: FedInaccessibleFilter): bool {
        if (_.hidden_types != other.hidden_types) { return false; }
        if (_.hidden_fields != other.hidden_fields) { return false; }
        if (_.hidden_args != other.hidden_args) { return false; }
        if (_.hidden_enum_vals != other.hidden_enum_vals) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"hidden_types\":")?;
        pushGqlU64(&out, _.hidden_types as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"hidden_fields\":")?;
        pushGqlU64(&out, _.hidden_fields as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"hidden_args\":")?;
        pushGqlU64(&out, _.hidden_args as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"hidden_enum_vals\":")?;
        pushGqlU64(&out, _.hidden_enum_vals as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

