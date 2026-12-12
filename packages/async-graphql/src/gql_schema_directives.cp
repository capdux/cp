// Built-in & Custom GraphQL Directives Registry (@skip, @include, @deprecated, @specifiedBy, @oneOf, @defer, @stream)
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

pub struct SkipDirectiveArgs {
    pub if_cond: bool = false;
    pub from_variable: bool = false;
    pub var_name: string = "";

    pub static fn init(): SkipDirectiveArgs { return SkipDirectiveArgs{}; }

    pub fn withIfCond(*_, val: bool): *SkipDirectiveArgs {
        _.if_cond = val;
        return _;
    }

    pub fn getIfCond(): bool {
        return _.if_cond;
    }

    pub fn withFromVariable(*_, val: bool): *SkipDirectiveArgs {
        _.from_variable = val;
        return _;
    }

    pub fn getFromVariable(): bool {
        return _.from_variable;
    }

    pub fn withVarName(*_, val: string): *SkipDirectiveArgs {
        _.var_name = val;
        return _;
    }

    pub fn getVarName(): string {
        return _.var_name;
    }

    pub fn reset(*_) {
        _.if_cond = false;
        _.from_variable = false;
        _.var_name = "";
    }

    pub fn eql(other: SkipDirectiveArgs): bool {
        if (_.if_cond != other.if_cond) { return false; }
        if (_.from_variable != other.from_variable) { return false; }
        if (!std.mem.eql(u8, _.var_name, other.var_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"if_cond\":")?;
        out.appendSlice(alloc, if (_.if_cond) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"from_variable\":")?;
        out.appendSlice(alloc, if (_.from_variable) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"var_name\":")?;
        appendEscapedJsonString(alloc, &out, _.var_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IncludeDirectiveArgs {
    pub if_cond: bool = true;
    pub from_variable: bool = false;
    pub var_name: string = "";

    pub static fn init(): IncludeDirectiveArgs { return IncludeDirectiveArgs{}; }

    pub fn withIfCond(*_, val: bool): *IncludeDirectiveArgs {
        _.if_cond = val;
        return _;
    }

    pub fn getIfCond(): bool {
        return _.if_cond;
    }

    pub fn withFromVariable(*_, val: bool): *IncludeDirectiveArgs {
        _.from_variable = val;
        return _;
    }

    pub fn getFromVariable(): bool {
        return _.from_variable;
    }

    pub fn withVarName(*_, val: string): *IncludeDirectiveArgs {
        _.var_name = val;
        return _;
    }

    pub fn getVarName(): string {
        return _.var_name;
    }

    pub fn reset(*_) {
        _.if_cond = true;
        _.from_variable = false;
        _.var_name = "";
    }

    pub fn eql(other: IncludeDirectiveArgs): bool {
        if (_.if_cond != other.if_cond) { return false; }
        if (_.from_variable != other.from_variable) { return false; }
        if (!std.mem.eql(u8, _.var_name, other.var_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"if_cond\":")?;
        out.appendSlice(alloc, if (_.if_cond) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"from_variable\":")?;
        out.appendSlice(alloc, if (_.from_variable) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"var_name\":")?;
        appendEscapedJsonString(alloc, &out, _.var_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DeprecatedDirectiveArgs {
    pub reason: string = "No longer supported";
    pub has_custom_reason: bool = false;

    pub static fn init(): DeprecatedDirectiveArgs { return DeprecatedDirectiveArgs{}; }

    pub fn withReason(*_, val: string): *DeprecatedDirectiveArgs {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn withHasCustomReason(*_, val: bool): *DeprecatedDirectiveArgs {
        _.has_custom_reason = val;
        return _;
    }

    pub fn getHasCustomReason(): bool {
        return _.has_custom_reason;
    }

    pub fn reset(*_) {
        _.reason = "No longer supported";
        _.has_custom_reason = false;
    }

    pub fn eql(other: DeprecatedDirectiveArgs): bool {
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        if (_.has_custom_reason != other.has_custom_reason) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"reason\":")?;
        appendEscapedJsonString(alloc, &out, _.reason)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_custom_reason\":")?;
        out.appendSlice(alloc, if (_.has_custom_reason) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SpecifiedByDirectiveArgs {
    pub url: string = "";
    pub scalar_name: string = "";

    pub static fn init(): SpecifiedByDirectiveArgs { return SpecifiedByDirectiveArgs{}; }

    pub fn withUrl(*_, val: string): *SpecifiedByDirectiveArgs {
        _.url = val;
        return _;
    }

    pub fn getUrl(): string {
        return _.url;
    }

    pub fn withScalarName(*_, val: string): *SpecifiedByDirectiveArgs {
        _.scalar_name = val;
        return _;
    }

    pub fn getScalarName(): string {
        return _.scalar_name;
    }

    pub fn reset(*_) {
        _.url = "";
        _.scalar_name = "";
    }

    pub fn eql(other: SpecifiedByDirectiveArgs): bool {
        if (!std.mem.eql(u8, _.url, other.url)) { return false; }
        if (!std.mem.eql(u8, _.scalar_name, other.scalar_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"url\":")?;
        appendEscapedJsonString(alloc, &out, _.url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"scalar_name\":")?;
        appendEscapedJsonString(alloc, &out, _.scalar_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OneOfDirectiveMeta {
    pub input_type_name: string = "";
    pub field_count: usize = 0;
    pub enforced: bool = true;

    pub static fn init(): OneOfDirectiveMeta { return OneOfDirectiveMeta{}; }

    pub fn withInputTypeName(*_, val: string): *OneOfDirectiveMeta {
        _.input_type_name = val;
        return _;
    }

    pub fn getInputTypeName(): string {
        return _.input_type_name;
    }

    pub fn withFieldCount(*_, val: usize): *OneOfDirectiveMeta {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn withEnforced(*_, val: bool): *OneOfDirectiveMeta {
        _.enforced = val;
        return _;
    }

    pub fn getEnforced(): bool {
        return _.enforced;
    }

    pub fn reset(*_) {
        _.input_type_name = "";
        _.field_count = 0;
        _.enforced = true;
    }

    pub fn eql(other: OneOfDirectiveMeta): bool {
        if (!std.mem.eql(u8, _.input_type_name, other.input_type_name)) { return false; }
        if (_.field_count != other.field_count) { return false; }
        if (_.enforced != other.enforced) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"input_type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.input_type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_count\":")?;
        pushGqlU64(alloc, &out, _.field_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enforced\":")?;
        out.appendSlice(alloc, if (_.enforced) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DeferDirectiveArgs {
    pub if_cond: bool = true;
    pub label: string = "";
    pub has_label: bool = false;

    pub static fn init(): DeferDirectiveArgs { return DeferDirectiveArgs{}; }

    pub fn withIfCond(*_, val: bool): *DeferDirectiveArgs {
        _.if_cond = val;
        return _;
    }

    pub fn getIfCond(): bool {
        return _.if_cond;
    }

    pub fn withLabel(*_, val: string): *DeferDirectiveArgs {
        _.label = val;
        return _;
    }

    pub fn getLabel(): string {
        return _.label;
    }

    pub fn withHasLabel(*_, val: bool): *DeferDirectiveArgs {
        _.has_label = val;
        return _;
    }

    pub fn getHasLabel(): bool {
        return _.has_label;
    }

    pub fn reset(*_) {
        _.if_cond = true;
        _.label = "";
        _.has_label = false;
    }

    pub fn eql(other: DeferDirectiveArgs): bool {
        if (_.if_cond != other.if_cond) { return false; }
        if (!std.mem.eql(u8, _.label, other.label)) { return false; }
        if (_.has_label != other.has_label) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"if_cond\":")?;
        out.appendSlice(alloc, if (_.if_cond) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"label\":")?;
        appendEscapedJsonString(alloc, &out, _.label)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_label\":")?;
        out.appendSlice(alloc, if (_.has_label) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamDirectiveArgs {
    pub if_cond: bool = true;
    pub label: string = "";
    pub initial_count: usize = 0;

    pub static fn init(): StreamDirectiveArgs { return StreamDirectiveArgs{}; }

    pub fn withIfCond(*_, val: bool): *StreamDirectiveArgs {
        _.if_cond = val;
        return _;
    }

    pub fn getIfCond(): bool {
        return _.if_cond;
    }

    pub fn withLabel(*_, val: string): *StreamDirectiveArgs {
        _.label = val;
        return _;
    }

    pub fn getLabel(): string {
        return _.label;
    }

    pub fn withInitialCount(*_, val: usize): *StreamDirectiveArgs {
        _.initial_count = val;
        return _;
    }

    pub fn getInitialCount(): usize {
        return _.initial_count;
    }

    pub fn reset(*_) {
        _.if_cond = true;
        _.label = "";
        _.initial_count = 0;
    }

    pub fn eql(other: StreamDirectiveArgs): bool {
        if (_.if_cond != other.if_cond) { return false; }
        if (!std.mem.eql(u8, _.label, other.label)) { return false; }
        if (_.initial_count != other.initial_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"if_cond\":")?;
        out.appendSlice(alloc, if (_.if_cond) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"label\":")?;
        appendEscapedJsonString(alloc, &out, _.label)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"initial_count\":")?;
        pushGqlU64(alloc, &out, _.initial_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CacheControlDirArgs {
    pub max_age: u64 = 0;
    pub scope_private: bool = false;
    pub inherit_max_age: bool = false;

    pub static fn init(): CacheControlDirArgs { return CacheControlDirArgs{}; }

    pub fn withMaxAge(*_, val: u64): *CacheControlDirArgs {
        _.max_age = val;
        return _;
    }

    pub fn getMaxAge(): u64 {
        return _.max_age;
    }

    pub fn withScopePrivate(*_, val: bool): *CacheControlDirArgs {
        _.scope_private = val;
        return _;
    }

    pub fn getScopePrivate(): bool {
        return _.scope_private;
    }

    pub fn withInheritMaxAge(*_, val: bool): *CacheControlDirArgs {
        _.inherit_max_age = val;
        return _;
    }

    pub fn getInheritMaxAge(): bool {
        return _.inherit_max_age;
    }

    pub fn reset(*_) {
        _.max_age = 0;
        _.scope_private = false;
        _.inherit_max_age = false;
    }

    pub fn eql(other: CacheControlDirArgs): bool {
        if (_.max_age != other.max_age) { return false; }
        if (_.scope_private != other.scope_private) { return false; }
        if (_.inherit_max_age != other.inherit_max_age) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_age\":")?;
        pushGqlU64(alloc, &out, _.max_age as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"scope_private\":")?;
        out.appendSlice(alloc, if (_.scope_private) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inherit_max_age\":")?;
        out.appendSlice(alloc, if (_.inherit_max_age) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RateLimitDirArgs {
    pub max_requests: u64 = 100;
    pub window_secs: u64 = 60;
    pub key_by_user: bool = true;

    pub static fn init(): RateLimitDirArgs { return RateLimitDirArgs{}; }

    pub fn withMaxRequests(*_, val: u64): *RateLimitDirArgs {
        _.max_requests = val;
        return _;
    }

    pub fn getMaxRequests(): u64 {
        return _.max_requests;
    }

    pub fn withWindowSecs(*_, val: u64): *RateLimitDirArgs {
        _.window_secs = val;
        return _;
    }

    pub fn getWindowSecs(): u64 {
        return _.window_secs;
    }

    pub fn withKeyByUser(*_, val: bool): *RateLimitDirArgs {
        _.key_by_user = val;
        return _;
    }

    pub fn getKeyByUser(): bool {
        return _.key_by_user;
    }

    pub fn reset(*_) {
        _.max_requests = 100;
        _.window_secs = 60;
        _.key_by_user = true;
    }

    pub fn eql(other: RateLimitDirArgs): bool {
        if (_.max_requests != other.max_requests) { return false; }
        if (_.window_secs != other.window_secs) { return false; }
        if (_.key_by_user != other.key_by_user) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_requests\":")?;
        pushGqlU64(alloc, &out, _.max_requests as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"window_secs\":")?;
        pushGqlU64(alloc, &out, _.window_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key_by_user\":")?;
        out.appendSlice(alloc, if (_.key_by_user) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AuthDirectiveArgs {
    pub requires_role: string = "USER";
    pub allow_anonymous: bool = false;
    pub scopes_count: usize = 0;

    pub static fn init(): AuthDirectiveArgs { return AuthDirectiveArgs{}; }

    pub fn withRequiresRole(*_, val: string): *AuthDirectiveArgs {
        _.requires_role = val;
        return _;
    }

    pub fn getRequiresRole(): string {
        return _.requires_role;
    }

    pub fn withAllowAnonymous(*_, val: bool): *AuthDirectiveArgs {
        _.allow_anonymous = val;
        return _;
    }

    pub fn getAllowAnonymous(): bool {
        return _.allow_anonymous;
    }

    pub fn withScopesCount(*_, val: usize): *AuthDirectiveArgs {
        _.scopes_count = val;
        return _;
    }

    pub fn getScopesCount(): usize {
        return _.scopes_count;
    }

    pub fn reset(*_) {
        _.requires_role = "USER";
        _.allow_anonymous = false;
        _.scopes_count = 0;
    }

    pub fn eql(other: AuthDirectiveArgs): bool {
        if (!std.mem.eql(u8, _.requires_role, other.requires_role)) { return false; }
        if (_.allow_anonymous != other.allow_anonymous) { return false; }
        if (_.scopes_count != other.scopes_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"requires_role\":")?;
        appendEscapedJsonString(alloc, &out, _.requires_role)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_anonymous\":")?;
        out.appendSlice(alloc, if (_.allow_anonymous) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"scopes_count\":")?;
        pushGqlU64(alloc, &out, _.scopes_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveRegistryEntry {
    pub name: string = "";
    pub repeatable: bool = false;
    pub executable: bool = true;
    pub type_system: bool = false;
    pub arg_count: usize = 0;

    pub static fn init(): DirectiveRegistryEntry { return DirectiveRegistryEntry{}; }

    pub fn withName(*_, val: string): *DirectiveRegistryEntry {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withRepeatable(*_, val: bool): *DirectiveRegistryEntry {
        _.repeatable = val;
        return _;
    }

    pub fn getRepeatable(): bool {
        return _.repeatable;
    }

    pub fn withExecutable(*_, val: bool): *DirectiveRegistryEntry {
        _.executable = val;
        return _;
    }

    pub fn getExecutable(): bool {
        return _.executable;
    }

    pub fn withTypeSystem(*_, val: bool): *DirectiveRegistryEntry {
        _.type_system = val;
        return _;
    }

    pub fn getTypeSystem(): bool {
        return _.type_system;
    }

    pub fn withArgCount(*_, val: usize): *DirectiveRegistryEntry {
        _.arg_count = val;
        return _;
    }

    pub fn getArgCount(): usize {
        return _.arg_count;
    }

    pub fn reset(*_) {
        _.name = "";
        _.repeatable = false;
        _.executable = true;
        _.type_system = false;
        _.arg_count = 0;
    }

    pub fn eql(other: DirectiveRegistryEntry): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.repeatable != other.repeatable) { return false; }
        if (_.executable != other.executable) { return false; }
        if (_.type_system != other.type_system) { return false; }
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
        out.appendSlice(alloc, "\"repeatable\":")?;
        out.appendSlice(alloc, if (_.repeatable) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"executable\":")?;
        out.appendSlice(alloc, if (_.executable) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_system\":")?;
        out.appendSlice(alloc, if (_.type_system) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_count\":")?;
        pushGqlU64(alloc, &out, _.arg_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveValidationStats {
    pub directives_checked: usize = 0;
    pub unknown_directives: usize = 0;
    pub bad_locations: usize = 0;
    pub duplicate_non_repeat: usize = 0;

    pub static fn init(): DirectiveValidationStats { return DirectiveValidationStats{}; }

    pub fn withDirectivesChecked(*_, val: usize): *DirectiveValidationStats {
        _.directives_checked = val;
        return _;
    }

    pub fn getDirectivesChecked(): usize {
        return _.directives_checked;
    }

    pub fn withUnknownDirectives(*_, val: usize): *DirectiveValidationStats {
        _.unknown_directives = val;
        return _;
    }

    pub fn getUnknownDirectives(): usize {
        return _.unknown_directives;
    }

    pub fn withBadLocations(*_, val: usize): *DirectiveValidationStats {
        _.bad_locations = val;
        return _;
    }

    pub fn getBadLocations(): usize {
        return _.bad_locations;
    }

    pub fn withDuplicateNonRepeat(*_, val: usize): *DirectiveValidationStats {
        _.duplicate_non_repeat = val;
        return _;
    }

    pub fn getDuplicateNonRepeat(): usize {
        return _.duplicate_non_repeat;
    }

    pub fn reset(*_) {
        _.directives_checked = 0;
        _.unknown_directives = 0;
        _.bad_locations = 0;
        _.duplicate_non_repeat = 0;
    }

    pub fn eql(other: DirectiveValidationStats): bool {
        if (_.directives_checked != other.directives_checked) { return false; }
        if (_.unknown_directives != other.unknown_directives) { return false; }
        if (_.bad_locations != other.bad_locations) { return false; }
        if (_.duplicate_non_repeat != other.duplicate_non_repeat) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"directives_checked\":")?;
        pushGqlU64(alloc, &out, _.directives_checked as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unknown_directives\":")?;
        pushGqlU64(alloc, &out, _.unknown_directives as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bad_locations\":")?;
        pushGqlU64(alloc, &out, _.bad_locations as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicate_non_repeat\":")?;
        pushGqlU64(alloc, &out, _.duplicate_non_repeat as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveLocationCheck {
    pub directive_name: string = "";
    pub location: string = "FIELD";
    pub allowed: bool = true;

    pub static fn init(): DirectiveLocationCheck { return DirectiveLocationCheck{}; }

    pub fn withDirectiveName(*_, val: string): *DirectiveLocationCheck {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withLocation(*_, val: string): *DirectiveLocationCheck {
        _.location = val;
        return _;
    }

    pub fn getLocation(): string {
        return _.location;
    }

    pub fn withAllowed(*_, val: bool): *DirectiveLocationCheck {
        _.allowed = val;
        return _;
    }

    pub fn getAllowed(): bool {
        return _.allowed;
    }

    pub fn reset(*_) {
        _.directive_name = "";
        _.location = "FIELD";
        _.allowed = true;
    }

    pub fn eql(other: DirectiveLocationCheck): bool {
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (!std.mem.eql(u8, _.location, other.location)) { return false; }
        if (_.allowed != other.allowed) { return false; }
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
        out.appendSlice(alloc, "\"allowed\":")?;
        out.appendSlice(alloc, if (_.allowed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CustomDirectiveResult {
    pub directive_name: string = "";
    pub modified_value: bool = false;
    pub short_circuited: bool = false;
    pub error_msg: string = "";

    pub static fn init(): CustomDirectiveResult { return CustomDirectiveResult{}; }

    pub fn withDirectiveName(*_, val: string): *CustomDirectiveResult {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withModifiedValue(*_, val: bool): *CustomDirectiveResult {
        _.modified_value = val;
        return _;
    }

    pub fn getModifiedValue(): bool {
        return _.modified_value;
    }

    pub fn withShortCircuited(*_, val: bool): *CustomDirectiveResult {
        _.short_circuited = val;
        return _;
    }

    pub fn getShortCircuited(): bool {
        return _.short_circuited;
    }

    pub fn withErrorMsg(*_, val: string): *CustomDirectiveResult {
        _.error_msg = val;
        return _;
    }

    pub fn getErrorMsg(): string {
        return _.error_msg;
    }

    pub fn reset(*_) {
        _.directive_name = "";
        _.modified_value = false;
        _.short_circuited = false;
        _.error_msg = "";
    }

    pub fn eql(other: CustomDirectiveResult): bool {
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (_.modified_value != other.modified_value) { return false; }
        if (_.short_circuited != other.short_circuited) { return false; }
        if (!std.mem.eql(u8, _.error_msg, other.error_msg)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"directive_name\":")?;
        appendEscapedJsonString(alloc, &out, _.directive_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"modified_value\":")?;
        out.appendSlice(alloc, if (_.modified_value) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"short_circuited\":")?;
        out.appendSlice(alloc, if (_.short_circuited) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_msg\":")?;
        appendEscapedJsonString(alloc, &out, _.error_msg)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SchemaDirectiveSummary {
    pub builtin_count: usize = 5;
    pub custom_count: usize = 0;
    pub federation_count: usize = 0;

    pub static fn init(): SchemaDirectiveSummary { return SchemaDirectiveSummary{}; }

    pub fn withBuiltinCount(*_, val: usize): *SchemaDirectiveSummary {
        _.builtin_count = val;
        return _;
    }

    pub fn getBuiltinCount(): usize {
        return _.builtin_count;
    }

    pub fn withCustomCount(*_, val: usize): *SchemaDirectiveSummary {
        _.custom_count = val;
        return _;
    }

    pub fn getCustomCount(): usize {
        return _.custom_count;
    }

    pub fn withFederationCount(*_, val: usize): *SchemaDirectiveSummary {
        _.federation_count = val;
        return _;
    }

    pub fn getFederationCount(): usize {
        return _.federation_count;
    }

    pub fn reset(*_) {
        _.builtin_count = 5;
        _.custom_count = 0;
        _.federation_count = 0;
    }

    pub fn eql(other: SchemaDirectiveSummary): bool {
        if (_.builtin_count != other.builtin_count) { return false; }
        if (_.custom_count != other.custom_count) { return false; }
        if (_.federation_count != other.federation_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"builtin_count\":")?;
        pushGqlU64(alloc, &out, _.builtin_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"custom_count\":")?;
        pushGqlU64(alloc, &out, _.custom_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"federation_count\":")?;
        pushGqlU64(alloc, &out, _.federation_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IncrementalDeliveryConfig {
    pub enable_defer: bool = true;
    pub enable_stream: bool = true;
    pub max_pending_patches: usize = 64;

    pub static fn init(): IncrementalDeliveryConfig { return IncrementalDeliveryConfig{}; }

    pub fn withEnableDefer(*_, val: bool): *IncrementalDeliveryConfig {
        _.enable_defer = val;
        return _;
    }

    pub fn getEnableDefer(): bool {
        return _.enable_defer;
    }

    pub fn withEnableStream(*_, val: bool): *IncrementalDeliveryConfig {
        _.enable_stream = val;
        return _;
    }

    pub fn getEnableStream(): bool {
        return _.enable_stream;
    }

    pub fn withMaxPendingPatches(*_, val: usize): *IncrementalDeliveryConfig {
        _.max_pending_patches = val;
        return _;
    }

    pub fn getMaxPendingPatches(): usize {
        return _.max_pending_patches;
    }

    pub fn reset(*_) {
        _.enable_defer = true;
        _.enable_stream = true;
        _.max_pending_patches = 64;
    }

    pub fn eql(other: IncrementalDeliveryConfig): bool {
        if (_.enable_defer != other.enable_defer) { return false; }
        if (_.enable_stream != other.enable_stream) { return false; }
        if (_.max_pending_patches != other.max_pending_patches) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"enable_defer\":")?;
        out.appendSlice(alloc, if (_.enable_defer) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enable_stream\":")?;
        out.appendSlice(alloc, if (_.enable_stream) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_pending_patches\":")?;
        pushGqlU64(alloc, &out, _.max_pending_patches as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

