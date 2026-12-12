// GraphQL Error Extensions, Diagnostic Codes, Suggestion Engine, and Structured Error Serialization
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

pub struct ErrorExtensionEntry {
    pub key: string = "";
    pub value_str: string = "";
    pub value_int: i64 = 0;
    pub is_numeric: bool = false;

    pub static fn init(): ErrorExtensionEntry { return ErrorExtensionEntry{}; }

    pub fn withKey(*_, val: string): *ErrorExtensionEntry {
        _.key = val;
        return _;
    }

    pub fn getKey(): string {
        return _.key;
    }

    pub fn withValueStr(*_, val: string): *ErrorExtensionEntry {
        _.value_str = val;
        return _;
    }

    pub fn getValueStr(): string {
        return _.value_str;
    }

    pub fn withValueInt(*_, val: i64): *ErrorExtensionEntry {
        _.value_int = val;
        return _;
    }

    pub fn getValueInt(): i64 {
        return _.value_int;
    }

    pub fn withIsNumeric(*_, val: bool): *ErrorExtensionEntry {
        _.is_numeric = val;
        return _;
    }

    pub fn getIsNumeric(): bool {
        return _.is_numeric;
    }

    pub fn reset(*_) {
        _.key = "";
        _.value_str = "";
        _.value_int = 0;
        _.is_numeric = false;
    }

