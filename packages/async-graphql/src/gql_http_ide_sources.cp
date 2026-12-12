// GraphQL HTTP IDE Builders (GraphiQL, Playground, Altair, Apollo Sandbox) and HTTP Codec DTOs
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

pub struct GraphiQLV2Options {
    pub endpoint: string = "/graphql";
    pub subscription_endpoint: string = "";
    pub title: string = "GraphiQL";
    pub header_editor_enabled: bool = true;
    pub should_persist_headers: bool = false;
    pub credentials: string = "same-origin";

    pub static fn init(): GraphiQLV2Options { return GraphiQLV2Options{}; }

    pub fn withEndpoint(*_, val: string): *GraphiQLV2Options {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withSubscriptionEndpoint(*_, val: string): *GraphiQLV2Options {
        _.subscription_endpoint = val;
        return _;
    }

    pub fn getSubscriptionEndpoint(): string {
        return _.subscription_endpoint;
    }

    pub fn withTitle(*_, val: string): *GraphiQLV2Options {
        _.title = val;
        return _;
    }

    pub fn getTitle(): string {
        return _.title;
    }

    pub fn withHeaderEditorEnabled(*_, val: bool): *GraphiQLV2Options {
        _.header_editor_enabled = val;
        return _;
    }

    pub fn getHeaderEditorEnabled(): bool {
        return _.header_editor_enabled;
    }

    pub fn withShouldPersistHeaders(*_, val: bool): *GraphiQLV2Options {
        _.should_persist_headers = val;
        return _;
    }

    pub fn getShouldPersistHeaders(): bool {
        return _.should_persist_headers;
    }

    pub fn withCredentials(*_, val: string): *GraphiQLV2Options {
        _.credentials = val;
        return _;
    }

    pub fn getCredentials(): string {
        return _.credentials;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.subscription_endpoint = "";
        _.title = "GraphiQL";
        _.header_editor_enabled = true;
        _.should_persist_headers = false;
        _.credentials = "same-origin";
    }

    pub fn eql(other: GraphiQLV2Options): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.subscription_endpoint, other.subscription_endpoint)) { return false; }
        if (!std.mem.eql(u8, _.title, other.title)) { return false; }
        if (_.header_editor_enabled != other.header_editor_enabled) { return false; }
        if (_.should_persist_headers != other.should_persist_headers) { return false; }
        if (!std.mem.eql(u8, _.credentials, other.credentials)) { return false; }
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
        out.appendSlice(alloc, "\"header_editor_enabled\":")?;
        out.appendSlice(alloc, if (_.header_editor_enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"should_persist_headers\":")?;
        out.appendSlice(alloc, if (_.should_persist_headers) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"credentials\":")?;
        appendEscapedJsonString(alloc, &out, _.credentials)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ApolloSandboxOptions {
    pub endpoint: string = "/graphql";
    pub title: string = "Apollo Sandbox";
    pub include_cookies: bool = false;
    pub poll_schema: bool = true;

    pub static fn init(): ApolloSandboxOptions { return ApolloSandboxOptions{}; }

    pub fn withEndpoint(*_, val: string): *ApolloSandboxOptions {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withTitle(*_, val: string): *ApolloSandboxOptions {
        _.title = val;
        return _;
    }

    pub fn getTitle(): string {
        return _.title;
    }

    pub fn withIncludeCookies(*_, val: bool): *ApolloSandboxOptions {
        _.include_cookies = val;
        return _;
    }

    pub fn getIncludeCookies(): bool {
        return _.include_cookies;
    }

    pub fn withPollSchema(*_, val: bool): *ApolloSandboxOptions {
        _.poll_schema = val;
        return _;
    }

    pub fn getPollSchema(): bool {
        return _.poll_schema;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.title = "Apollo Sandbox";
        _.include_cookies = false;
        _.poll_schema = true;
    }

    pub fn eql(other: ApolloSandboxOptions): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.title, other.title)) { return false; }
        if (_.include_cookies != other.include_cookies) { return false; }
        if (_.poll_schema != other.poll_schema) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"title\":")?;
        appendEscapedJsonString(alloc, &out, _.title)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_cookies\":")?;
        out.appendSlice(alloc, if (_.include_cookies) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"poll_schema\":")?;
        out.appendSlice(alloc, if (_.poll_schema) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AltairIdeOptions {
    pub endpoint: string = "/graphql";
    pub subscription_endpoint: string = "";
    pub title: string = "Altair";
    pub initial_query: string = "";
    pub initial_variables: string = "{}";

    pub static fn init(): AltairIdeOptions { return AltairIdeOptions{}; }

    pub fn withEndpoint(*_, val: string): *AltairIdeOptions {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withSubscriptionEndpoint(*_, val: string): *AltairIdeOptions {
        _.subscription_endpoint = val;
        return _;
    }

    pub fn getSubscriptionEndpoint(): string {
        return _.subscription_endpoint;
    }

    pub fn withTitle(*_, val: string): *AltairIdeOptions {
        _.title = val;
        return _;
    }

    pub fn getTitle(): string {
        return _.title;
    }

    pub fn withInitialQuery(*_, val: string): *AltairIdeOptions {
        _.initial_query = val;
        return _;
    }

    pub fn getInitialQuery(): string {
        return _.initial_query;
    }

    pub fn withInitialVariables(*_, val: string): *AltairIdeOptions {
        _.initial_variables = val;
        return _;
    }

    pub fn getInitialVariables(): string {
        return _.initial_variables;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.subscription_endpoint = "";
        _.title = "Altair";
        _.initial_query = "";
        _.initial_variables = "{}";
    }

    pub fn eql(other: AltairIdeOptions): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.subscription_endpoint, other.subscription_endpoint)) { return false; }
        if (!std.mem.eql(u8, _.title, other.title)) { return false; }
        if (!std.mem.eql(u8, _.initial_query, other.initial_query)) { return false; }
        if (!std.mem.eql(u8, _.initial_variables, other.initial_variables)) { return false; }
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
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"initial_variables\":")?;
        appendEscapedJsonString(alloc, &out, _.initial_variables)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PlaygroundIdeOptions {
    pub endpoint: string = "/graphql";
    pub subscription_endpoint: string = "";
    pub title: string = "GraphQL Playground";
    pub theme_dark: bool = true;

    pub static fn init(): PlaygroundIdeOptions { return PlaygroundIdeOptions{}; }

    pub fn withEndpoint(*_, val: string): *PlaygroundIdeOptions {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withSubscriptionEndpoint(*_, val: string): *PlaygroundIdeOptions {
        _.subscription_endpoint = val;
        return _;
    }

    pub fn getSubscriptionEndpoint(): string {
        return _.subscription_endpoint;
    }

    pub fn withTitle(*_, val: string): *PlaygroundIdeOptions {
        _.title = val;
        return _;
    }

    pub fn getTitle(): string {
        return _.title;
    }

    pub fn withThemeDark(*_, val: bool): *PlaygroundIdeOptions {
        _.theme_dark = val;
        return _;
    }

    pub fn getThemeDark(): bool {
        return _.theme_dark;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.subscription_endpoint = "";
        _.title = "GraphQL Playground";
        _.theme_dark = true;
    }

    pub fn eql(other: PlaygroundIdeOptions): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.subscription_endpoint, other.subscription_endpoint)) { return false; }
        if (!std.mem.eql(u8, _.title, other.title)) { return false; }
        if (_.theme_dark != other.theme_dark) { return false; }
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
        out.appendSlice(alloc, "\"theme_dark\":")?;
        out.appendSlice(alloc, if (_.theme_dark) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpContentNegotiation {
    pub accept_header: string = "application/json";
    pub selected_media_type: string = "application/graphql-response+json";
    pub supports_incremental: bool = false;
    pub supports_sse: bool = false;

    pub static fn init(): HttpContentNegotiation { return HttpContentNegotiation{}; }

    pub fn withAcceptHeader(*_, val: string): *HttpContentNegotiation {
        _.accept_header = val;
        return _;
    }

    pub fn getAcceptHeader(): string {
        return _.accept_header;
    }

    pub fn withSelectedMediaType(*_, val: string): *HttpContentNegotiation {
        _.selected_media_type = val;
        return _;
    }

    pub fn getSelectedMediaType(): string {
        return _.selected_media_type;
    }

    pub fn withSupportsIncremental(*_, val: bool): *HttpContentNegotiation {
        _.supports_incremental = val;
        return _;
    }

    pub fn getSupportsIncremental(): bool {
        return _.supports_incremental;
    }

    pub fn withSupportsSse(*_, val: bool): *HttpContentNegotiation {
        _.supports_sse = val;
        return _;
    }

    pub fn getSupportsSse(): bool {
        return _.supports_sse;
    }

    pub fn reset(*_) {
        _.accept_header = "application/json";
        _.selected_media_type = "application/graphql-response+json";
        _.supports_incremental = false;
        _.supports_sse = false;
    }

    pub fn eql(other: HttpContentNegotiation): bool {
        if (!std.mem.eql(u8, _.accept_header, other.accept_header)) { return false; }
        if (!std.mem.eql(u8, _.selected_media_type, other.selected_media_type)) { return false; }
        if (_.supports_incremental != other.supports_incremental) { return false; }
        if (_.supports_sse != other.supports_sse) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"accept_header\":")?;
        appendEscapedJsonString(alloc, &out, _.accept_header)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"selected_media_type\":")?;
        appendEscapedJsonString(alloc, &out, _.selected_media_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"supports_incremental\":")?;
        out.appendSlice(alloc, if (_.supports_incremental) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"supports_sse\":")?;
        out.appendSlice(alloc, if (_.supports_sse) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpQueryStringRequest {
    pub query: string = "";
    pub operation_name: string = "";
    pub variables_json: string = "";
    pub extensions_json: string = "";
    pub is_mutation_blocked: bool = false;

    pub static fn init(): HttpQueryStringRequest { return HttpQueryStringRequest{}; }

    pub fn withQuery(*_, val: string): *HttpQueryStringRequest {
        _.query = val;
        return _;
    }

    pub fn getQuery(): string {
        return _.query;
    }

    pub fn withOperationName(*_, val: string): *HttpQueryStringRequest {
        _.operation_name = val;
        return _;
    }

    pub fn getOperationName(): string {
        return _.operation_name;
    }

    pub fn withVariablesJson(*_, val: string): *HttpQueryStringRequest {
        _.variables_json = val;
        return _;
    }

    pub fn getVariablesJson(): string {
        return _.variables_json;
    }

    pub fn withExtensionsJson(*_, val: string): *HttpQueryStringRequest {
        _.extensions_json = val;
        return _;
    }

    pub fn getExtensionsJson(): string {
        return _.extensions_json;
    }

    pub fn withIsMutationBlocked(*_, val: bool): *HttpQueryStringRequest {
        _.is_mutation_blocked = val;
        return _;
    }

    pub fn getIsMutationBlocked(): bool {
        return _.is_mutation_blocked;
    }

    pub fn reset(*_) {
        _.query = "";
        _.operation_name = "";
        _.variables_json = "";
        _.extensions_json = "";
        _.is_mutation_blocked = false;
    }

    pub fn eql(other: HttpQueryStringRequest): bool {
        if (!std.mem.eql(u8, _.query, other.query)) { return false; }
        if (!std.mem.eql(u8, _.operation_name, other.operation_name)) { return false; }
        if (!std.mem.eql(u8, _.variables_json, other.variables_json)) { return false; }
        if (!std.mem.eql(u8, _.extensions_json, other.extensions_json)) { return false; }
        if (_.is_mutation_blocked != other.is_mutation_blocked) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"query\":")?;
        appendEscapedJsonString(alloc, &out, _.query)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"operation_name\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"variables_json\":")?;
        appendEscapedJsonString(alloc, &out, _.variables_json)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"extensions_json\":")?;
        appendEscapedJsonString(alloc, &out, _.extensions_json)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_mutation_blocked\":")?;
        out.appendSlice(alloc, if (_.is_mutation_blocked) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MultipartMapEntry {
    pub part_name: string = "0";
    pub variable_path: string = "variables.file";
    pub filename: string = "";
    pub content_type: string = "application/octet-stream";
    pub byte_size: usize = 0;

    pub static fn init(): MultipartMapEntry { return MultipartMapEntry{}; }

    pub fn withPartName(*_, val: string): *MultipartMapEntry {
        _.part_name = val;
        return _;
    }

    pub fn getPartName(): string {
        return _.part_name;
    }

    pub fn withVariablePath(*_, val: string): *MultipartMapEntry {
        _.variable_path = val;
        return _;
    }

    pub fn getVariablePath(): string {
        return _.variable_path;
    }

    pub fn withFilename(*_, val: string): *MultipartMapEntry {
        _.filename = val;
        return _;
    }

    pub fn getFilename(): string {
        return _.filename;
    }

    pub fn withContentType(*_, val: string): *MultipartMapEntry {
        _.content_type = val;
        return _;
    }

    pub fn getContentType(): string {
        return _.content_type;
    }

    pub fn withByteSize(*_, val: usize): *MultipartMapEntry {
        _.byte_size = val;
        return _;
    }

    pub fn getByteSize(): usize {
        return _.byte_size;
    }

    pub fn reset(*_) {
        _.part_name = "0";
        _.variable_path = "variables.file";
        _.filename = "";
        _.content_type = "application/octet-stream";
        _.byte_size = 0;
    }

    pub fn eql(other: MultipartMapEntry): bool {
        if (!std.mem.eql(u8, _.part_name, other.part_name)) { return false; }
        if (!std.mem.eql(u8, _.variable_path, other.variable_path)) { return false; }
        if (!std.mem.eql(u8, _.filename, other.filename)) { return false; }
        if (!std.mem.eql(u8, _.content_type, other.content_type)) { return false; }
        if (_.byte_size != other.byte_size) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"part_name\":")?;
        appendEscapedJsonString(alloc, &out, _.part_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"variable_path\":")?;
        appendEscapedJsonString(alloc, &out, _.variable_path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"filename\":")?;
        appendEscapedJsonString(alloc, &out, _.filename)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"content_type\":")?;
        appendEscapedJsonString(alloc, &out, _.content_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"byte_size\":")?;
        pushGqlU64(alloc, &out, _.byte_size as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpResponseHeaderSet {
    pub content_type: string = "application/json";
    pub cache_control: string = "no-store";
    pub vary: string = "Accept";
    pub content_length: usize = 0;

    pub static fn init(): HttpResponseHeaderSet { return HttpResponseHeaderSet{}; }

    pub fn withContentType(*_, val: string): *HttpResponseHeaderSet {
        _.content_type = val;
        return _;
    }

    pub fn getContentType(): string {
        return _.content_type;
    }

    pub fn withCacheControl(*_, val: string): *HttpResponseHeaderSet {
        _.cache_control = val;
        return _;
    }

    pub fn getCacheControl(): string {
        return _.cache_control;
    }

    pub fn withVary(*_, val: string): *HttpResponseHeaderSet {
        _.vary = val;
        return _;
    }

    pub fn getVary(): string {
        return _.vary;
    }

    pub fn withContentLength(*_, val: usize): *HttpResponseHeaderSet {
        _.content_length = val;
        return _;
    }

    pub fn getContentLength(): usize {
        return _.content_length;
    }

    pub fn reset(*_) {
        _.content_type = "application/json";
        _.cache_control = "no-store";
        _.vary = "Accept";
        _.content_length = 0;
    }

    pub fn eql(other: HttpResponseHeaderSet): bool {
        if (!std.mem.eql(u8, _.content_type, other.content_type)) { return false; }
        if (!std.mem.eql(u8, _.cache_control, other.cache_control)) { return false; }
        if (!std.mem.eql(u8, _.vary, other.vary)) { return false; }
        if (_.content_length != other.content_length) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"content_type\":")?;
        appendEscapedJsonString(alloc, &out, _.content_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_control\":")?;
        appendEscapedJsonString(alloc, &out, _.cache_control)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"vary\":")?;
        appendEscapedJsonString(alloc, &out, _.vary)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"content_length\":")?;
        pushGqlU64(alloc, &out, _.content_length as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpBatchEnvelope {
    pub request_count: usize = 0;
    pub max_batch_size: usize = 32;
    pub parallel_exec: bool = true;
    pub rejected_too_large: bool = false;

    pub static fn init(): HttpBatchEnvelope { return HttpBatchEnvelope{}; }

    pub fn withRequestCount(*_, val: usize): *HttpBatchEnvelope {
        _.request_count = val;
        return _;
    }

    pub fn getRequestCount(): usize {
        return _.request_count;
    }

    pub fn withMaxBatchSize(*_, val: usize): *HttpBatchEnvelope {
        _.max_batch_size = val;
        return _;
    }

    pub fn getMaxBatchSize(): usize {
        return _.max_batch_size;
    }

    pub fn withParallelExec(*_, val: bool): *HttpBatchEnvelope {
        _.parallel_exec = val;
        return _;
    }

    pub fn getParallelExec(): bool {
        return _.parallel_exec;
    }

    pub fn withRejectedTooLarge(*_, val: bool): *HttpBatchEnvelope {
        _.rejected_too_large = val;
        return _;
    }

    pub fn getRejectedTooLarge(): bool {
        return _.rejected_too_large;
    }

    pub fn reset(*_) {
        _.request_count = 0;
        _.max_batch_size = 32;
        _.parallel_exec = true;
        _.rejected_too_large = false;
    }

    pub fn eql(other: HttpBatchEnvelope): bool {
        if (_.request_count != other.request_count) { return false; }
        if (_.max_batch_size != other.max_batch_size) { return false; }
        if (_.parallel_exec != other.parallel_exec) { return false; }
        if (_.rejected_too_large != other.rejected_too_large) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"request_count\":")?;
        pushGqlU64(alloc, &out, _.request_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_batch_size\":")?;
        pushGqlU64(alloc, &out, _.max_batch_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parallel_exec\":")?;
        out.appendSlice(alloc, if (_.parallel_exec) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"rejected_too_large\":")?;
        out.appendSlice(alloc, if (_.rejected_too_large) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SseFrameEncoderMeta {
    pub event_type: string = "next";
    pub payload_bytes: usize = 0;
    pub event_id: u64 = 0;
    pub flushed: bool = true;

    pub static fn init(): SseFrameEncoderMeta { return SseFrameEncoderMeta{}; }

    pub fn withEventType(*_, val: string): *SseFrameEncoderMeta {
        _.event_type = val;
        return _;
    }

    pub fn getEventType(): string {
        return _.event_type;
    }

    pub fn withPayloadBytes(*_, val: usize): *SseFrameEncoderMeta {
        _.payload_bytes = val;
        return _;
    }

    pub fn getPayloadBytes(): usize {
        return _.payload_bytes;
    }

    pub fn withEventId(*_, val: u64): *SseFrameEncoderMeta {
        _.event_id = val;
        return _;
    }

    pub fn getEventId(): u64 {
        return _.event_id;
    }

    pub fn withFlushed(*_, val: bool): *SseFrameEncoderMeta {
        _.flushed = val;
        return _;
    }

    pub fn getFlushed(): bool {
        return _.flushed;
    }

    pub fn reset(*_) {
        _.event_type = "next";
        _.payload_bytes = 0;
        _.event_id = 0;
        _.flushed = true;
    }

    pub fn eql(other: SseFrameEncoderMeta): bool {
        if (!std.mem.eql(u8, _.event_type, other.event_type)) { return false; }
        if (_.payload_bytes != other.payload_bytes) { return false; }
        if (_.event_id != other.event_id) { return false; }
        if (_.flushed != other.flushed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"event_type\":")?;
        appendEscapedJsonString(alloc, &out, _.event_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"payload_bytes\":")?;
        pushGqlU64(alloc, &out, _.payload_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"event_id\":")?;
        pushGqlU64(alloc, &out, _.event_id as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"flushed\":")?;
        out.appendSlice(alloc, if (_.flushed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpRateLimitMeta {
    pub client_ip: string = "";
    pub window_secs: u64 = 60;
    pub remaining: u64 = 100;
    pub exceeded: bool = false;

    pub static fn init(): HttpRateLimitMeta { return HttpRateLimitMeta{}; }

    pub fn withClientIp(*_, val: string): *HttpRateLimitMeta {
        _.client_ip = val;
        return _;
    }

    pub fn getClientIp(): string {
        return _.client_ip;
    }

    pub fn withWindowSecs(*_, val: u64): *HttpRateLimitMeta {
        _.window_secs = val;
        return _;
    }

    pub fn getWindowSecs(): u64 {
        return _.window_secs;
    }

    pub fn withRemaining(*_, val: u64): *HttpRateLimitMeta {
        _.remaining = val;
        return _;
    }

    pub fn getRemaining(): u64 {
        return _.remaining;
    }

    pub fn withExceeded(*_, val: bool): *HttpRateLimitMeta {
        _.exceeded = val;
        return _;
    }

    pub fn getExceeded(): bool {
        return _.exceeded;
    }

    pub fn reset(*_) {
        _.client_ip = "";
        _.window_secs = 60;
        _.remaining = 100;
        _.exceeded = false;
    }

    pub fn eql(other: HttpRateLimitMeta): bool {
        if (!std.mem.eql(u8, _.client_ip, other.client_ip)) { return false; }
        if (_.window_secs != other.window_secs) { return false; }
        if (_.remaining != other.remaining) { return false; }
        if (_.exceeded != other.exceeded) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"client_ip\":")?;
        appendEscapedJsonString(alloc, &out, _.client_ip)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"window_secs\":")?;
        pushGqlU64(alloc, &out, _.window_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"remaining\":")?;
        pushGqlU64(alloc, &out, _.remaining as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exceeded\":")?;
        out.appendSlice(alloc, if (_.exceeded) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpCompressionMeta {
    pub encoding: string = "gzip";
    pub raw_bytes: usize = 0;
    pub compressed_bytes: usize = 0;
    pub applied: bool = false;

    pub static fn init(): HttpCompressionMeta { return HttpCompressionMeta{}; }

    pub fn withEncoding(*_, val: string): *HttpCompressionMeta {
        _.encoding = val;
        return _;
    }

    pub fn getEncoding(): string {
        return _.encoding;
    }

    pub fn withRawBytes(*_, val: usize): *HttpCompressionMeta {
        _.raw_bytes = val;
        return _;
    }

    pub fn getRawBytes(): usize {
        return _.raw_bytes;
    }

    pub fn withCompressedBytes(*_, val: usize): *HttpCompressionMeta {
        _.compressed_bytes = val;
        return _;
    }

    pub fn getCompressedBytes(): usize {
        return _.compressed_bytes;
    }

    pub fn withApplied(*_, val: bool): *HttpCompressionMeta {
        _.applied = val;
        return _;
    }

    pub fn getApplied(): bool {
        return _.applied;
    }

    pub fn reset(*_) {
        _.encoding = "gzip";
        _.raw_bytes = 0;
        _.compressed_bytes = 0;
        _.applied = false;
    }

    pub fn eql(other: HttpCompressionMeta): bool {
        if (!std.mem.eql(u8, _.encoding, other.encoding)) { return false; }
        if (_.raw_bytes != other.raw_bytes) { return false; }
        if (_.compressed_bytes != other.compressed_bytes) { return false; }
        if (_.applied != other.applied) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"encoding\":")?;
        appendEscapedJsonString(alloc, &out, _.encoding)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"raw_bytes\":")?;
        pushGqlU64(alloc, &out, _.raw_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"compressed_bytes\":")?;
        pushGqlU64(alloc, &out, _.compressed_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"applied\":")?;
        out.appendSlice(alloc, if (_.applied) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpAuthHeaderMeta {
    pub scheme: string = "Bearer";
    pub present: bool = false;
    pub validated: bool = false;
    pub subject: string = "";

    pub static fn init(): HttpAuthHeaderMeta { return HttpAuthHeaderMeta{}; }

    pub fn withScheme(*_, val: string): *HttpAuthHeaderMeta {
        _.scheme = val;
        return _;
    }

    pub fn getScheme(): string {
        return _.scheme;
    }

    pub fn withPresent(*_, val: bool): *HttpAuthHeaderMeta {
        _.present = val;
        return _;
    }

    pub fn getPresent(): bool {
        return _.present;
    }

    pub fn withValidated(*_, val: bool): *HttpAuthHeaderMeta {
        _.validated = val;
        return _;
    }

    pub fn getValidated(): bool {
        return _.validated;
    }

    pub fn withSubject(*_, val: string): *HttpAuthHeaderMeta {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn reset(*_) {
        _.scheme = "Bearer";
        _.present = false;
        _.validated = false;
        _.subject = "";
    }

    pub fn eql(other: HttpAuthHeaderMeta): bool {
        if (!std.mem.eql(u8, _.scheme, other.scheme)) { return false; }
        if (_.present != other.present) { return false; }
        if (_.validated != other.validated) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"scheme\":")?;
        appendEscapedJsonString(alloc, &out, _.scheme)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"present\":")?;
        out.appendSlice(alloc, if (_.present) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"validated\":")?;
        out.appendSlice(alloc, if (_.validated) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject\":")?;
        appendEscapedJsonString(alloc, &out, _.subject)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpRequestTraceMeta {
    pub request_id: string = "";
    pub traceparent: string = "";
    pub remote_addr: string = "";
    pub latency_us: u64 = 0;

    pub static fn init(): HttpRequestTraceMeta { return HttpRequestTraceMeta{}; }

    pub fn withRequestId(*_, val: string): *HttpRequestTraceMeta {
        _.request_id = val;
        return _;
    }

    pub fn getRequestId(): string {
        return _.request_id;
    }

    pub fn withTraceparent(*_, val: string): *HttpRequestTraceMeta {
        _.traceparent = val;
        return _;
    }

    pub fn getTraceparent(): string {
        return _.traceparent;
    }

    pub fn withRemoteAddr(*_, val: string): *HttpRequestTraceMeta {
        _.remote_addr = val;
        return _;
    }

    pub fn getRemoteAddr(): string {
        return _.remote_addr;
    }

    pub fn withLatencyUs(*_, val: u64): *HttpRequestTraceMeta {
        _.latency_us = val;
        return _;
    }

    pub fn getLatencyUs(): u64 {
        return _.latency_us;
    }

    pub fn reset(*_) {
        _.request_id = "";
        _.traceparent = "";
        _.remote_addr = "";
        _.latency_us = 0;
    }

    pub fn eql(other: HttpRequestTraceMeta): bool {
        if (!std.mem.eql(u8, _.request_id, other.request_id)) { return false; }
        if (!std.mem.eql(u8, _.traceparent, other.traceparent)) { return false; }
        if (!std.mem.eql(u8, _.remote_addr, other.remote_addr)) { return false; }
        if (_.latency_us != other.latency_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"request_id\":")?;
        appendEscapedJsonString(alloc, &out, _.request_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"traceparent\":")?;
        appendEscapedJsonString(alloc, &out, _.traceparent)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"remote_addr\":")?;
        appendEscapedJsonString(alloc, &out, _.remote_addr)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"latency_us\":")?;
        pushGqlU64(alloc, &out, _.latency_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpWebhookCallback {
    pub url: string = "";
    pub method: string = "POST";
    pub timeout_ms: u64 = 5000;
    pub retries: usize = 3;

    pub static fn init(): HttpWebhookCallback { return HttpWebhookCallback{}; }

    pub fn withUrl(*_, val: string): *HttpWebhookCallback {
        _.url = val;
        return _;
    }

    pub fn getUrl(): string {
        return _.url;
    }

    pub fn withMethod(*_, val: string): *HttpWebhookCallback {
        _.method = val;
        return _;
    }

    pub fn getMethod(): string {
        return _.method;
    }

    pub fn withTimeoutMs(*_, val: u64): *HttpWebhookCallback {
        _.timeout_ms = val;
        return _;
    }

    pub fn getTimeoutMs(): u64 {
        return _.timeout_ms;
    }

    pub fn withRetries(*_, val: usize): *HttpWebhookCallback {
        _.retries = val;
        return _;
    }

    pub fn getRetries(): usize {
        return _.retries;
    }

    pub fn reset(*_) {
        _.url = "";
        _.method = "POST";
        _.timeout_ms = 5000;
        _.retries = 3;
    }

    pub fn eql(other: HttpWebhookCallback): bool {
        if (!std.mem.eql(u8, _.url, other.url)) { return false; }
        if (!std.mem.eql(u8, _.method, other.method)) { return false; }
        if (_.timeout_ms != other.timeout_ms) { return false; }
        if (_.retries != other.retries) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"url\":")?;
        appendEscapedJsonString(alloc, &out, _.url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"method\":")?;
        appendEscapedJsonString(alloc, &out, _.method)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timeout_ms\":")?;
        pushGqlU64(alloc, &out, _.timeout_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"retries\":")?;
        pushGqlU64(alloc, &out, _.retries as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpUploadSecurityCheck {
    pub max_file_bytes: usize = 10485760;
    pub allowed_mime: string = "*/*";
    pub passed: bool = true;
    pub reject_reason: string = "";

    pub static fn init(): HttpUploadSecurityCheck { return HttpUploadSecurityCheck{}; }

    pub fn withMaxFileBytes(*_, val: usize): *HttpUploadSecurityCheck {
        _.max_file_bytes = val;
        return _;
    }

    pub fn getMaxFileBytes(): usize {
        return _.max_file_bytes;
    }

    pub fn withAllowedMime(*_, val: string): *HttpUploadSecurityCheck {
        _.allowed_mime = val;
        return _;
    }

    pub fn getAllowedMime(): string {
        return _.allowed_mime;
    }

    pub fn withPassed(*_, val: bool): *HttpUploadSecurityCheck {
        _.passed = val;
        return _;
    }

    pub fn getPassed(): bool {
        return _.passed;
    }

    pub fn withRejectReason(*_, val: string): *HttpUploadSecurityCheck {
        _.reject_reason = val;
        return _;
    }

    pub fn getRejectReason(): string {
        return _.reject_reason;
    }

    pub fn reset(*_) {
        _.max_file_bytes = 10485760;
        _.allowed_mime = "*/*";
        _.passed = true;
        _.reject_reason = "";
    }

    pub fn eql(other: HttpUploadSecurityCheck): bool {
        if (_.max_file_bytes != other.max_file_bytes) { return false; }
        if (!std.mem.eql(u8, _.allowed_mime, other.allowed_mime)) { return false; }
        if (_.passed != other.passed) { return false; }
        if (!std.mem.eql(u8, _.reject_reason, other.reject_reason)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_file_bytes\":")?;
        pushGqlU64(alloc, &out, _.max_file_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allowed_mime\":")?;
        appendEscapedJsonString(alloc, &out, _.allowed_mime)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"passed\":")?;
        out.appendSlice(alloc, if (_.passed) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reject_reason\":")?;
        appendEscapedJsonString(alloc, &out, _.reject_reason)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

