// GraphQL Spec Validation Rules Part A (Rules 1-14)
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

pub struct LoneAnonymousOpRule {
    pub op_count: usize = 0;
    pub has_anonymous: bool = false;
    pub violations: usize = 0;
    pub line: usize = 1;
    pub column: usize = 1;

    pub static fn init(): LoneAnonymousOpRule { return LoneAnonymousOpRule{}; }

    pub fn withOpCount(*_, val: usize): *LoneAnonymousOpRule {
        _.op_count = val;
        return _;
    }

    pub fn getOpCount(): usize {
        return _.op_count;
    }

    pub fn withHasAnonymous(*_, val: bool): *LoneAnonymousOpRule {
        _.has_anonymous = val;
        return _;
    }

    pub fn getHasAnonymous(): bool {
        return _.has_anonymous;
    }

    pub fn withViolations(*_, val: usize): *LoneAnonymousOpRule {
        _.violations = val;
        return _;
    }

    pub fn getViolations(): usize {
        return _.violations;
    }

    pub fn withLine(*_, val: usize): *LoneAnonymousOpRule {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn withColumn(*_, val: usize): *LoneAnonymousOpRule {
        _.column = val;
        return _;
    }

    pub fn getColumn(): usize {
        return _.column;
    }

    pub fn reset(*_) {
        _.op_count = 0;
        _.has_anonymous = false;
        _.violations = 0;
        _.line = 1;
        _.column = 1;
    }

    pub fn eql(other: LoneAnonymousOpRule): bool {
        if (_.op_count != other.op_count) { return false; }
        if (_.has_anonymous != other.has_anonymous) { return false; }
        if (_.violations != other.violations) { return false; }
        if (_.line != other.line) { return false; }
        if (_.column != other.column) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"op_count\":")?;
        pushGqlU64(alloc, &out, _.op_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_anonymous\":")?;
        out.appendSlice(alloc, if (_.has_anonymous) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"violations\":")?;
        pushGqlU64(alloc, &out, _.violations as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"column\":")?;
        pushGqlU64(alloc, &out, _.column as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UniqueOpNamesRule {
    pub checked_ops: usize = 0;
    pub duplicates: usize = 0;
    pub duplicate_name: string = "";
    pub line: usize = 1;
    pub column: usize = 1;

    pub static fn init(): UniqueOpNamesRule { return UniqueOpNamesRule{}; }

    pub fn withCheckedOps(*_, val: usize): *UniqueOpNamesRule {
        _.checked_ops = val;
        return _;
    }

    pub fn getCheckedOps(): usize {
        return _.checked_ops;
    }

    pub fn withDuplicates(*_, val: usize): *UniqueOpNamesRule {
        _.duplicates = val;
        return _;
    }

    pub fn getDuplicates(): usize {
        return _.duplicates;
    }

    pub fn withDuplicateName(*_, val: string): *UniqueOpNamesRule {
        _.duplicate_name = val;
        return _;
    }

    pub fn getDuplicateName(): string {
        return _.duplicate_name;
    }

    pub fn withLine(*_, val: usize): *UniqueOpNamesRule {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn withColumn(*_, val: usize): *UniqueOpNamesRule {
        _.column = val;
        return _;
    }

    pub fn getColumn(): usize {
        return _.column;
    }

    pub fn reset(*_) {
        _.checked_ops = 0;
        _.duplicates = 0;
        _.duplicate_name = "";
        _.line = 1;
        _.column = 1;
    }

    pub fn eql(other: UniqueOpNamesRule): bool {
        if (_.checked_ops != other.checked_ops) { return false; }
        if (_.duplicates != other.duplicates) { return false; }
        if (!std.mem.eql(u8, _.duplicate_name, other.duplicate_name)) { return false; }
        if (_.line != other.line) { return false; }
        if (_.column != other.column) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_ops\":")?;
        pushGqlU64(alloc, &out, _.checked_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicates\":")?;
        pushGqlU64(alloc, &out, _.duplicates as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicate_name\":")?;
        appendEscapedJsonString(alloc, &out, _.duplicate_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"column\":")?;
        pushGqlU64(alloc, &out, _.column as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UniqueFragmentNamesRule {
    pub checked_frags: usize = 0;
    pub duplicates: usize = 0;
    pub duplicate_name: string = "";
    pub line: usize = 1;
    pub column: usize = 1;

    pub static fn init(): UniqueFragmentNamesRule { return UniqueFragmentNamesRule{}; }

    pub fn withCheckedFrags(*_, val: usize): *UniqueFragmentNamesRule {
        _.checked_frags = val;
        return _;
    }

    pub fn getCheckedFrags(): usize {
        return _.checked_frags;
    }

    pub fn withDuplicates(*_, val: usize): *UniqueFragmentNamesRule {
        _.duplicates = val;
        return _;
    }

    pub fn getDuplicates(): usize {
        return _.duplicates;
    }

    pub fn withDuplicateName(*_, val: string): *UniqueFragmentNamesRule {
        _.duplicate_name = val;
        return _;
    }

    pub fn getDuplicateName(): string {
        return _.duplicate_name;
    }

    pub fn withLine(*_, val: usize): *UniqueFragmentNamesRule {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn withColumn(*_, val: usize): *UniqueFragmentNamesRule {
        _.column = val;
        return _;
    }

    pub fn getColumn(): usize {
        return _.column;
    }

    pub fn reset(*_) {
        _.checked_frags = 0;
        _.duplicates = 0;
        _.duplicate_name = "";
        _.line = 1;
        _.column = 1;
    }

    pub fn eql(other: UniqueFragmentNamesRule): bool {
        if (_.checked_frags != other.checked_frags) { return false; }
        if (_.duplicates != other.duplicates) { return false; }
        if (!std.mem.eql(u8, _.duplicate_name, other.duplicate_name)) { return false; }
        if (_.line != other.line) { return false; }
        if (_.column != other.column) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_frags\":")?;
        pushGqlU64(alloc, &out, _.checked_frags as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicates\":")?;
        pushGqlU64(alloc, &out, _.duplicates as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicate_name\":")?;
        appendEscapedJsonString(alloc, &out, _.duplicate_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"column\":")?;
        pushGqlU64(alloc, &out, _.column as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct NoUnusedFragmentsRule {
    pub defined_count: usize = 0;
    pub used_count: usize = 0;
    pub unused_name: string = "";
    pub violations: usize = 0;

    pub static fn init(): NoUnusedFragmentsRule { return NoUnusedFragmentsRule{}; }

    pub fn withDefinedCount(*_, val: usize): *NoUnusedFragmentsRule {
        _.defined_count = val;
        return _;
    }

    pub fn getDefinedCount(): usize {
        return _.defined_count;
    }

    pub fn withUsedCount(*_, val: usize): *NoUnusedFragmentsRule {
        _.used_count = val;
        return _;
    }

    pub fn getUsedCount(): usize {
        return _.used_count;
    }

    pub fn withUnusedName(*_, val: string): *NoUnusedFragmentsRule {
        _.unused_name = val;
        return _;
    }

    pub fn getUnusedName(): string {
        return _.unused_name;
    }

    pub fn withViolations(*_, val: usize): *NoUnusedFragmentsRule {
        _.violations = val;
        return _;
    }

    pub fn getViolations(): usize {
        return _.violations;
    }

    pub fn reset(*_) {
        _.defined_count = 0;
        _.used_count = 0;
        _.unused_name = "";
        _.violations = 0;
    }

    pub fn eql(other: NoUnusedFragmentsRule): bool {
        if (_.defined_count != other.defined_count) { return false; }
        if (_.used_count != other.used_count) { return false; }
        if (!std.mem.eql(u8, _.unused_name, other.unused_name)) { return false; }
        if (_.violations != other.violations) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"defined_count\":")?;
        pushGqlU64(alloc, &out, _.defined_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"used_count\":")?;
        pushGqlU64(alloc, &out, _.used_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unused_name\":")?;
        appendEscapedJsonString(alloc, &out, _.unused_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"violations\":")?;
        pushGqlU64(alloc, &out, _.violations as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KnownFragmentNamesRule {
    pub spread_count: usize = 0;
    pub unknown_count: usize = 0;
    pub missing_name: string = "";
    pub line: usize = 1;

    pub static fn init(): KnownFragmentNamesRule { return KnownFragmentNamesRule{}; }

    pub fn withSpreadCount(*_, val: usize): *KnownFragmentNamesRule {
        _.spread_count = val;
        return _;
    }

    pub fn getSpreadCount(): usize {
        return _.spread_count;
    }

    pub fn withUnknownCount(*_, val: usize): *KnownFragmentNamesRule {
        _.unknown_count = val;
        return _;
    }

    pub fn getUnknownCount(): usize {
        return _.unknown_count;
    }

    pub fn withMissingName(*_, val: string): *KnownFragmentNamesRule {
        _.missing_name = val;
        return _;
    }

    pub fn getMissingName(): string {
        return _.missing_name;
    }

    pub fn withLine(*_, val: usize): *KnownFragmentNamesRule {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn reset(*_) {
        _.spread_count = 0;
        _.unknown_count = 0;
        _.missing_name = "";
        _.line = 1;
    }

    pub fn eql(other: KnownFragmentNamesRule): bool {
        if (_.spread_count != other.spread_count) { return false; }
        if (_.unknown_count != other.unknown_count) { return false; }
        if (!std.mem.eql(u8, _.missing_name, other.missing_name)) { return false; }
        if (_.line != other.line) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"spread_count\":")?;
        pushGqlU64(alloc, &out, _.spread_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unknown_count\":")?;
        pushGqlU64(alloc, &out, _.unknown_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"missing_name\":")?;
        appendEscapedJsonString(alloc, &out, _.missing_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct NoFragmentCyclesRule {
    pub visited_count: usize = 0;
    pub cycle_detected: bool = false;
    pub cycle_entry: string = "";
    pub depth: usize = 0;

    pub static fn init(): NoFragmentCyclesRule { return NoFragmentCyclesRule{}; }

    pub fn withVisitedCount(*_, val: usize): *NoFragmentCyclesRule {
        _.visited_count = val;
        return _;
    }

    pub fn getVisitedCount(): usize {
        return _.visited_count;
    }

    pub fn withCycleDetected(*_, val: bool): *NoFragmentCyclesRule {
        _.cycle_detected = val;
        return _;
    }

    pub fn getCycleDetected(): bool {
        return _.cycle_detected;
    }

    pub fn withCycleEntry(*_, val: string): *NoFragmentCyclesRule {
        _.cycle_entry = val;
        return _;
    }

    pub fn getCycleEntry(): string {
        return _.cycle_entry;
    }

    pub fn withDepth(*_, val: usize): *NoFragmentCyclesRule {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn reset(*_) {
        _.visited_count = 0;
        _.cycle_detected = false;
        _.cycle_entry = "";
        _.depth = 0;
    }

    pub fn eql(other: NoFragmentCyclesRule): bool {
        if (_.visited_count != other.visited_count) { return false; }
        if (_.cycle_detected != other.cycle_detected) { return false; }
        if (!std.mem.eql(u8, _.cycle_entry, other.cycle_entry)) { return false; }
        if (_.depth != other.depth) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"visited_count\":")?;
        pushGqlU64(alloc, &out, _.visited_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cycle_detected\":")?;
        out.appendSlice(alloc, if (_.cycle_detected) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cycle_entry\":")?;
        appendEscapedJsonString(alloc, &out, _.cycle_entry)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UniqueArgNamesRule {
    pub checked_args: usize = 0;
    pub duplicates: usize = 0;
    pub field_name: string = "";
    pub arg_name: string = "";

    pub static fn init(): UniqueArgNamesRule { return UniqueArgNamesRule{}; }

    pub fn withCheckedArgs(*_, val: usize): *UniqueArgNamesRule {
        _.checked_args = val;
        return _;
    }

    pub fn getCheckedArgs(): usize {
        return _.checked_args;
    }

    pub fn withDuplicates(*_, val: usize): *UniqueArgNamesRule {
        _.duplicates = val;
        return _;
    }

    pub fn getDuplicates(): usize {
        return _.duplicates;
    }

    pub fn withFieldName(*_, val: string): *UniqueArgNamesRule {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withArgName(*_, val: string): *UniqueArgNamesRule {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn reset(*_) {
        _.checked_args = 0;
        _.duplicates = 0;
        _.field_name = "";
        _.arg_name = "";
    }

    pub fn eql(other: UniqueArgNamesRule): bool {
        if (_.checked_args != other.checked_args) { return false; }
        if (_.duplicates != other.duplicates) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_args\":")?;
        pushGqlU64(alloc, &out, _.checked_args as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicates\":")?;
        pushGqlU64(alloc, &out, _.duplicates as u64)?;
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

pub struct UniqueDirectiveNamesRule {
    pub checked_dirs: usize = 0;
    pub duplicates: usize = 0;
    pub directive_name: string = "";
    pub repeatable: bool = false;

    pub static fn init(): UniqueDirectiveNamesRule { return UniqueDirectiveNamesRule{}; }

    pub fn withCheckedDirs(*_, val: usize): *UniqueDirectiveNamesRule {
        _.checked_dirs = val;
        return _;
    }

    pub fn getCheckedDirs(): usize {
        return _.checked_dirs;
    }

    pub fn withDuplicates(*_, val: usize): *UniqueDirectiveNamesRule {
        _.duplicates = val;
        return _;
    }

    pub fn getDuplicates(): usize {
        return _.duplicates;
    }

    pub fn withDirectiveName(*_, val: string): *UniqueDirectiveNamesRule {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withRepeatable(*_, val: bool): *UniqueDirectiveNamesRule {
        _.repeatable = val;
        return _;
    }

    pub fn getRepeatable(): bool {
        return _.repeatable;
    }

    pub fn reset(*_) {
        _.checked_dirs = 0;
        _.duplicates = 0;
        _.directive_name = "";
        _.repeatable = false;
    }

    pub fn eql(other: UniqueDirectiveNamesRule): bool {
        if (_.checked_dirs != other.checked_dirs) { return false; }
        if (_.duplicates != other.duplicates) { return false; }
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (_.repeatable != other.repeatable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_dirs\":")?;
        pushGqlU64(alloc, &out, _.checked_dirs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicates\":")?;
        pushGqlU64(alloc, &out, _.duplicates as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directive_name\":")?;
        appendEscapedJsonString(alloc, &out, _.directive_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"repeatable\":")?;
        out.appendSlice(alloc, if (_.repeatable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UniqueVariableNamesRule {
    pub checked_vars: usize = 0;
    pub duplicates: usize = 0;
    pub var_name: string = "";
    pub op_name: string = "";

    pub static fn init(): UniqueVariableNamesRule { return UniqueVariableNamesRule{}; }

    pub fn withCheckedVars(*_, val: usize): *UniqueVariableNamesRule {
        _.checked_vars = val;
        return _;
    }

    pub fn getCheckedVars(): usize {
        return _.checked_vars;
    }

    pub fn withDuplicates(*_, val: usize): *UniqueVariableNamesRule {
        _.duplicates = val;
        return _;
    }

    pub fn getDuplicates(): usize {
        return _.duplicates;
    }

    pub fn withVarName(*_, val: string): *UniqueVariableNamesRule {
        _.var_name = val;
        return _;
    }

    pub fn getVarName(): string {
        return _.var_name;
    }

    pub fn withOpName(*_, val: string): *UniqueVariableNamesRule {
        _.op_name = val;
        return _;
    }

    pub fn getOpName(): string {
        return _.op_name;
    }

    pub fn reset(*_) {
        _.checked_vars = 0;
        _.duplicates = 0;
        _.var_name = "";
        _.op_name = "";
    }

    pub fn eql(other: UniqueVariableNamesRule): bool {
        if (_.checked_vars != other.checked_vars) { return false; }
        if (_.duplicates != other.duplicates) { return false; }
        if (!std.mem.eql(u8, _.var_name, other.var_name)) { return false; }
        if (!std.mem.eql(u8, _.op_name, other.op_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_vars\":")?;
        pushGqlU64(alloc, &out, _.checked_vars as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicates\":")?;
        pushGqlU64(alloc, &out, _.duplicates as u64)?;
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

pub struct FieldsOnCorrectTypeRule {
    pub checked_fields: usize = 0;
    pub unknown_fields: usize = 0;
    pub parent_type: string = "";
    pub field_name: string = "";

    pub static fn init(): FieldsOnCorrectTypeRule { return FieldsOnCorrectTypeRule{}; }

    pub fn withCheckedFields(*_, val: usize): *FieldsOnCorrectTypeRule {
        _.checked_fields = val;
        return _;
    }

    pub fn getCheckedFields(): usize {
        return _.checked_fields;
    }

    pub fn withUnknownFields(*_, val: usize): *FieldsOnCorrectTypeRule {
        _.unknown_fields = val;
        return _;
    }

    pub fn getUnknownFields(): usize {
        return _.unknown_fields;
    }

    pub fn withParentType(*_, val: string): *FieldsOnCorrectTypeRule {
        _.parent_type = val;
        return _;
    }

    pub fn getParentType(): string {
        return _.parent_type;
    }

    pub fn withFieldName(*_, val: string): *FieldsOnCorrectTypeRule {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn reset(*_) {
        _.checked_fields = 0;
        _.unknown_fields = 0;
        _.parent_type = "";
        _.field_name = "";
    }

    pub fn eql(other: FieldsOnCorrectTypeRule): bool {
        if (_.checked_fields != other.checked_fields) { return false; }
        if (_.unknown_fields != other.unknown_fields) { return false; }
        if (!std.mem.eql(u8, _.parent_type, other.parent_type)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_fields\":")?;
        pushGqlU64(alloc, &out, _.checked_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unknown_fields\":")?;
        pushGqlU64(alloc, &out, _.unknown_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parent_type\":")?;
        appendEscapedJsonString(alloc, &out, _.parent_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ScalarLeafsRule {
    pub checked_leaves: usize = 0;
    pub missing_subsel: usize = 0;
    pub forbidden_subsel: usize = 0;
    pub type_name: string = "";

    pub static fn init(): ScalarLeafsRule { return ScalarLeafsRule{}; }

    pub fn withCheckedLeaves(*_, val: usize): *ScalarLeafsRule {
        _.checked_leaves = val;
        return _;
    }

    pub fn getCheckedLeaves(): usize {
        return _.checked_leaves;
    }

    pub fn withMissingSubsel(*_, val: usize): *ScalarLeafsRule {
        _.missing_subsel = val;
        return _;
    }

    pub fn getMissingSubsel(): usize {
        return _.missing_subsel;
    }

    pub fn withForbiddenSubsel(*_, val: usize): *ScalarLeafsRule {
        _.forbidden_subsel = val;
        return _;
    }

    pub fn getForbiddenSubsel(): usize {
        return _.forbidden_subsel;
    }

    pub fn withTypeName(*_, val: string): *ScalarLeafsRule {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn reset(*_) {
        _.checked_leaves = 0;
        _.missing_subsel = 0;
        _.forbidden_subsel = 0;
        _.type_name = "";
    }

    pub fn eql(other: ScalarLeafsRule): bool {
        if (_.checked_leaves != other.checked_leaves) { return false; }
        if (_.missing_subsel != other.missing_subsel) { return false; }
        if (_.forbidden_subsel != other.forbidden_subsel) { return false; }
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_leaves\":")?;
        pushGqlU64(alloc, &out, _.checked_leaves as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"missing_subsel\":")?;
        pushGqlU64(alloc, &out, _.missing_subsel as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"forbidden_subsel\":")?;
        pushGqlU64(alloc, &out, _.forbidden_subsel as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KnownTypeNamesRule {
    pub checked_types: usize = 0;
    pub unknown_types: usize = 0;
    pub missing_type: string = "";
    pub line: usize = 1;

    pub static fn init(): KnownTypeNamesRule { return KnownTypeNamesRule{}; }

    pub fn withCheckedTypes(*_, val: usize): *KnownTypeNamesRule {
        _.checked_types = val;
        return _;
    }

    pub fn getCheckedTypes(): usize {
        return _.checked_types;
    }

    pub fn withUnknownTypes(*_, val: usize): *KnownTypeNamesRule {
        _.unknown_types = val;
        return _;
    }

    pub fn getUnknownTypes(): usize {
        return _.unknown_types;
    }

    pub fn withMissingType(*_, val: string): *KnownTypeNamesRule {
        _.missing_type = val;
        return _;
    }

    pub fn getMissingType(): string {
        return _.missing_type;
    }

    pub fn withLine(*_, val: usize): *KnownTypeNamesRule {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn reset(*_) {
        _.checked_types = 0;
        _.unknown_types = 0;
        _.missing_type = "";
        _.line = 1;
    }

    pub fn eql(other: KnownTypeNamesRule): bool {
        if (_.checked_types != other.checked_types) { return false; }
        if (_.unknown_types != other.unknown_types) { return false; }
        if (!std.mem.eql(u8, _.missing_type, other.missing_type)) { return false; }
        if (_.line != other.line) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_types\":")?;
        pushGqlU64(alloc, &out, _.checked_types as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unknown_types\":")?;
        pushGqlU64(alloc, &out, _.unknown_types as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"missing_type\":")?;
        appendEscapedJsonString(alloc, &out, _.missing_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OverlappingFieldsRule {
    pub compared_pairs: usize = 0;
    pub conflicts: usize = 0;
    pub response_key: string = "";
    pub reason: string = "";

    pub static fn init(): OverlappingFieldsRule { return OverlappingFieldsRule{}; }

    pub fn withComparedPairs(*_, val: usize): *OverlappingFieldsRule {
        _.compared_pairs = val;
        return _;
    }

    pub fn getComparedPairs(): usize {
        return _.compared_pairs;
    }

    pub fn withConflicts(*_, val: usize): *OverlappingFieldsRule {
        _.conflicts = val;
        return _;
    }

    pub fn getConflicts(): usize {
        return _.conflicts;
    }

    pub fn withResponseKey(*_, val: string): *OverlappingFieldsRule {
        _.response_key = val;
        return _;
    }

    pub fn getResponseKey(): string {
        return _.response_key;
    }

    pub fn withReason(*_, val: string): *OverlappingFieldsRule {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn reset(*_) {
        _.compared_pairs = 0;
        _.conflicts = 0;
        _.response_key = "";
        _.reason = "";
    }

    pub fn eql(other: OverlappingFieldsRule): bool {
        if (_.compared_pairs != other.compared_pairs) { return false; }
        if (_.conflicts != other.conflicts) { return false; }
        if (!std.mem.eql(u8, _.response_key, other.response_key)) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"compared_pairs\":")?;
        pushGqlU64(alloc, &out, _.compared_pairs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"conflicts\":")?;
        pushGqlU64(alloc, &out, _.conflicts as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"response_key\":")?;
        appendEscapedJsonString(alloc, &out, _.response_key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reason\":")?;
        appendEscapedJsonString(alloc, &out, _.reason)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ArgsOfCorrectTypeRule {
    pub checked_args: usize = 0;
    pub type_mismatches: usize = 0;
    pub expected_type: string = "";
    pub arg_name: string = "";

    pub static fn init(): ArgsOfCorrectTypeRule { return ArgsOfCorrectTypeRule{}; }

    pub fn withCheckedArgs(*_, val: usize): *ArgsOfCorrectTypeRule {
        _.checked_args = val;
        return _;
    }

    pub fn getCheckedArgs(): usize {
        return _.checked_args;
    }

    pub fn withTypeMismatches(*_, val: usize): *ArgsOfCorrectTypeRule {
        _.type_mismatches = val;
        return _;
    }

    pub fn getTypeMismatches(): usize {
        return _.type_mismatches;
    }

    pub fn withExpectedType(*_, val: string): *ArgsOfCorrectTypeRule {
        _.expected_type = val;
        return _;
    }

    pub fn getExpectedType(): string {
        return _.expected_type;
    }

    pub fn withArgName(*_, val: string): *ArgsOfCorrectTypeRule {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn reset(*_) {
        _.checked_args = 0;
        _.type_mismatches = 0;
        _.expected_type = "";
        _.arg_name = "";
    }

    pub fn eql(other: ArgsOfCorrectTypeRule): bool {
        if (_.checked_args != other.checked_args) { return false; }
        if (_.type_mismatches != other.type_mismatches) { return false; }
        if (!std.mem.eql(u8, _.expected_type, other.expected_type)) { return false; }
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"checked_args\":")?;
        pushGqlU64(alloc, &out, _.checked_args as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_mismatches\":")?;
        pushGqlU64(alloc, &out, _.type_mismatches as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_type\":")?;
        appendEscapedJsonString(alloc, &out, _.expected_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_name\":")?;
        appendEscapedJsonString(alloc, &out, _.arg_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