    pub fn eql(other: ErrorExtensionEntry): bool {
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (!std.mem.eql(u8, _.value_str, other.value_str)) { return false; }
        if (_.value_int != other.value_int) { return false; }
        if (_.is_numeric != other.is_numeric) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"key\":")?;
        appendEscapedJsonString(alloc, &out, _.key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"value_str\":")?;
        appendEscapedJsonString(alloc, &out, _.value_str)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"value_int\":")?;
        pushGqlI64(alloc, &out, _.value_int as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_numeric\":")?;
        out.appendSlice(alloc, if (_.is_numeric) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ValidationErrorDetail {
    pub rule_name: string = "";
    pub message: string = "";
    pub line: usize = 1;
    pub column: usize = 1;
    pub suggestion: string = "";

    pub static fn init(): ValidationErrorDetail { return ValidationErrorDetail{}; }

    pub fn withRuleName(*_, val: string): *ValidationErrorDetail {
        _.rule_name = val;
        return _;
    }

    pub fn getRuleName(): string {
        return _.rule_name;
    }

    pub fn withMessage(*_, val: string): *ValidationErrorDetail {
        _.message = val;
        return _;
    }

    pub fn getMessage(): string {
        return _.message;
    }

    pub fn withLine(*_, val: usize): *ValidationErrorDetail {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn withColumn(*_, val: usize): *ValidationErrorDetail {
        _.column = val;
        return _;
    }

    pub fn getColumn(): usize {
        return _.column;
    }

    pub fn withSuggestion(*_, val: string): *ValidationErrorDetail {
        _.suggestion = val;
        return _;
    }

    pub fn getSuggestion(): string {
        return _.suggestion;
    }

    pub fn reset(*_) {
        _.rule_name = "";
        _.message = "";
        _.line = 1;
        _.column = 1;
        _.suggestion = "";
    }

    pub fn eql(other: ValidationErrorDetail): bool {
        if (!std.mem.eql(u8, _.rule_name, other.rule_name)) { return false; }
        if (!std.mem.eql(u8, _.message, other.message)) { return false; }
        if (_.line != other.line) { return false; }
        if (_.column != other.column) { return false; }
        if (!std.mem.eql(u8, _.suggestion, other.suggestion)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"rule_name\":")?;
        appendEscapedJsonString(alloc, &out, _.rule_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"message\":")?;
        appendEscapedJsonString(alloc, &out, _.message)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"column\":")?;
        pushGqlU64(alloc, &out, _.column as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"suggestion\":")?;
        appendEscapedJsonString(alloc, &out, _.suggestion)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ExecutionErrorDetail {
    pub code: string = "INTERNAL_SERVER_ERROR";
    pub message: string = "";
    pub path: string = "";
    pub http_status: u16 = 200;

    pub static fn init(): ExecutionErrorDetail { return ExecutionErrorDetail{}; }

    pub fn withCode(*_, val: string): *ExecutionErrorDetail {
        _.code = val;
        return _;
    }

    pub fn getCode(): string {
        return _.code;
    }

    pub fn withMessage(*_, val: string): *ExecutionErrorDetail {
        _.message = val;
        return _;
    }

    pub fn getMessage(): string {
        return _.message;
    }

    pub fn withPath(*_, val: string): *ExecutionErrorDetail {
        _.path = val;
        return _;
    }

    pub fn getPath(): string {
        return _.path;
    }

    pub fn withHttpStatus(*_, val: u16): *ExecutionErrorDetail {
        _.http_status = val;
        return _;
    }

    pub fn getHttpStatus(): u16 {
        return _.http_status;
    }

    pub fn reset(*_) {
        _.code = "INTERNAL_SERVER_ERROR";
        _.message = "";
        _.path = "";
        _.http_status = 200;
    }

    pub fn eql(other: ExecutionErrorDetail): bool {
        if (!std.mem.eql(u8, _.code, other.code)) { return false; }
        if (!std.mem.eql(u8, _.message, other.message)) { return false; }
        if (!std.mem.eql(u8, _.path, other.path)) { return false; }
        if (_.http_status != other.http_status) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"code\":")?;
        appendEscapedJsonString(alloc, &out, _.code)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"message\":")?;
        appendEscapedJsonString(alloc, &out, _.message)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"path\":")?;
        appendEscapedJsonString(alloc, &out, _.path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"http_status\":")?;
        pushGqlU64(alloc, &out, _.http_status as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct InputCoercionError {
    pub arg_name: string = "";
    pub expected_type: string = "";
    pub actual_kind: string = "";
    pub message: string = "";

    pub static fn init(): InputCoercionError { return InputCoercionError{}; }

    pub fn withArgName(*_, val: string): *InputCoercionError {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn withExpectedType(*_, val: string): *InputCoercionError {
        _.expected_type = val;
        return _;
    }

    pub fn getExpectedType(): string {
        return _.expected_type;
    }

    pub fn withActualKind(*_, val: string): *InputCoercionError {
        _.actual_kind = val;
        return _;
    }

    pub fn getActualKind(): string {
        return _.actual_kind;
    }

    pub fn withMessage(*_, val: string): *InputCoercionError {
        _.message = val;
        return _;
    }

    pub fn getMessage(): string {
        return _.message;
    }

    pub fn reset(*_) {
        _.arg_name = "";
        _.expected_type = "";
        _.actual_kind = "";
        _.message = "";
    }

    pub fn eql(other: InputCoercionError): bool {
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        if (!std.mem.eql(u8, _.expected_type, other.expected_type)) { return false; }
        if (!std.mem.eql(u8, _.actual_kind, other.actual_kind)) { return false; }
        if (!std.mem.eql(u8, _.message, other.message)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"arg_name\":")?;
        appendEscapedJsonString(alloc, &out, _.arg_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_type\":")?;
        appendEscapedJsonString(alloc, &out, _.expected_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"actual_kind\":")?;
        appendEscapedJsonString(alloc, &out, _.actual_kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"message\":")?;
        appendEscapedJsonString(alloc, &out, _.message)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveErrorDetail {
    pub directive_name: string = "";
    pub location: string = "";
    pub message: string = "";
    pub line: usize = 1;

    pub static fn init(): DirectiveErrorDetail { return DirectiveErrorDetail{}; }

    pub fn withDirectiveName(*_, val: string): *DirectiveErrorDetail {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withLocation(*_, val: string): *DirectiveErrorDetail {
        _.location = val;
        return _;
    }

    pub fn getLocation(): string {
        return _.location;
    }

    pub fn withMessage(*_, val: string): *DirectiveErrorDetail {
        _.message = val;
        return _;
    }

    pub fn getMessage(): string {
        return _.message;
    }

    pub fn withLine(*_, val: usize): *DirectiveErrorDetail {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn reset(*_) {
        _.directive_name = "";
        _.location = "";
        _.message = "";
        _.line = 1;
    }

    pub fn eql(other: DirectiveErrorDetail): bool {
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (!std.mem.eql(u8, _.location, other.location)) { return false; }
        if (!std.mem.eql(u8, _.message, other.message)) { return false; }
        if (_.line != other.line) { return false; }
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
        out.appendSlice(alloc, "\"message\":")?;
        appendEscapedJsonString(alloc, &out, _.message)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AuthGuardErrorDetail {
    pub guard_name: string = "";
    pub code: string = "FORBIDDEN";
    pub message: string = "Unauthorized";
    pub field_name: string = "";

    pub static fn init(): AuthGuardErrorDetail { return AuthGuardErrorDetail{}; }

    pub fn withGuardName(*_, val: string): *AuthGuardErrorDetail {
        _.guard_name = val;
        return _;
    }

    pub fn getGuardName(): string {
        return _.guard_name;
    }

    pub fn withCode(*_, val: string): *AuthGuardErrorDetail {
        _.code = val;
        return _;
    }

    pub fn getCode(): string {
        return _.code;
    }

    pub fn withMessage(*_, val: string): *AuthGuardErrorDetail {
        _.message = val;
        return _;
    }

    pub fn getMessage(): string {
        return _.message;
    }

    pub fn withFieldName(*_, val: string): *AuthGuardErrorDetail {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn reset(*_) {
        _.guard_name = "";
        _.code = "FORBIDDEN";
        _.message = "Unauthorized";
        _.field_name = "";
    }

    pub fn eql(other: AuthGuardErrorDetail): bool {
        if (!std.mem.eql(u8, _.guard_name, other.guard_name)) { return false; }
        if (!std.mem.eql(u8, _.code, other.code)) { return false; }
        if (!std.mem.eql(u8, _.message, other.message)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"guard_name\":")?;
        appendEscapedJsonString(alloc, &out, _.guard_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"code\":")?;
        appendEscapedJsonString(alloc, &out, _.code)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"message\":")?;
        appendEscapedJsonString(alloc, &out, _.message)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RateLimitErrorDetail {
    pub code: string = "RATE_LIMITED";
    pub retry_after_secs: u64 = 60;
    pub limit: u64 = 100;
    pub field_name: string = "";

    pub static fn init(): RateLimitErrorDetail { return RateLimitErrorDetail{}; }

    pub fn withCode(*_, val: string): *RateLimitErrorDetail {
        _.code = val;
        return _;
    }

    pub fn getCode(): string {
        return _.code;
    }

    pub fn withRetryAfterSecs(*_, val: u64): *RateLimitErrorDetail {
        _.retry_after_secs = val;
        return _;
    }

    pub fn getRetryAfterSecs(): u64 {
        return _.retry_after_secs;
    }

    pub fn withLimit(*_, val: u64): *RateLimitErrorDetail {
        _.limit = val;
        return _;
    }

    pub fn getLimit(): u64 {
        return _.limit;
    }

    pub fn withFieldName(*_, val: string): *RateLimitErrorDetail {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn reset(*_) {
        _.code = "RATE_LIMITED";
        _.retry_after_secs = 60;
        _.limit = 100;
        _.field_name = "";
    }

    pub fn eql(other: RateLimitErrorDetail): bool {
        if (!std.mem.eql(u8, _.code, other.code)) { return false; }
        if (_.retry_after_secs != other.retry_after_secs) { return false; }
        if (_.limit != other.limit) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"code\":")?;
        appendEscapedJsonString(alloc, &out, _.code)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"retry_after_secs\":")?;
        pushGqlU64(alloc, &out, _.retry_after_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"limit\":")?;
        pushGqlU64(alloc, &out, _.limit as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PersistedQueryError {
    pub code: string = "PERSISTED_QUERY_NOT_FOUND";
    pub sha256_hash: string = "";
    pub version: u32 = 1;

    pub static fn init(): PersistedQueryError { return PersistedQueryError{}; }

    pub fn withCode(*_, val: string): *PersistedQueryError {
        _.code = val;
        return _;
    }

    pub fn getCode(): string {
        return _.code;
    }

    pub fn withSha256Hash(*_, val: string): *PersistedQueryError {
        _.sha256_hash = val;
        return _;
    }

    pub fn getSha256Hash(): string {
        return _.sha256_hash;
    }

    pub fn withVersion(*_, val: u32): *PersistedQueryError {
        _.version = val;
        return _;
    }

    pub fn getVersion(): u32 {
        return _.version;
    }

    pub fn reset(*_) {
        _.code = "PERSISTED_QUERY_NOT_FOUND";
        _.sha256_hash = "";
        _.version = 1;
    }

    pub fn eql(other: PersistedQueryError): bool {
        if (!std.mem.eql(u8, _.code, other.code)) { return false; }
        if (!std.mem.eql(u8, _.sha256_hash, other.sha256_hash)) { return false; }
        if (_.version != other.version) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"code\":")?;
        appendEscapedJsonString(alloc, &out, _.code)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sha256_hash\":")?;
        appendEscapedJsonString(alloc, &out, _.sha256_hash)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        pushGqlU64(alloc, &out, _.version as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FieldSuggestionResult {
    pub unknown_name: string = "";
    pub best_match: string = "";
    pub edit_distance: usize = 0;
    pub has_suggestion: bool = false;

    pub static fn init(): FieldSuggestionResult { return FieldSuggestionResult{}; }

    pub fn withUnknownName(*_, val: string): *FieldSuggestionResult {
        _.unknown_name = val;
        return _;
    }

    pub fn getUnknownName(): string {
        return _.unknown_name;
    }

    pub fn withBestMatch(*_, val: string): *FieldSuggestionResult {
        _.best_match = val;
        return _;
    }

    pub fn getBestMatch(): string {
        return _.best_match;
    }

    pub fn withEditDistance(*_, val: usize): *FieldSuggestionResult {
        _.edit_distance = val;
        return _;
    }

    pub fn getEditDistance(): usize {
        return _.edit_distance;
    }

    pub fn withHasSuggestion(*_, val: bool): *FieldSuggestionResult {
        _.has_suggestion = val;
        return _;
    }

    pub fn getHasSuggestion(): bool {
        return _.has_suggestion;
    }

    pub fn reset(*_) {
        _.unknown_name = "";
        _.best_match = "";
        _.edit_distance = 0;
        _.has_suggestion = false;
    }

    pub fn eql(other: FieldSuggestionResult): bool {
        if (!std.mem.eql(u8, _.unknown_name, other.unknown_name)) { return false; }
        if (!std.mem.eql(u8, _.best_match, other.best_match)) { return false; }
        if (_.edit_distance != other.edit_distance) { return false; }
        if (_.has_suggestion != other.has_suggestion) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"unknown_name\":")?;
        appendEscapedJsonString(alloc, &out, _.unknown_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"best_match\":")?;
        appendEscapedJsonString(alloc, &out, _.best_match)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"edit_distance\":")?;
        pushGqlU64(alloc, &out, _.edit_distance as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_suggestion\":")?;
        out.appendSlice(alloc, if (_.has_suggestion) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ErrorSanitizerConfig {
    pub mask_internal_errors: bool = true;
    pub include_stack_trace: bool = false;
    pub include_locations: bool = true;
    pub include_path: bool = true;

    pub static fn init(): ErrorSanitizerConfig { return ErrorSanitizerConfig{}; }

    pub fn withMaskInternalErrors(*_, val: bool): *ErrorSanitizerConfig {
        _.mask_internal_errors = val;
        return _;
    }

    pub fn getMaskInternalErrors(): bool {
        return _.mask_internal_errors;
    }

    pub fn withIncludeStackTrace(*_, val: bool): *ErrorSanitizerConfig {
        _.include_stack_trace = val;
        return _;
    }

    pub fn getIncludeStackTrace(): bool {
        return _.include_stack_trace;
    }

    pub fn withIncludeLocations(*_, val: bool): *ErrorSanitizerConfig {
        _.include_locations = val;
        return _;
    }

    pub fn getIncludeLocations(): bool {
        return _.include_locations;
    }

    pub fn withIncludePath(*_, val: bool): *ErrorSanitizerConfig {
        _.include_path = val;
        return _;
    }

    pub fn getIncludePath(): bool {
        return _.include_path;
    }

    pub fn reset(*_) {
        _.mask_internal_errors = true;
        _.include_stack_trace = false;
        _.include_locations = true;
        _.include_path = true;
    }

    pub fn eql(other: ErrorSanitizerConfig): bool {
        if (_.mask_internal_errors != other.mask_internal_errors) { return false; }
        if (_.include_stack_trace != other.include_stack_trace) { return false; }
        if (_.include_locations != other.include_locations) { return false; }
        if (_.include_path != other.include_path) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"mask_internal_errors\":")?;
        out.appendSlice(alloc, if (_.mask_internal_errors) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_stack_trace\":")?;
        out.appendSlice(alloc, if (_.include_stack_trace) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_locations\":")?;
        out.appendSlice(alloc, if (_.include_locations) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_path\":")?;
        out.appendSlice(alloc, if (_.include_path) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ErrorCollectorSummary {
    pub syntax_errors: usize = 0;
    pub validation_errors: usize = 0;
    pub execution_errors: usize = 0;
    pub total_errors: usize = 0;

    pub static fn init(): ErrorCollectorSummary { return ErrorCollectorSummary{}; }

    pub fn withSyntaxErrors(*_, val: usize): *ErrorCollectorSummary {
        _.syntax_errors = val;
        return _;
    }

    pub fn getSyntaxErrors(): usize {
        return _.syntax_errors;
    }

    pub fn withValidationErrors(*_, val: usize): *ErrorCollectorSummary {
        _.validation_errors = val;
        return _;
    }

    pub fn getValidationErrors(): usize {
        return _.validation_errors;
    }

    pub fn withExecutionErrors(*_, val: usize): *ErrorCollectorSummary {
        _.execution_errors = val;
        return _;
    }

    pub fn getExecutionErrors(): usize {
        return _.execution_errors;
    }

    pub fn withTotalErrors(*_, val: usize): *ErrorCollectorSummary {
        _.total_errors = val;
        return _;
    }

    pub fn getTotalErrors(): usize {
        return _.total_errors;
    }

    pub fn reset(*_) {
        _.syntax_errors = 0;
        _.validation_errors = 0;
        _.execution_errors = 0;
        _.total_errors = 0;
    }

    pub fn eql(other: ErrorCollectorSummary): bool {
        if (_.syntax_errors != other.syntax_errors) { return false; }
        if (_.validation_errors != other.validation_errors) { return false; }
        if (_.execution_errors != other.execution_errors) { return false; }
        if (_.total_errors != other.total_errors) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"syntax_errors\":")?;
        pushGqlU64(alloc, &out, _.syntax_errors as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"validation_errors\":")?;
        pushGqlU64(alloc, &out, _.validation_errors as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"execution_errors\":")?;
        pushGqlU64(alloc, &out, _.execution_errors as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_errors\":")?;
        pushGqlU64(alloc, &out, _.total_errors as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DeprecateWarningMeta {
    pub type_name: string = "";
    pub field_name: string = "";
    pub reason: string = "";
    pub call_count: u64 = 0;

    pub static fn init(): DeprecateWarningMeta { return DeprecateWarningMeta{}; }

    pub fn withTypeName(*_, val: string): *DeprecateWarningMeta {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFieldName(*_, val: string): *DeprecateWarningMeta {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withReason(*_, val: string): *DeprecateWarningMeta {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn withCallCount(*_, val: u64): *DeprecateWarningMeta {
        _.call_count = val;
        return _;
    }

    pub fn getCallCount(): u64 {
        return _.call_count;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.field_name = "";
        _.reason = "";
        _.call_count = 0;
    }

    pub fn eql(other: DeprecateWarningMeta): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        if (_.call_count != other.call_count) { return false; }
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
        out.appendSlice(alloc, "\"reason\":")?;
        appendEscapedJsonString(alloc, &out, _.reason)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"call_count\":")?;
        pushGqlU64(alloc, &out, _.call_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct TimeoutErrorDetail {
    pub code: string = "REQUEST_TIMEOUT";
    pub timeout_ms: u64 = 30000;
    pub operation_name: string = "";

    pub static fn init(): TimeoutErrorDetail { return TimeoutErrorDetail{}; }

    pub fn withCode(*_, val: string): *TimeoutErrorDetail {
        _.code = val;
        return _;
    }

    pub fn getCode(): string {
        return _.code;
    }

    pub fn withTimeoutMs(*_, val: u64): *TimeoutErrorDetail {
        _.timeout_ms = val;
        return _;
    }

    pub fn getTimeoutMs(): u64 {
        return _.timeout_ms;
    }

    pub fn withOperationName(*_, val: string): *TimeoutErrorDetail {
        _.operation_name = val;
        return _;
    }

    pub fn getOperationName(): string {
        return _.operation_name;
    }

    pub fn reset(*_) {
        _.code = "REQUEST_TIMEOUT";
        _.timeout_ms = 30000;
        _.operation_name = "";
    }

    pub fn eql(other: TimeoutErrorDetail): bool {
        if (!std.mem.eql(u8, _.code, other.code)) { return false; }
        if (_.timeout_ms != other.timeout_ms) { return false; }
        if (!std.mem.eql(u8, _.operation_name, other.operation_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"code\":")?;
        appendEscapedJsonString(alloc, &out, _.code)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timeout_ms\":")?;
        pushGqlU64(alloc, &out, _.timeout_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"operation_name\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ComplexityErrorDetail {
    pub code: string = "COMPLEXITY_LIMIT";
    pub actual_complexity: usize = 0;
    pub max_complexity: usize = 1000;

    pub static fn init(): ComplexityErrorDetail { return ComplexityErrorDetail{}; }

    pub fn withCode(*_, val: string): *ComplexityErrorDetail {
        _.code = val;
        return _;
    }

    pub fn getCode(): string {
        return _.code;
    }

    pub fn withActualComplexity(*_, val: usize): *ComplexityErrorDetail {
        _.actual_complexity = val;
        return _;
    }

    pub fn getActualComplexity(): usize {
        return _.actual_complexity;
    }

    pub fn withMaxComplexity(*_, val: usize): *ComplexityErrorDetail {
        _.max_complexity = val;
        return _;
    }

    pub fn getMaxComplexity(): usize {
        return _.max_complexity;
    }

    pub fn reset(*_) {
        _.code = "COMPLEXITY_LIMIT";
        _.actual_complexity = 0;
        _.max_complexity = 1000;
    }

    pub fn eql(other: ComplexityErrorDetail): bool {
        if (!std.mem.eql(u8, _.code, other.code)) { return false; }
        if (_.actual_complexity != other.actual_complexity) { return false; }
        if (_.max_complexity != other.max_complexity) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"code\":")?;
        appendEscapedJsonString(alloc, &out, _.code)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"actual_complexity\":")?;
        pushGqlU64(alloc, &out, _.actual_complexity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_complexity\":")?;
        pushGqlU64(alloc, &out, _.max_complexity as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DepthErrorDetail {
    pub code: string = "DEPTH_LIMIT";
    pub actual_depth: usize = 0;
    pub max_depth: usize = 32;

    pub static fn init(): DepthErrorDetail { return DepthErrorDetail{}; }

    pub fn withCode(*_, val: string): *DepthErrorDetail {
        _.code = val;
        return _;
    }

    pub fn getCode(): string {
        return _.code;
    }

    pub fn withActualDepth(*_, val: usize): *DepthErrorDetail {
        _.actual_depth = val;
        return _;
    }

    pub fn getActualDepth(): usize {
        return _.actual_depth;
    }

    pub fn withMaxDepth(*_, val: usize): *DepthErrorDetail {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn reset(*_) {
        _.code = "DEPTH_LIMIT";
        _.actual_depth = 0;
        _.max_depth = 32;
    }

    pub fn eql(other: DepthErrorDetail): bool {
        if (!std.mem.eql(u8, _.code, other.code)) { return false; }
        if (_.actual_depth != other.actual_depth) { return false; }
        if (_.max_depth != other.max_depth) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"code\":")?;
        appendEscapedJsonString(alloc, &out, _.code)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"actual_depth\":")?;
        pushGqlU64(alloc, &out, _.actual_depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_depth\":")?;
        pushGqlU64(alloc, &out, _.max_depth as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SyntaxErrorDetail {
    pub expected: string = "";
    pub found: string = "";
    pub line: usize = 1;
    pub column: usize = 1;

    pub static fn init(): SyntaxErrorDetail { return SyntaxErrorDetail{}; }

    pub fn withExpected(*_, val: string): *SyntaxErrorDetail {
        _.expected = val;
        return _;
    }

    pub fn getExpected(): string {
        return _.expected;
    }

    pub fn withFound(*_, val: string): *SyntaxErrorDetail {
        _.found = val;
        return _;
    }

    pub fn getFound(): string {
        return _.found;
    }

    pub fn withLine(*_, val: usize): *SyntaxErrorDetail {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn withColumn(*_, val: usize): *SyntaxErrorDetail {
        _.column = val;
        return _;
    }

    pub fn getColumn(): usize {
        return _.column;
    }

    pub fn reset(*_) {
        _.expected = "";
        _.found = "";
        _.line = 1;
        _.column = 1;
    }

    pub fn eql(other: SyntaxErrorDetail): bool {
        if (!std.mem.eql(u8, _.expected, other.expected)) { return false; }
        if (!std.mem.eql(u8, _.found, other.found)) { return false; }
        if (_.line != other.line) { return false; }
        if (_.column != other.column) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"expected\":")?;
        appendEscapedJsonString(alloc, &out, _.expected)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"found\":")?;
        appendEscapedJsonString(alloc, &out, _.found)?;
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

