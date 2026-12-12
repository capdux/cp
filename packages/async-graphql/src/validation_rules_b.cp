// GraphQL Spec Validation Rules Part B (Rules 15-28)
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

pub struct DefaultValuesTypeRule {
    pub checked_vars: usize = 0;
    pub mismatches: usize = 0;
    pub var_name: string = "";
    pub expected_type: string = "";

    pub static fn init(): DefaultValuesTypeRule { return DefaultValuesTypeRule{}; }

    pub fn withCheckedVars(*_, val: usize): *DefaultValuesTypeRule {
        _.checked_vars = val;
        return _;
    }

    pub fn getCheckedVars(): usize {
        return _.checked_vars;
    }

    pub fn withMismatches(*_, val: usize): *DefaultValuesTypeRule {
        _.mismatches = val;
        return _;
    }

    pub fn getMismatches(): usize {
        return _.mismatches;
    }

    pub fn withVarName(*_, val: string): *DefaultValuesTypeRule {
        _.var_name = val;
        return _;
    }

    pub fn getVarName(): string {
        return _.var_name;
    }

    pub fn withExpectedType(*_, val: string): *DefaultValuesTypeRule {
        _.expected_type = val;
        return _;
    }

    pub fn getExpectedType(): string {
        return _.expected_type;
    }

    pub fn reset(*_) {
        _.checked_vars = 0;
        _.mismatches = 0;
        _.var_name = "";
        _.expected_type = "";
    }

