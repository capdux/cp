// GraphQL-over-HTTP, Multipart File Uploads, GraphiQL/Playground/Altair UI Configs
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

pub struct HttpGraphQLRequestMeta {
    pub method: string = "POST";
    pub content_type: string = "application/json";
    pub query_len: usize = 0;
    pub operation_name: string = "";
    pub has_variables: bool = false;
    pub is_batch: bool = false;

    pub static fn init(): HttpGraphQLRequestMeta { return HttpGraphQLRequestMeta{}; }

    pub fn withMethod(*_, val: string): *HttpGraphQLRequestMeta {
        _.method = val;
        return _;
    }

    pub fn getMethod(): string {
        return _.method;
    }

    pub fn withContentType(*_, val: string): *HttpGraphQLRequestMeta {
        _.content_type = val;
        return _;
    }

    pub fn getContentType(): string {
        return _.content_type;
    }

    pub fn withQueryLen(*_, val: usize): *HttpGraphQLRequestMeta {
        _.query_len = val;
        return _;
    }

    pub fn getQueryLen(): usize {
        return _.query_len;
    }

    pub fn withOperationName(*_, val: string): *HttpGraphQLRequestMeta {
        _.operation_name = val;
        return _;
    }

    pub fn getOperationName(): string {
        return _.operation_name;
    }

    pub fn withHasVariables(*_, val: bool): *HttpGraphQLRequestMeta {
        _.has_variables = val;
        return _;
    }

    pub fn getHasVariables(): bool {
        return _.has_variables;
    }

    pub fn withIsBatch(*_, val: bool): *HttpGraphQLRequestMeta {
        _.is_batch = val;
        return _;
    }

    pub fn getIsBatch(): bool {
        return _.is_batch;
    }

    pub fn reset(*_) {
        _.method = "POST";
        _.content_type = "application/json";
        _.query_len = 0;
        _.operation_name = "";
        _.has_variables = false;
        _.is_batch = false;
    }

    pub fn eql(other: HttpGraphQLRequestMeta): bool {
        if (!std.mem.eql(u8, _.method, other.method)) { return false; }
        if (!std.mem.eql(u8, _.content_type, other.content_type)) { return false; }
        if (_.query_len != other.query_len) { return false; }
        if (!std.mem.eql(u8, _.operation_name, other.operation_name)) { return false; }
        if (_.has_variables != other.has_variables) { return false; }
        if (_.is_batch != other.is_batch) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"method\":")?;
        appendEscapedJsonString(alloc, &out, _.method)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"content_type\":")?;
        appendEscapedJsonString(alloc, &out, _.content_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"query_len\":")?;
        pushGqlU64(alloc, &out, _.query_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"operation_name\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_variables\":")?;
        out.appendSlice(alloc, if (_.has_variables) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_batch\":")?;
        out.appendSlice(alloc, if (_.is_batch) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpGraphQLResponseMeta {
    pub status_code: u16 = 200;
    pub content_type: string = "application/graphql-response+json";
    pub body_len: usize = 0;
    pub error_count: usize = 0;
    pub cache_max_age: u64 = 0;

    pub static fn init(): HttpGraphQLResponseMeta { return HttpGraphQLResponseMeta{}; }

    pub fn withStatusCode(*_, val: u16): *HttpGraphQLResponseMeta {
        _.status_code = val;
        return _;
    }

    pub fn getStatusCode(): u16 {
        return _.status_code;
    }

    pub fn withContentType(*_, val: string): *HttpGraphQLResponseMeta {
        _.content_type = val;
        return _;
    }

    pub fn getContentType(): string {
        return _.content_type;
    }

    pub fn withBodyLen(*_, val: usize): *HttpGraphQLResponseMeta {
        _.body_len = val;
        return _;
    }

    pub fn getBodyLen(): usize {
        return _.body_len;
    }

    pub fn withErrorCount(*_, val: usize): *HttpGraphQLResponseMeta {
        _.error_count = val;
        return _;
    }

    pub fn getErrorCount(): usize {
        return _.error_count;
    }

    pub fn withCacheMaxAge(*_, val: u64): *HttpGraphQLResponseMeta {
        _.cache_max_age = val;
        return _;
    }

    pub fn getCacheMaxAge(): u64 {
        return _.cache_max_age;
    }

    pub fn reset(*_) {
        _.status_code = 200;
        _.content_type = "application/graphql-response+json";
        _.body_len = 0;
        _.error_count = 0;
        _.cache_max_age = 0;
    }

    pub fn eql(other: HttpGraphQLResponseMeta): bool {
        if (_.status_code != other.status_code) { return false; }
        if (!std.mem.eql(u8, _.content_type, other.content_type)) { return false; }
        if (_.body_len != other.body_len) { return false; }
        if (_.error_count != other.error_count) { return false; }
        if (_.cache_max_age != other.cache_max_age) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"status_code\":")?;
        pushGqlU64(alloc, &out, _.status_code as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"content_type\":")?;
        appendEscapedJsonString(alloc, &out, _.content_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"body_len\":")?;
        pushGqlU64(alloc, &out, _.body_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_count\":")?;
        pushGqlU64(alloc, &out, _.error_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_max_age\":")?;
        pushGqlU64(alloc, &out, _.cache_max_age as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MultipartOptionsDto {
    pub max_file_size: usize = 10485760;
    pub max_num_files: usize = 10;
    pub max_payload_size: usize = 20971520;

    pub static fn init(): MultipartOptionsDto { return MultipartOptionsDto{}; }

    pub fn withMaxFileSize(*_, val: usize): *MultipartOptionsDto {
        _.max_file_size = val;
        return _;
    }

    pub fn getMaxFileSize(): usize {
        return _.max_file_size;
    }

    pub fn withMaxNumFiles(*_, val: usize): *MultipartOptionsDto {
        _.max_num_files = val;
        return _;
    }

    pub fn getMaxNumFiles(): usize {
        return _.max_num_files;
    }

    pub fn withMaxPayloadSize(*_, val: usize): *MultipartOptionsDto {
        _.max_payload_size = val;
        return _;
    }

    pub fn getMaxPayloadSize(): usize {
        return _.max_payload_size;
    }

    pub fn reset(*_) {
        _.max_file_size = 10485760;
        _.max_num_files = 10;
        _.max_payload_size = 20971520;
    }

    pub fn eql(other: MultipartOptionsDto): bool {
        if (_.max_file_size != other.max_file_size) { return false; }
        if (_.max_num_files != other.max_num_files) { return false; }
        if (_.max_payload_size != other.max_payload_size) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_file_size\":")?;
        pushGqlU64(alloc, &out, _.max_file_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_num_files\":")?;
        pushGqlU64(alloc, &out, _.max_num_files as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_payload_size\":")?;
        pushGqlU64(alloc, &out, _.max_payload_size as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UploadFileMeta {
    pub filename: string = "";
    pub content_type: string = "application/octet-stream";
    pub size: usize = 0;
    pub field_path: string = "";

    pub static fn init(): UploadFileMeta { return UploadFileMeta{}; }

    pub fn withFilename(*_, val: string): *UploadFileMeta {
        _.filename = val;
        return _;
    }

    pub fn getFilename(): string {
        return _.filename;
    }

    pub fn withContentType(*_, val: string): *UploadFileMeta {
        _.content_type = val;
        return _;
    }

    pub fn getContentType(): string {
        return _.content_type;
    }

    pub fn withSize(*_, val: usize): *UploadFileMeta {
        _.size = val;
        return _;
    }

    pub fn getSize(): usize {
        return _.size;
    }

    pub fn withFieldPath(*_, val: string): *UploadFileMeta {
        _.field_path = val;
        return _;
    }

    pub fn getFieldPath(): string {
        return _.field_path;
    }

    pub fn reset(*_) {
        _.filename = "";
        _.content_type = "application/octet-stream";
        _.size = 0;
        _.field_path = "";
    }

    pub fn eql(other: UploadFileMeta): bool {
        if (!std.mem.eql(u8, _.filename, other.filename)) { return false; }
        if (!std.mem.eql(u8, _.content_type, other.content_type)) { return false; }
        if (_.size != other.size) { return false; }
        if (!std.mem.eql(u8, _.field_path, other.field_path)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"filename\":")?;
        appendEscapedJsonString(alloc, &out, _.filename)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"content_type\":")?;
        appendEscapedJsonString(alloc, &out, _.content_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"size\":")?;
        pushGqlU64(alloc, &out, _.size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_path\":")?;
        appendEscapedJsonString(alloc, &out, _.field_path)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct GraphiQLConfigDto {
    pub endpoint: string = "/graphql";
    pub subscription_endpoint: string = "";
    pub title: string = "GraphiQL";
    pub credentials: string = "same-origin";
    pub version: string = "3.0.0";

    pub static fn init(): GraphiQLConfigDto { return GraphiQLConfigDto{}; }

    pub fn withEndpoint(*_, val: string): *GraphiQLConfigDto {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withSubscriptionEndpoint(*_, val: string): *GraphiQLConfigDto {
        _.subscription_endpoint = val;
        return _;
    }

    pub fn getSubscriptionEndpoint(): string {
        return _.subscription_endpoint;
    }

    pub fn withTitle(*_, val: string): *GraphiQLConfigDto {
        _.title = val;
        return _;
    }

    pub fn getTitle(): string {
        return _.title;
    }

    pub fn withCredentials(*_, val: string): *GraphiQLConfigDto {
        _.credentials = val;
        return _;
    }

    pub fn getCredentials(): string {
        return _.credentials;
    }

    pub fn withVersion(*_, val: string): *GraphiQLConfigDto {
        _.version = val;
        return _;
    }

    pub fn getVersion(): string {
        return _.version;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.subscription_endpoint = "";
        _.title = "GraphiQL";
        _.credentials = "same-origin";
        _.version = "3.0.0";
    }

    pub fn eql(other: GraphiQLConfigDto): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.subscription_endpoint, other.subscription_endpoint)) { return false; }
        if (!std.mem.eql(u8, _.title, other.title)) { return false; }
        if (!std.mem.eql(u8, _.credentials, other.credentials)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscription_endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.subscription_endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"title\":")?;
        appendEscapedJsonString(alloc, &out, _.title)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"credentials\":")?;
        appendEscapedJsonString(alloc, &out, _.credentials)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        appendEscapedJsonString(alloc, &out, _.version)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PlaygroundConfigDto {
    pub endpoint: string = "/graphql";
    pub subscription_endpoint: string = "";
    pub title: string = "GraphQL Playground";
    pub polling_interval_ms: u64 = 2000;

    pub static fn init(): PlaygroundConfigDto { return PlaygroundConfigDto{}; }

    pub fn withEndpoint(*_, val: string): *PlaygroundConfigDto {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withSubscriptionEndpoint(*_, val: string): *PlaygroundConfigDto {
        _.subscription_endpoint = val;
        return _;
    }

    pub fn getSubscriptionEndpoint(): string {
        return _.subscription_endpoint;
    }

    pub fn withTitle(*_, val: string): *PlaygroundConfigDto {
        _.title = val;
        return _;
    }

    pub fn getTitle(): string {
        return _.title;
    }

    pub fn withPollingIntervalMs(*_, val: u64): *PlaygroundConfigDto {
        _.polling_interval_ms = val;
        return _;
    }

    pub fn getPollingIntervalMs(): u64 {
        return _.polling_interval_ms;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.subscription_endpoint = "";
        _.title = "GraphQL Playground";
        _.polling_interval_ms = 2000;
    }

    pub fn eql(other: PlaygroundConfigDto): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.subscription_endpoint, other.subscription_endpoint)) { return false; }
        if (!std.mem.eql(u8, _.title, other.title)) { return false; }
        if (_.polling_interval_ms != other.polling_interval_ms) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscription_endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.subscription_endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"title\":")?;
        appendEscapedJsonString(alloc, &out, _.title)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"polling_interval_ms\":")?;
        pushGqlU64(alloc, &out, _.polling_interval_ms as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AltairConfigDto {
    pub endpoint: string = "/graphql";
    pub subscription_endpoint: string = "";
    pub title: string = "Altair GraphQL";
    pub initial_query: string = "";

    pub static fn init(): AltairConfigDto { return AltairConfigDto{}; }

    pub fn withEndpoint(*_, val: string): *AltairConfigDto {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withSubscriptionEndpoint(*_, val: string): *AltairConfigDto {
        _.subscription_endpoint = val;
        return _;
    }

    pub fn getSubscriptionEndpoint(): string {
        return _.subscription_endpoint;
    }

    pub fn withTitle(*_, val: string): *AltairConfigDto {
        _.title = val;
        return _;
    }

    pub fn getTitle(): string {
        return _.title;
    }

    pub fn withInitialQuery(*_, val: string): *AltairConfigDto {
        _.initial_query = val;
        return _;
    }

    pub fn getInitialQuery(): string {
        return _.initial_query;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.subscription_endpoint = "";
        _.title = "Altair GraphQL";
        _.initial_query = "";
    }

    pub fn eql(other: AltairConfigDto): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.subscription_endpoint, other.subscription_endpoint)) { return false; }
        if (!std.mem.eql(u8, _.title, other.title)) { return false; }
        if (!std.mem.eql(u8, _.initial_query, other.initial_query)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscription_endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.subscription_endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"title\":")?;
        appendEscapedJsonString(alloc, &out, _.title)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"initial_query\":")?;
        appendEscapedJsonString(alloc, &out, _.initial_query)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchRequestStats {
    pub batch_size: usize = 0;
    pub succeeded: usize = 0;
    pub failed: usize = 0;
    pub total_duration_us: u64 = 0;

    pub static fn init(): BatchRequestStats { return BatchRequestStats{}; }

    pub fn withBatchSize(*_, val: usize): *BatchRequestStats {
        _.batch_size = val;
        return _;
    }

    pub fn getBatchSize(): usize {
        return _.batch_size;
    }

    pub fn withSucceeded(*_, val: usize): *BatchRequestStats {
        _.succeeded = val;
        return _;
    }

    pub fn getSucceeded(): usize {
        return _.succeeded;
    }

    pub fn withFailed(*_, val: usize): *BatchRequestStats {
        _.failed = val;
        return _;
    }

    pub fn getFailed(): usize {
        return _.failed;
    }

    pub fn withTotalDurationUs(*_, val: u64): *BatchRequestStats {
        _.total_duration_us = val;
        return _;
    }

    pub fn getTotalDurationUs(): u64 {
        return _.total_duration_us;
    }

    pub fn reset(*_) {
        _.batch_size = 0;
        _.succeeded = 0;
        _.failed = 0;
        _.total_duration_us = 0;
    }

    pub fn eql(other: BatchRequestStats): bool {
        if (_.batch_size != other.batch_size) { return false; }
        if (_.succeeded != other.succeeded) { return false; }
        if (_.failed != other.failed) { return false; }
        if (_.total_duration_us != other.total_duration_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"batch_size\":")?;
        pushGqlU64(alloc, &out, _.batch_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"succeeded\":")?;
        pushGqlU64(alloc, &out, _.succeeded as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"failed\":")?;
        pushGqlU64(alloc, &out, _.failed as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_duration_us\":")?;
        pushGqlU64(alloc, &out, _.total_duration_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PersistedQueryHttpMeta {
    pub sha256_hex: string = "";
    pub version: u32 = 1;
    pub method_get: bool = false;
    pub found: bool = false;

    pub static fn init(): PersistedQueryHttpMeta { return PersistedQueryHttpMeta{}; }

    pub fn withSha256Hex(*_, val: string): *PersistedQueryHttpMeta {
        _.sha256_hex = val;
        return _;
    }

    pub fn getSha256Hex(): string {
        return _.sha256_hex;
    }

    pub fn withVersion(*_, val: u32): *PersistedQueryHttpMeta {
        _.version = val;
        return _;
    }

    pub fn getVersion(): u32 {
        return _.version;
    }

    pub fn withMethodGet(*_, val: bool): *PersistedQueryHttpMeta {
        _.method_get = val;
        return _;
    }

    pub fn getMethodGet(): bool {
        return _.method_get;
    }

    pub fn withFound(*_, val: bool): *PersistedQueryHttpMeta {
        _.found = val;
        return _;
    }

    pub fn getFound(): bool {
        return _.found;
    }

    pub fn reset(*_) {
        _.sha256_hex = "";
        _.version = 1;
        _.method_get = false;
        _.found = false;
    }

    pub fn eql(other: PersistedQueryHttpMeta): bool {
        if (!std.mem.eql(u8, _.sha256_hex, other.sha256_hex)) { return false; }
        if (_.version != other.version) { return false; }
        if (_.method_get != other.method_get) { return false; }
        if (_.found != other.found) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"sha256_hex\":")?;
        appendEscapedJsonString(alloc, &out, _.sha256_hex)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        pushGqlU64(alloc, &out, _.version as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"method_get\":")?;
        out.appendSlice(alloc, if (_.method_get) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"found\":")?;
        out.appendSlice(alloc, if (_.found) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpCorsConfig {
    pub allow_origin: string = "*";
    pub allow_methods: string = "GET, POST, OPTIONS";
    pub allow_credentials: bool = false;
    pub max_age_secs: u64 = 3600;

    pub static fn init(): HttpCorsConfig { return HttpCorsConfig{}; }

    pub fn withAllowOrigin(*_, val: string): *HttpCorsConfig {
        _.allow_origin = val;
        return _;
    }

    pub fn getAllowOrigin(): string {
        return _.allow_origin;
    }

    pub fn withAllowMethods(*_, val: string): *HttpCorsConfig {
        _.allow_methods = val;
        return _;
    }

    pub fn getAllowMethods(): string {
        return _.allow_methods;
    }

    pub fn withAllowCredentials(*_, val: bool): *HttpCorsConfig {
        _.allow_credentials = val;
        return _;
    }

    pub fn getAllowCredentials(): bool {
        return _.allow_credentials;
    }

    pub fn withMaxAgeSecs(*_, val: u64): *HttpCorsConfig {
        _.max_age_secs = val;
        return _;
    }

    pub fn getMaxAgeSecs(): u64 {
        return _.max_age_secs;
    }

    pub fn reset(*_) {
        _.allow_origin = "*";
        _.allow_methods = "GET, POST, OPTIONS";
        _.allow_credentials = false;
        _.max_age_secs = 3600;
    }

    pub fn eql(other: HttpCorsConfig): bool {
        if (!std.mem.eql(u8, _.allow_origin, other.allow_origin)) { return false; }
        if (!std.mem.eql(u8, _.allow_methods, other.allow_methods)) { return false; }
        if (_.allow_credentials != other.allow_credentials) { return false; }
        if (_.max_age_secs != other.max_age_secs) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"allow_origin\":")?;
        appendEscapedJsonString(alloc, &out, _.allow_origin)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_methods\":")?;
        appendEscapedJsonString(alloc, &out, _.allow_methods)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_credentials\":")?;
        out.appendSlice(alloc, if (_.allow_credentials) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_age_secs\":")?;
        pushGqlU64(alloc, &out, _.max_age_secs as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