    pub fn eql(other: DefaultValuesTypeRule): bool {
        if (_.checked_vars != other.checked_vars) { return false; }
        if (_.mismatches != other.mismatches) { return false; }
        if (!std.mem.eql(u8, _.var_name, other.var_name)) { return false; }
        if (!std.mem.eql(u8, _.expected_type, other.expected_type)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_vars\":")?;
        pushGqlU64(alloc, &out, _.checked_vars as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"mismatches\":")?;
        pushGqlU64(alloc, &out, _.mismatches as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"var_name\":")?;
        appendEscapedJsonString(alloc, &out, _.var_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_type\":")?;
        appendEscapedJsonString(alloc, &out, _.expected_type)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FragmentsOnCompositeRule {
    pub checked_frags: usize = 0;
    pub invalid_targets: usize = 0;
    pub type_name: string = "";
    pub frag_name: string = "";

    pub static fn init(): FragmentsOnCompositeRule { return FragmentsOnCompositeRule{}; }

    pub fn withCheckedFrags(*_, val: usize): *FragmentsOnCompositeRule {
        _.checked_frags = val;
        return _;
    }

    pub fn getCheckedFrags(): usize {
        return _.checked_frags;
    }

    pub fn withInvalidTargets(*_, val: usize): *FragmentsOnCompositeRule {
        _.invalid_targets = val;
        return _;
    }

    pub fn getInvalidTargets(): usize {
        return _.invalid_targets;
    }

    pub fn withTypeName(*_, val: string): *FragmentsOnCompositeRule {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFragName(*_, val: string): *FragmentsOnCompositeRule {
        _.frag_name = val;
        return _;
    }

    pub fn getFragName(): string {
        return _.frag_name;
    }

    pub fn reset(*_) {
        _.checked_frags = 0;
        _.invalid_targets = 0;
        _.type_name = "";
        _.frag_name = "";
    }

    pub fn eql(other: FragmentsOnCompositeRule): bool {
        if (_.checked_frags != other.checked_frags) { return false; }
        if (_.invalid_targets != other.invalid_targets) { return false; }
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.frag_name, other.frag_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_frags\":")?;
        pushGqlU64(alloc, &out, _.checked_frags as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"invalid_targets\":")?;
        pushGqlU64(alloc, &out, _.invalid_targets as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"frag_name\":")?;
        appendEscapedJsonString(alloc, &out, _.frag_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KnownArgNamesRule {
    pub checked_args: usize = 0;
    pub unknown_args: usize = 0;
    pub arg_name: string = "";
    pub parent_field: string = "";

    pub static fn init(): KnownArgNamesRule { return KnownArgNamesRule{}; }

    pub fn withCheckedArgs(*_, val: usize): *KnownArgNamesRule {
        _.checked_args = val;
        return _;
    }

    pub fn getCheckedArgs(): usize {
        return _.checked_args;
    }

    pub fn withUnknownArgs(*_, val: usize): *KnownArgNamesRule {
        _.unknown_args = val;
        return _;
    }

    pub fn getUnknownArgs(): usize {
        return _.unknown_args;
    }

    pub fn withArgName(*_, val: string): *KnownArgNamesRule {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn withParentField(*_, val: string): *KnownArgNamesRule {
        _.parent_field = val;
        return _;
    }

    pub fn getParentField(): string {
        return _.parent_field;
    }

    pub fn reset(*_) {
        _.checked_args = 0;
        _.unknown_args = 0;
        _.arg_name = "";
        _.parent_field = "";
    }

    pub fn eql(other: KnownArgNamesRule): bool {
        if (_.checked_args != other.checked_args) { return false; }
        if (_.unknown_args != other.unknown_args) { return false; }
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        if (!std.mem.eql(u8, _.parent_field, other.parent_field)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_args\":")?;
        pushGqlU64(alloc, &out, _.checked_args as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unknown_args\":")?;
        pushGqlU64(alloc, &out, _.unknown_args as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_name\":")?;
        appendEscapedJsonString(alloc, &out, _.arg_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parent_field\":")?;
        appendEscapedJsonString(alloc, &out, _.parent_field)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KnownDirectivesRule {
    pub checked_dirs: usize = 0;
    pub unknown_dirs: usize = 0;
    pub invalid_locations: usize = 0;
    pub directive_name: string = "";

    pub static fn init(): KnownDirectivesRule { return KnownDirectivesRule{}; }

    pub fn withCheckedDirs(*_, val: usize): *KnownDirectivesRule {
        _.checked_dirs = val;
        return _;
    }

    pub fn getCheckedDirs(): usize {
        return _.checked_dirs;
    }

    pub fn withUnknownDirs(*_, val: usize): *KnownDirectivesRule {
        _.unknown_dirs = val;
        return _;
    }

    pub fn getUnknownDirs(): usize {
        return _.unknown_dirs;
    }

    pub fn withInvalidLocations(*_, val: usize): *KnownDirectivesRule {
        _.invalid_locations = val;
        return _;
    }

    pub fn getInvalidLocations(): usize {
        return _.invalid_locations;
    }

    pub fn withDirectiveName(*_, val: string): *KnownDirectivesRule {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn reset(*_) {
        _.checked_dirs = 0;
        _.unknown_dirs = 0;
        _.invalid_locations = 0;
        _.directive_name = "";
    }

    pub fn eql(other: KnownDirectivesRule): bool {
        if (_.checked_dirs != other.checked_dirs) { return false; }
        if (_.unknown_dirs != other.unknown_dirs) { return false; }
        if (_.invalid_locations != other.invalid_locations) { return false; }
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_dirs\":")?;
        pushGqlU64(alloc, &out, _.checked_dirs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unknown_dirs\":")?;
        pushGqlU64(alloc, &out, _.unknown_dirs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"invalid_locations\":")?;
        pushGqlU64(alloc, &out, _.invalid_locations as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directive_name\":")?;
        appendEscapedJsonString(alloc, &out, _.directive_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct NoUndefinedVarsRule {
    pub checked_usages: usize = 0;
    pub undefined_count: usize = 0;
    pub var_name: string = "";
    pub op_name: string = "";

    pub static fn init(): NoUndefinedVarsRule { return NoUndefinedVarsRule{}; }

    pub fn withCheckedUsages(*_, val: usize): *NoUndefinedVarsRule {
        _.checked_usages = val;
        return _;
    }

    pub fn getCheckedUsages(): usize {
        return _.checked_usages;
    }

    pub fn withUndefinedCount(*_, val: usize): *NoUndefinedVarsRule {
        _.undefined_count = val;
        return _;
    }

    pub fn getUndefinedCount(): usize {
        return _.undefined_count;
    }

    pub fn withVarName(*_, val: string): *NoUndefinedVarsRule {
        _.var_name = val;
        return _;
    }

    pub fn getVarName(): string {
        return _.var_name;
    }

    pub fn withOpName(*_, val: string): *NoUndefinedVarsRule {
        _.op_name = val;
        return _;
    }

    pub fn getOpName(): string {
        return _.op_name;
    }

    pub fn reset(*_) {
        _.checked_usages = 0;
        _.undefined_count = 0;
        _.var_name = "";
        _.op_name = "";
    }

    pub fn eql(other: NoUndefinedVarsRule): bool {
        if (_.checked_usages != other.checked_usages) { return false; }
        if (_.undefined_count != other.undefined_count) { return false; }
        if (!std.mem.eql(u8, _.var_name, other.var_name)) { return false; }
        if (!std.mem.eql(u8, _.op_name, other.op_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_usages\":")?;
        pushGqlU64(alloc, &out, _.checked_usages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"undefined_count\":")?;
        pushGqlU64(alloc, &out, _.undefined_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"var_name\":")?;
        appendEscapedJsonString(alloc, &out, _.var_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"op_name\":")?;
        appendEscapedJsonString(alloc, &out, _.op_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct NoUnusedVarsRule {
    pub defined_vars: usize = 0;
    pub used_vars: usize = 0;
    pub unused_var: string = "";
    pub op_name: string = "";

    pub static fn init(): NoUnusedVarsRule { return NoUnusedVarsRule{}; }

    pub fn withDefinedVars(*_, val: usize): *NoUnusedVarsRule {
        _.defined_vars = val;
        return _;
    }

    pub fn getDefinedVars(): usize {
        return _.defined_vars;
    }

    pub fn withUsedVars(*_, val: usize): *NoUnusedVarsRule {
        _.used_vars = val;
        return _;
    }

    pub fn getUsedVars(): usize {
        return _.used_vars;
    }

    pub fn withUnusedVar(*_, val: string): *NoUnusedVarsRule {
        _.unused_var = val;
        return _;
    }

    pub fn getUnusedVar(): string {
        return _.unused_var;
    }

    pub fn withOpName(*_, val: string): *NoUnusedVarsRule {
        _.op_name = val;
        return _;
    }

    pub fn getOpName(): string {
        return _.op_name;
    }

    pub fn reset(*_) {
        _.defined_vars = 0;
        _.used_vars = 0;
        _.unused_var = "";
        _.op_name = "";
    }

    pub fn eql(other: NoUnusedVarsRule): bool {
        if (_.defined_vars != other.defined_vars) { return false; }
        if (_.used_vars != other.used_vars) { return false; }
        if (!std.mem.eql(u8, _.unused_var, other.unused_var)) { return false; }
        if (!std.mem.eql(u8, _.op_name, other.op_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"defined_vars\":")?;
        pushGqlU64(alloc, &out, _.defined_vars as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"used_vars\":")?;
        pushGqlU64(alloc, &out, _.used_vars as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unused_var\":")?;
        appendEscapedJsonString(alloc, &out, _.unused_var)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"op_name\":")?;
        appendEscapedJsonString(alloc, &out, _.op_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PossibleFragSpreadsRule {
    pub checked_spreads: usize = 0;
    pub impossible_spreads: usize = 0;
    pub parent_type: string = "";
    pub frag_type: string = "";

    pub static fn init(): PossibleFragSpreadsRule { return PossibleFragSpreadsRule{}; }

    pub fn withCheckedSpreads(*_, val: usize): *PossibleFragSpreadsRule {
        _.checked_spreads = val;
        return _;
    }

    pub fn getCheckedSpreads(): usize {
        return _.checked_spreads;
    }

    pub fn withImpossibleSpreads(*_, val: usize): *PossibleFragSpreadsRule {
        _.impossible_spreads = val;
        return _;
    }

    pub fn getImpossibleSpreads(): usize {
        return _.impossible_spreads;
    }

    pub fn withParentType(*_, val: string): *PossibleFragSpreadsRule {
        _.parent_type = val;
        return _;
    }

    pub fn getParentType(): string {
        return _.parent_type;
    }

    pub fn withFragType(*_, val: string): *PossibleFragSpreadsRule {
        _.frag_type = val;
        return _;
    }

    pub fn getFragType(): string {
        return _.frag_type;
    }

    pub fn reset(*_) {
        _.checked_spreads = 0;
        _.impossible_spreads = 0;
        _.parent_type = "";
        _.frag_type = "";
    }

    pub fn eql(other: PossibleFragSpreadsRule): bool {
        if (_.checked_spreads != other.checked_spreads) { return false; }
        if (_.impossible_spreads != other.impossible_spreads) { return false; }
        if (!std.mem.eql(u8, _.parent_type, other.parent_type)) { return false; }
        if (!std.mem.eql(u8, _.frag_type, other.frag_type)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_spreads\":")?;
        pushGqlU64(alloc, &out, _.checked_spreads as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"impossible_spreads\":")?;
        pushGqlU64(alloc, &out, _.impossible_spreads as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parent_type\":")?;
        appendEscapedJsonString(alloc, &out, _.parent_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"frag_type\":")?;
        appendEscapedJsonString(alloc, &out, _.frag_type)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ProvidedNonNullArgsRule {
    pub checked_fields: usize = 0;
    pub missing_required: usize = 0;
    pub field_name: string = "";
    pub arg_name: string = "";

    pub static fn init(): ProvidedNonNullArgsRule { return ProvidedNonNullArgsRule{}; }

    pub fn withCheckedFields(*_, val: usize): *ProvidedNonNullArgsRule {
        _.checked_fields = val;
        return _;
    }

    pub fn getCheckedFields(): usize {
        return _.checked_fields;
    }

    pub fn withMissingRequired(*_, val: usize): *ProvidedNonNullArgsRule {
        _.missing_required = val;
        return _;
    }

    pub fn getMissingRequired(): usize {
        return _.missing_required;
    }

    pub fn withFieldName(*_, val: string): *ProvidedNonNullArgsRule {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withArgName(*_, val: string): *ProvidedNonNullArgsRule {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn reset(*_) {
        _.checked_fields = 0;
        _.missing_required = 0;
        _.field_name = "";
        _.arg_name = "";
    }

    pub fn eql(other: ProvidedNonNullArgsRule): bool {
        if (_.checked_fields != other.checked_fields) { return false; }
        if (_.missing_required != other.missing_required) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_fields\":")?;
        pushGqlU64(alloc, &out, _.checked_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"missing_required\":")?;
        pushGqlU64(alloc, &out, _.missing_required as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_name\":")?;
        appendEscapedJsonString(alloc, &out, _.arg_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SingleFieldSubRule {
    pub subscription_fields: usize = 0;
    pub violations: usize = 0;
    pub op_name: string = "";
    pub valid: bool = true;

    pub static fn init(): SingleFieldSubRule { return SingleFieldSubRule{}; }

    pub fn withSubscriptionFields(*_, val: usize): *SingleFieldSubRule {
        _.subscription_fields = val;
        return _;
    }

    pub fn getSubscriptionFields(): usize {
        return _.subscription_fields;
    }

    pub fn withViolations(*_, val: usize): *SingleFieldSubRule {
        _.violations = val;
        return _;
    }

    pub fn getViolations(): usize {
        return _.violations;
    }

    pub fn withOpName(*_, val: string): *SingleFieldSubRule {
        _.op_name = val;
        return _;
    }

    pub fn getOpName(): string {
        return _.op_name;
    }

    pub fn withValid(*_, val: bool): *SingleFieldSubRule {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.subscription_fields = 0;
        _.violations = 0;
        _.op_name = "";
        _.valid = true;
    }

    pub fn eql(other: SingleFieldSubRule): bool {
        if (_.subscription_fields != other.subscription_fields) { return false; }
        if (_.violations != other.violations) { return false; }
        if (!std.mem.eql(u8, _.op_name, other.op_name)) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"subscription_fields\":")?;
        pushGqlU64(alloc, &out, _.subscription_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"violations\":")?;
        pushGqlU64(alloc, &out, _.violations as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"op_name\":")?;
        appendEscapedJsonString(alloc, &out, _.op_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UniqueInputFieldsRule {
    pub checked_objs: usize = 0;
    pub duplicates: usize = 0;
    pub field_name: string = "";
    pub line: usize = 1;

    pub static fn init(): UniqueInputFieldsRule { return UniqueInputFieldsRule{}; }

    pub fn withCheckedObjs(*_, val: usize): *UniqueInputFieldsRule {
        _.checked_objs = val;
        return _;
    }

    pub fn getCheckedObjs(): usize {
        return _.checked_objs;
    }

    pub fn withDuplicates(*_, val: usize): *UniqueInputFieldsRule {
        _.duplicates = val;
        return _;
    }

    pub fn getDuplicates(): usize {
        return _.duplicates;
    }

    pub fn withFieldName(*_, val: string): *UniqueInputFieldsRule {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withLine(*_, val: usize): *UniqueInputFieldsRule {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn reset(*_) {
        _.checked_objs = 0;
        _.duplicates = 0;
        _.field_name = "";
        _.line = 1;
    }

    pub fn eql(other: UniqueInputFieldsRule): bool {
        if (_.checked_objs != other.checked_objs) { return false; }
        if (_.duplicates != other.duplicates) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.line != other.line) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_objs\":")?;
        pushGqlU64(alloc, &out, _.checked_objs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicates\":")?;
        pushGqlU64(alloc, &out, _.duplicates as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct VarsAreInputTypesRule {
    pub checked_vars: usize = 0;
    pub non_input_count: usize = 0;
    pub var_name: string = "";
    pub type_name: string = "";

    pub static fn init(): VarsAreInputTypesRule { return VarsAreInputTypesRule{}; }

    pub fn withCheckedVars(*_, val: usize): *VarsAreInputTypesRule {
        _.checked_vars = val;
        return _;
    }

    pub fn getCheckedVars(): usize {
        return _.checked_vars;
    }

    pub fn withNonInputCount(*_, val: usize): *VarsAreInputTypesRule {
        _.non_input_count = val;
        return _;
    }

    pub fn getNonInputCount(): usize {
        return _.non_input_count;
    }

    pub fn withVarName(*_, val: string): *VarsAreInputTypesRule {
        _.var_name = val;
        return _;
    }

    pub fn getVarName(): string {
        return _.var_name;
    }

    pub fn withTypeName(*_, val: string): *VarsAreInputTypesRule {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn reset(*_) {
        _.checked_vars = 0;
        _.non_input_count = 0;
        _.var_name = "";
        _.type_name = "";
    }

    pub fn eql(other: VarsAreInputTypesRule): bool {
        if (_.checked_vars != other.checked_vars) { return false; }
        if (_.non_input_count != other.non_input_count) { return false; }
        if (!std.mem.eql(u8, _.var_name, other.var_name)) { return false; }
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_vars\":")?;
        pushGqlU64(alloc, &out, _.checked_vars as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"non_input_count\":")?;
        pushGqlU64(alloc, &out, _.non_input_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"var_name\":")?;
        appendEscapedJsonString(alloc, &out, _.var_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct VarsInAllowedPosRule {
    pub checked_usages: usize = 0;
    pub disallowed_count: usize = 0;
    pub var_name: string = "";
    pub expected_type: string = "";

    pub static fn init(): VarsInAllowedPosRule { return VarsInAllowedPosRule{}; }

    pub fn withCheckedUsages(*_, val: usize): *VarsInAllowedPosRule {
        _.checked_usages = val;
        return _;
    }

    pub fn getCheckedUsages(): usize {
        return _.checked_usages;
    }

    pub fn withDisallowedCount(*_, val: usize): *VarsInAllowedPosRule {
        _.disallowed_count = val;
        return _;
    }

    pub fn getDisallowedCount(): usize {
        return _.disallowed_count;
    }

    pub fn withVarName(*_, val: string): *VarsInAllowedPosRule {
        _.var_name = val;
        return _;
    }

    pub fn getVarName(): string {
        return _.var_name;
    }

    pub fn withExpectedType(*_, val: string): *VarsInAllowedPosRule {
        _.expected_type = val;
        return _;
    }

    pub fn getExpectedType(): string {
        return _.expected_type;
    }

    pub fn reset(*_) {
        _.checked_usages = 0;
        _.disallowed_count = 0;
        _.var_name = "";
        _.expected_type = "";
    }

    pub fn eql(other: VarsInAllowedPosRule): bool {
        if (_.checked_usages != other.checked_usages) { return false; }
        if (_.disallowed_count != other.disallowed_count) { return false; }
        if (!std.mem.eql(u8, _.var_name, other.var_name)) { return false; }
        if (!std.mem.eql(u8, _.expected_type, other.expected_type)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_usages\":")?;
        pushGqlU64(alloc, &out, _.checked_usages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"disallowed_count\":")?;
        pushGqlU64(alloc, &out, _.disallowed_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"var_name\":")?;
        appendEscapedJsonString(alloc, &out, _.var_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_type\":")?;
        appendEscapedJsonString(alloc, &out, _.expected_type)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OneOfInputObjectRule {
    pub checked_inputs: usize = 0;
    pub violations: usize = 0;
    pub type_name: string = "";
    pub provided_count: usize = 1;

    pub static fn init(): OneOfInputObjectRule { return OneOfInputObjectRule{}; }

    pub fn withCheckedInputs(*_, val: usize): *OneOfInputObjectRule {
        _.checked_inputs = val;
        return _;
    }

    pub fn getCheckedInputs(): usize {
        return _.checked_inputs;
    }

    pub fn withViolations(*_, val: usize): *OneOfInputObjectRule {
        _.violations = val;
        return _;
    }

    pub fn getViolations(): usize {
        return _.violations;
    }

    pub fn withTypeName(*_, val: string): *OneOfInputObjectRule {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withProvidedCount(*_, val: usize): *OneOfInputObjectRule {
        _.provided_count = val;
        return _;
    }

    pub fn getProvidedCount(): usize {
        return _.provided_count;
    }

    pub fn reset(*_) {
        _.checked_inputs = 0;
        _.violations = 0;
        _.type_name = "";
        _.provided_count = 1;
    }

    pub fn eql(other: OneOfInputObjectRule): bool {
        if (_.checked_inputs != other.checked_inputs) { return false; }
        if (_.violations != other.violations) { return false; }
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.provided_count != other.provided_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_inputs\":")?;
        pushGqlU64(alloc, &out, _.checked_inputs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"violations\":")?;
        pushGqlU64(alloc, &out, _.violations as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"provided_count\":")?;
        pushGqlU64(alloc, &out, _.provided_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UploadFilePosRule {
    pub checked_uploads: usize = 0;
    pub violations: usize = 0;
    pub arg_name: string = "";
    pub valid: bool = true;

    pub static fn init(): UploadFilePosRule { return UploadFilePosRule{}; }

    pub fn withCheckedUploads(*_, val: usize): *UploadFilePosRule {
        _.checked_uploads = val;
        return _;
    }

    pub fn getCheckedUploads(): usize {
        return _.checked_uploads;
    }

    pub fn withViolations(*_, val: usize): *UploadFilePosRule {
        _.violations = val;
        return _;
    }

    pub fn getViolations(): usize {
        return _.violations;
    }

    pub fn withArgName(*_, val: string): *UploadFilePosRule {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn withValid(*_, val: bool): *UploadFilePosRule {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.checked_uploads = 0;
        _.violations = 0;
        _.arg_name = "";
        _.valid = true;
    }

    pub fn eql(other: UploadFilePosRule): bool {
        if (_.checked_uploads != other.checked_uploads) { return false; }
        if (_.violations != other.violations) { return false; }
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_uploads\":")?;
        pushGqlU64(alloc, &out, _.checked_uploads as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"violations\":")?;
        pushGqlU64(alloc, &out, _.violations as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_name\":")?;
        appendEscapedJsonString(alloc, &out, _.arg_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

