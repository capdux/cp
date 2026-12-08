// AI SDK Error hierarchy (1:1 port of ai@7.1.1 src/error/* and @ai-sdk/provider errors).
// Provides structured error types, constructors, type guards, retryability checks,
// and diagnostic formatting for all AI SDK operations.

import { strEq } from "cap:ascii";
const std = @import("std");

pub const AI_ERROR_MARKER_PREFIX: string = "vercel.ai.error";

pub enum AIErrorKind {
    AISDKError,
    APICallError,
    DownloadError,
    EmptyResponseBodyError,
    InvalidArgumentError,
    InvalidDataContentError,
    InvalidMessageRoleError,
    InvalidPromptError,
    InvalidResponseDataError,
    InvalidToolInputError,
    JSONParseError,
    LoadAPIKeyError,
    LoadSettingError,
    MessageConversionError,
    NoContentGeneratedError,
    NoImageGeneratedError,
    NoObjectGeneratedError,
    NoOutputGeneratedError,
    NoSpeechGeneratedError,
    NoSuchModelError,
    NoSuchProviderError,
    NoSuchToolError,
    NoTranscriptGeneratedError,
    NoVideoGeneratedError,
    RetryError,
    ToolCallRepairError,
    TooManyEmbeddingValuesForCallError,
    TypeValidationError,
    UnsupportedFunctionalityError,
    UnsupportedModelVersionError,
    AbortError,
    TimeoutError,
}

pub enum RetryErrorReason {
    MaxRetriesExceeded,
    ErrorNotRetryable,
    Abort,
}

pub enum ModelTypeKind {
    LanguageModel,
    TextEmbeddingModel,
    EmbeddingModel,
    ImageModel,
    SpeechModel,
    TranscriptionModel,
    VideoModel,
    RerankingModel,
    Unknown,
}

pub struct ErrorHeader {
    name: string,
    value: string,
}

pub struct ErrorResponseSummary {
    id: string = "",
    timestamp_ms: i64 = 0,
    model_id: string = "",
    status_code: u16 = 0,
}

pub struct ErrorUsageSummary {
    input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    total_tokens: u64 = 0,
}

pub struct AIError {
    kind: AIErrorKind = .AISDKError,
    name: string = "AI_SDKError",
    message: string = "",
    cause_message: string = "",
    url: string = "",
    request_body: string = "",
    status_code: u16? = null,
    response_headers: []const ErrorHeader = [],
    response_body: string = "",
    is_retryable: bool = false,
    data: string = "",
    parameter_name: string = "",
    value_repr: string = "",
    text: string = "",
    prompt_repr: string = "",
    model_id: string = "",
    model_type: ModelTypeKind = .Unknown,
    provider_id: string = "",
    available_providers: []const string = [],
    tool_name: string = "",
    available_tools: []const string = [],
    tool_input: string = "",
    functionality: string = "",
    expected_version: string = "",
    actual_version: string = "",
    max_embeddings_per_call: usize = 0,
    values_count: usize = 0,
    retry_reason: RetryErrorReason = .MaxRetriesExceeded,
    attempts_count: usize = 0,
    last_error_message: string = "",
    finish_reason: string = "",
    response_summary: ErrorResponseSummary? = null,
    usage_summary: ErrorUsageSummary? = null,
    original_error_message: string = "",
    repair_error_message: string = "",
    env_var_name: string = "",
    setting_name: string = "",
    role: string = "",

    pub fn isKind(target: AIErrorKind): bool {
        return _.kind == target;
    }

    pub fn errorMarker(): string {
        return errorKindMarker(_.kind);
    }

    pub fn hasStatusCode(): bool {
        return _.status_code != null;
    }

    pub fn getStatusCode(): u16 {
        if (code := _.status_code) {
            return code;
        }
        return 0;
    }

    pub fn isClientError(): bool {
        if (code := _.status_code) {
            return code >= 400 && code < 500;
        }
        return false;
    }

    pub fn isServerError(): bool {
        if (code := _.status_code) {
            return code >= 500 && code < 600;
        }
        return false;
    }

    pub fn isRateLimited(): bool {
        if (code := _.status_code) {
            return code == 429;
        }
        return false;
    }

    pub fn isAuthError(): bool {
        if (code := _.status_code) {
            return code == 401 || code == 403;
        }
        return _.kind == .LoadAPIKeyError;
    }

    pub fn isNetworkOrTransient(): bool {
        if (_.is_retryable) return true;
        if (code := _.status_code) {
            return code == 408 || code == 409 || code == 429 || code >= 500;
        }
        return _.kind == .TimeoutError;
    }

    pub fn getResponseHeader(header_name: string): string? {
        for (h of _.response_headers) {
            if (asciiEqlIgnoreCase(h.name, header_name)) {
                return h.value;
            }
        }
        return null;
    }

    pub fn formatShort(allocator: std.mem.Allocator): string! {
        if (_.cause_message.len > 0) {
            return try std.fmt.allocPrint(allocator, "{s}: {s} (cause: {s})", .{
                _.name,
                _.message,
                _.cause_message,
            });
        }
        return try std.fmt.allocPrint(allocator, "{s}: {s}", .{ _.name, _.message });
    }

    pub fn formatDetailed(allocator: std.mem.Allocator): string! {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        try buf.appendSlice(allocator, _.name);
        try buf.appendSlice(allocator, ": ");
        try buf.appendSlice(allocator, _.message);

        if (_.cause_message.len > 0) {
            try buf.appendSlice(allocator, "\n  cause: ");
            try buf.appendSlice(allocator, _.cause_message);
        }
        if (code := _.status_code) {
            let line = try std.fmt.allocPrint(allocator, "\n  statusCode: {d}", .{code});
            defer allocator.free(line);
            try buf.appendSlice(allocator, line);
        }
        if (_.url.len > 0) {
            try buf.appendSlice(allocator, "\n  url: ");
            try buf.appendSlice(allocator, _.url);
        }
        if (_.provider_id.len > 0) {
            try buf.appendSlice(allocator, "\n  providerId: ");
            try buf.appendSlice(allocator, _.provider_id);
        }
        if (_.model_id.len > 0) {
            try buf.appendSlice(allocator, "\n  modelId: ");
            try buf.appendSlice(allocator, _.model_id);
        }
        if (_.tool_name.len > 0) {
            try buf.appendSlice(allocator, "\n  toolName: ");
            try buf.appendSlice(allocator, _.tool_name);
        }
        if (_.parameter_name.len > 0) {
            try buf.appendSlice(allocator, "\n  parameter: ");
            try buf.appendSlice(allocator, _.parameter_name);
        }
        if (_.functionality.len > 0) {
            try buf.appendSlice(allocator, "\n  functionality: ");
            try buf.appendSlice(allocator, _.functionality);
        }
        if (_.attempts_count > 0) {
            let line = try std.fmt.allocPrint(allocator, "\n  attempts: {d} ({s})", .{
                _.attempts_count,
                retryReasonName(_.retry_reason),
            });
            defer allocator.free(line);
            try buf.appendSlice(allocator, line);
        }
        if (_.response_body.len > 0) {
            let preview_len = if (_.response_body.len > 256) 256 else _.response_body.len;
            try buf.appendSlice(allocator, "\n  responseBody: ");
            try buf.appendSlice(allocator, _.response_body[0..preview_len]);
            if (_.response_body.len > 256) {
                try buf.appendSlice(allocator, "...");
            }
        }
        return try buf.toOwnedSlice(allocator);
    }

    pub fn toJson(allocator: std.mem.Allocator): string! {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        try buf.appendSlice(allocator, "{\"name\":");
        try appendJsonEscaped(allocator, &buf, _.name);
        try buf.appendSlice(allocator, ",\"marker\":");
        try appendJsonEscaped(allocator, &buf, _.errorMarker());
        try buf.appendSlice(allocator, ",\"message\":");
        try appendJsonEscaped(allocator, &buf, _.message);
        try buf.appendSlice(allocator, ",\"isRetryable\":");
        try buf.appendSlice(allocator, if (_.is_retryable) "true" else "false");
        if (code := _.status_code) {
            let s = try std.fmt.allocPrint(allocator, ",\"statusCode\":{d}", .{code});
            defer allocator.free(s);
            try buf.appendSlice(allocator, s);
        }
        if (_.url.len > 0) {
            try buf.appendSlice(allocator, ",\"url\":");
            try appendJsonEscaped(allocator, &buf, _.url);
        }
        if (_.cause_message.len > 0) {
            try buf.appendSlice(allocator, ",\"cause\":");
            try appendJsonEscaped(allocator, &buf, _.cause_message);
        }
        if (_.model_id.len > 0) {
            try buf.appendSlice(allocator, ",\"modelId\":");
            try appendJsonEscaped(allocator, &buf, _.model_id);
        }
        if (_.provider_id.len > 0) {
            try buf.appendSlice(allocator, ",\"providerId\":");
            try appendJsonEscaped(allocator, &buf, _.provider_id);
        }
        if (_.tool_name.len > 0) {
            try buf.appendSlice(allocator, ",\"toolName\":");
            try appendJsonEscaped(allocator, &buf, _.tool_name);
        }
        try buf.append(allocator, '}');
        return try buf.toOwnedSlice(allocator);
    }
}

pub struct AIErrorChain {
    errors: std.ArrayListUnmanaged(AIError) = std.ArrayListUnmanaged(AIError).empty,

    pub static fn init(): AIErrorChain {
        return AIErrorChain{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.errors.deinit(allocator);
    }

    pub fn push(*_, allocator: std.mem.Allocator, e: AIError)! {
        try _.errors.append(allocator, e);
    }

    pub fn len(): usize {
        return _.errors.items.len;
    }

    pub fn isEmpty(): bool {
        return _.errors.items.len == 0;
    }

    pub fn last(): AIError? {
        if (_.errors.items.len == 0) return null;
        return _.errors.items[_.errors.items.len - 1];
    }

    pub fn first(): AIError? {
        if (_.errors.items.len == 0) return null;
        return _.errors.items[0];
    }

    pub fn items(): []const AIError {
        return _.errors.items;
    }

    pub fn formatSummary(allocator: std.mem.Allocator): string! {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        let header = try std.fmt.allocPrint(allocator, "AIErrorChain ({d} error(s)):", .{_.errors.items.len});
        defer allocator.free(header);
        try buf.appendSlice(allocator, header);
        let idx: usize = 0;
        while (idx < _.errors.items.len) {
            let e = _.errors.items[idx];
            let short = try e.formatShort(allocator);
            defer allocator.free(short);
            let line = try std.fmt.allocPrint(allocator, "\n  [{d}] {s}", .{ idx + 1, short });
            defer allocator.free(line);
            try buf.appendSlice(allocator, line);
            idx += 1;
        }
        return try buf.toOwnedSlice(allocator);
    }
}

pub fn errorKindName(kind: AIErrorKind): string {
    switch (kind) {
        .AISDKError => return "AI_SDKError",
        .APICallError => return "AI_APICallError",
        .DownloadError => return "AI_DownloadError",
        .EmptyResponseBodyError => return "AI_EmptyResponseBodyError",
        .InvalidArgumentError => return "AI_InvalidArgumentError",
        .InvalidDataContentError => return "AI_InvalidDataContentError",
        .InvalidMessageRoleError => return "AI_InvalidMessageRoleError",
        .InvalidPromptError => return "AI_InvalidPromptError",
        .InvalidResponseDataError => return "AI_InvalidResponseDataError",
        .InvalidToolInputError => return "AI_InvalidToolInputError",
        .JSONParseError => return "AI_JSONParseError",
        .LoadAPIKeyError => return "AI_LoadAPIKeyError",
        .LoadSettingError => return "AI_LoadSettingError",
        .MessageConversionError => return "AI_MessageConversionError",
        .NoContentGeneratedError => return "AI_NoContentGeneratedError",
        .NoImageGeneratedError => return "AI_NoImageGeneratedError",
        .NoObjectGeneratedError => return "AI_NoObjectGeneratedError",
        .NoOutputGeneratedError => return "AI_NoOutputGeneratedError",
        .NoSpeechGeneratedError => return "AI_NoSpeechGeneratedError",
        .NoSuchModelError => return "AI_NoSuchModelError",
        .NoSuchProviderError => return "AI_NoSuchProviderError",
        .NoSuchToolError => return "AI_NoSuchToolError",
        .NoTranscriptGeneratedError => return "AI_NoTranscriptGeneratedError",
        .NoVideoGeneratedError => return "AI_NoVideoGeneratedError",
        .RetryError => return "AI_RetryError",
        .ToolCallRepairError => return "AI_ToolCallRepairError",
        .TooManyEmbeddingValuesForCallError => return "AI_TooManyEmbeddingValuesForCallError",
        .TypeValidationError => return "AI_TypeValidationError",
        .UnsupportedFunctionalityError => return "AI_UnsupportedFunctionalityError",
        .UnsupportedModelVersionError => return "AI_UnsupportedModelVersionError",
        .AbortError => return "AI_AbortError",
        .TimeoutError => return "AI_TimeoutError",
    }
}

pub fn errorKindMarker(kind: AIErrorKind): string {
    switch (kind) {
        .AISDKError => return "vercel.ai.error",
        .APICallError => return "vercel.ai.error.AI_APICallError",
        .DownloadError => return "vercel.ai.error.AI_DownloadError",
        .EmptyResponseBodyError => return "vercel.ai.error.AI_EmptyResponseBodyError",
        .InvalidArgumentError => return "vercel.ai.error.AI_InvalidArgumentError",
        .InvalidDataContentError => return "vercel.ai.error.AI_InvalidDataContentError",
        .InvalidMessageRoleError => return "vercel.ai.error.AI_InvalidMessageRoleError",
        .InvalidPromptError => return "vercel.ai.error.AI_InvalidPromptError",
        .InvalidResponseDataError => return "vercel.ai.error.AI_InvalidResponseDataError",
        .InvalidToolInputError => return "vercel.ai.error.AI_InvalidToolInputError",
        .JSONParseError => return "vercel.ai.error.AI_JSONParseError",
        .LoadAPIKeyError => return "vercel.ai.error.AI_LoadAPIKeyError",
        .LoadSettingError => return "vercel.ai.error.AI_LoadSettingError",
        .MessageConversionError => return "vercel.ai.error.AI_MessageConversionError",
        .NoContentGeneratedError => return "vercel.ai.error.AI_NoContentGeneratedError",
        .NoImageGeneratedError => return "vercel.ai.error.AI_NoImageGeneratedError",
        .NoObjectGeneratedError => return "vercel.ai.error.AI_NoObjectGeneratedError",
        .NoOutputGeneratedError => return "vercel.ai.error.AI_NoOutputGeneratedError",
        .NoSpeechGeneratedError => return "vercel.ai.error.AI_NoSpeechGeneratedError",
        .NoSuchModelError => return "vercel.ai.error.AI_NoSuchModelError",
        .NoSuchProviderError => return "vercel.ai.error.AI_NoSuchProviderError",
        .NoSuchToolError => return "vercel.ai.error.AI_NoSuchToolError",
        .NoTranscriptGeneratedError => return "vercel.ai.error.AI_NoTranscriptGeneratedError",
        .NoVideoGeneratedError => return "vercel.ai.error.AI_NoVideoGeneratedError",
        .RetryError => return "vercel.ai.error.AI_RetryError",
        .ToolCallRepairError => return "vercel.ai.error.AI_ToolCallRepairError",
        .TooManyEmbeddingValuesForCallError => return "vercel.ai.error.AI_TooManyEmbeddingValuesForCallError",
        .TypeValidationError => return "vercel.ai.error.AI_TypeValidationError",
        .UnsupportedFunctionalityError => return "vercel.ai.error.AI_UnsupportedFunctionalityError",
        .UnsupportedModelVersionError => return "vercel.ai.error.AI_UnsupportedModelVersionError",
        .AbortError => return "vercel.ai.error.AI_AbortError",
        .TimeoutError => return "vercel.ai.error.AI_TimeoutError",
    }
}

pub fn retryReasonName(reason: RetryErrorReason): string {
    switch (reason) {
        .MaxRetriesExceeded => return "maxRetriesExceeded",
        .ErrorNotRetryable => return "errorNotRetryable",
        .Abort => return "abort",
    }
}

pub fn modelTypeName(mt: ModelTypeKind): string {
    switch (mt) {
        .LanguageModel => return "languageModel",
        .TextEmbeddingModel => return "textEmbeddingModel",
        .EmbeddingModel => return "embeddingModel",
        .ImageModel => return "imageModel",
        .SpeechModel => return "speechModel",
        .TranscriptionModel => return "transcriptionModel",
        .VideoModel => return "videoModel",
        .RerankingModel => return "rerankingModel",
        .Unknown => return "unknown",
    }
}

pub fn isHttpStatusRetryable(status_code: u16): bool {
    return status_code == 408 || status_code == 409 || status_code == 429 || status_code >= 500;
}

// ============================================================================
// Structured Error Constructors (1:1 with ai@7.1.1 Error classes)
// ============================================================================

pub fn aiSdkError(message: string, cause_message: string): AIError {
    return AIError{
        kind: .AISDKError,
        name: "AI_SDKError",
        message: message,
        cause_message: cause_message,
    };
}

pub struct APICallErrorParams {
    message: string,
    url: string = "",
    request_body: string = "",
    status_code: u16? = null,
    response_headers: []const ErrorHeader = [],
    response_body: string = "",
    cause_message: string = "",
    is_retryable: bool? = null,
    data: string = "",
}

pub fn apiCallError(params: APICallErrorParams): AIError {
    let retryable: bool = false;
    if (explicit := params.is_retryable) {
        retryable = explicit;
    } else if (code := params.status_code) {
        retryable = isHttpStatusRetryable(code);
    }
    return AIError{
        kind: .APICallError,
        name: "AI_APICallError",
        message: params.message,
        cause_message: params.cause_message,
        url: params.url,
        request_body: params.request_body,
        status_code: params.status_code,
        response_headers: params.response_headers,
        response_body: params.response_body,
        is_retryable: retryable,
        data: params.data,
    };
}

pub fn downloadError(
    allocator: std.mem.Allocator,
    url: string,
    status_code: u16?,
    status_text: string,
    cause_message: string
): !AIError {
    let msg: string = "";
    if (code := status_code) {
        msg = try std.fmt.allocPrint(
            allocator,
            "Failed to download {s}: {d} {s}",
            .{ url, code, status_text },
        );
    } else if (cause_message.len > 0) {
        msg = try std.fmt.allocPrint(
            allocator,
            "Failed to download {s}: {s}",
            .{ url, cause_message },
        );
    } else {
        msg = try std.fmt.allocPrint(allocator, "Failed to download {s}", .{url});
    }
    let retryable: bool = false;
    if (code := status_code) {
        retryable = isHttpStatusRetryable(code);
    }
    return AIError{
        kind: .DownloadError,
        name: "AI_DownloadError",
        message: msg,
        cause_message: cause_message,
        url: url,
        status_code: status_code,
        is_retryable: retryable,
    };
}

pub fn emptyResponseBodyError(message: string): AIError {
    return AIError{
        kind: .EmptyResponseBodyError,
        name: "AI_EmptyResponseBodyError",
        message: if (message.len > 0) message else "Empty response body",
    };
}

pub fn invalidArgumentError(
    allocator: std.mem.Allocator,
    parameter_name: string,
    value_repr: string,
    message: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "Invalid argument for parameter {s}: {s}",
        .{ parameter_name, message },
    );
    return AIError{
        kind: .InvalidArgumentError,
        name: "AI_InvalidArgumentError",
        message: msg,
        parameter_name: parameter_name,
        value_repr: value_repr,
    };
}

pub fn invalidDataContentError(
    allocator: std.mem.Allocator,
    content_repr: string,
    cause_message: string
): !AIError {
    let msg = if (cause_message.len > 0)
        try std.fmt.allocPrint(allocator, "Invalid data content: {s}", .{cause_message})
    else
        try allocator.dupe(u8, "Invalid data content. Expected a base64 string, Uint8Array, or URL.");
    return AIError{
        kind: .InvalidDataContentError,
        name: "AI_InvalidDataContentError",
        message: msg,
        cause_message: cause_message,
        value_repr: content_repr,
    };
}

pub fn invalidMessageRoleError(allocator: std.mem.Allocator, role: string): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "Invalid message role: '{s}'. Must be one of: 'system', 'user', 'assistant', 'tool'.",
        .{role},
    );
    return AIError{
        kind: .InvalidMessageRoleError,
        name: "AI_InvalidMessageRoleError",
        message: msg,
        role: role,
    };
}

pub fn invalidPromptError(
    allocator: std.mem.Allocator,
    prompt_repr: string,
    message: string,
    cause_message: string
): !AIError {
    let msg = try std.fmt.allocPrint(allocator, "Invalid prompt: {s}", .{message});
    return AIError{
        kind: .InvalidPromptError,
        name: "AI_InvalidPromptError",
        message: msg,
        cause_message: cause_message,
        prompt_repr: prompt_repr,
    };
}

pub fn invalidResponseDataError(
    allocator: std.mem.Allocator,
    data: string,
    message: string
): !AIError {
    let msg = if (message.len > 0)
        try std.fmt.allocPrint(allocator, "Invalid response data: {s}", .{message})
    else
        try std.fmt.allocPrint(allocator, "Invalid response data: {s}", .{data});
    return AIError{
        kind: .InvalidResponseDataError,
        name: "AI_InvalidResponseDataError",
        message: msg,
        data: data,
    };
}

pub fn invalidToolInputError(
    allocator: std.mem.Allocator,
    tool_name: string,
    tool_input: string,
    cause_message: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "Invalid input for tool {s}: {s}",
        .{ tool_name, cause_message },
    );
    return AIError{
        kind: .InvalidToolInputError,
        name: "AI_InvalidToolInputError",
        message: msg,
        cause_message: cause_message,
        tool_name: tool_name,
        tool_input: tool_input,
    };
}

pub fn jsonParseError(
    allocator: std.mem.Allocator,
    text: string,
    cause_message: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "JSON parsing failed: Text: {s}.\nError message: {s}",
        .{ text, cause_message },
    );
    return AIError{
        kind: .JSONParseError,
        name: "AI_JSONParseError",
        message: msg,
        cause_message: cause_message,
        text: text,
    };
}

pub fn loadApiKeyError(
    allocator: std.mem.Allocator,
    api_key_name: string,
    env_var_name: string,
    description: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "{s} API key is missing. Pass it using the '{s}' parameter or the {s} environment variable.",
        .{ description, api_key_name, env_var_name },
    );
    return AIError{
        kind: .LoadAPIKeyError,
        name: "AI_LoadAPIKeyError",
        message: msg,
        parameter_name: api_key_name,
        env_var_name: env_var_name,
    };
}

pub fn loadSettingError(
    allocator: std.mem.Allocator,
    setting_name: string,
    env_var_name: string,
    description: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "{s} setting is missing. Pass it using the '{s}' parameter or the {s} environment variable.",
        .{ description, setting_name, env_var_name },
    );
    return AIError{
        kind: .LoadSettingError,
        name: "AI_LoadSettingError",
        message: msg,
        setting_name: setting_name,
        env_var_name: env_var_name,
    };
}

pub fn messageConversionError(
    allocator: std.mem.Allocator,
    original_message: string,
    message: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "Message conversion failed: {s}",
        .{message},
    );
    return AIError{
        kind: .MessageConversionError,
        name: "AI_MessageConversionError",
        message: msg,
        value_repr: original_message,
    };
}

pub fn noContentGeneratedError(message: string): AIError {
    return AIError{
        kind: .NoContentGeneratedError,
        name: "AI_NoContentGeneratedError",
        message: if (message.len > 0) message else "No content generated.",
    };
}

pub fn noImageGeneratedError(message: string, cause_message: string): AIError {
    return AIError{
        kind: .NoImageGeneratedError,
        name: "AI_NoImageGeneratedError",
        message: if (message.len > 0) message else "No image generated.",
        cause_message: cause_message,
    };
}

pub struct NoObjectGeneratedParams {
    message: string = "No object generated.",
    cause_message: string = "",
    text: string = "",
    response_summary: ErrorResponseSummary? = null,
    usage_summary: ErrorUsageSummary? = null,
    finish_reason: string = "",
}

pub fn noObjectGeneratedError(params: NoObjectGeneratedParams): AIError {
    return AIError{
        kind: .NoObjectGeneratedError,
        name: "AI_NoObjectGeneratedError",
        message: params.message,
        cause_message: params.cause_message,
        text: params.text,
        response_summary: params.response_summary,
        usage_summary: params.usage_summary,
        finish_reason: params.finish_reason,
    };
}

pub fn noOutputGeneratedError(message: string, cause_message: string): AIError {
    return AIError{
        kind: .NoOutputGeneratedError,
        name: "AI_NoOutputGeneratedError",
        message: if (message.len > 0) message else "No output generated.",
        cause_message: cause_message,
    };
}

pub fn noSpeechGeneratedError(message: string): AIError {
    return AIError{
        kind: .NoSpeechGeneratedError,
        name: "AI_NoSpeechGeneratedError",
        message: if (message.len > 0) message else "No speech audio generated.",
    };
}

pub fn noTranscriptGeneratedError(message: string): AIError {
    return AIError{
        kind: .NoTranscriptGeneratedError,
        name: "AI_NoTranscriptGeneratedError",
        message: if (message.len > 0) message else "No transcript generated.",
    };
}

pub fn noVideoGeneratedError(message: string): AIError {
    return AIError{
        kind: .NoVideoGeneratedError,
        name: "AI_NoVideoGeneratedError",
        message: if (message.len > 0) message else "No video generated.",
    };
}

pub fn noSuchModelError(
    allocator: std.mem.Allocator,
    model_id: string,
    model_type: ModelTypeKind,
    extra_message: string
): !AIError {
    let msg = if (extra_message.len > 0)
        try std.fmt.allocPrint(
            allocator,
            "No such {s}: {s}. {s}",
            .{ modelTypeName(model_type), model_id, extra_message },
        )
    else
        try std.fmt.allocPrint(
            allocator,
            "No such {s}: {s}",
            .{ modelTypeName(model_type), model_id },
        );
    return AIError{
        kind: .NoSuchModelError,
        name: "AI_NoSuchModelError",
        message: msg,
        model_id: model_id,
        model_type: model_type,
    };
}

pub fn noSuchProviderError(
    allocator: std.mem.Allocator,
    model_id: string,
    model_type: ModelTypeKind,
    provider_id: string,
    available_providers: []const string
): !AIError {
    let avail = try joinStrings(allocator, available_providers, ", ");
    defer allocator.free(avail);
    let msg = try std.fmt.allocPrint(
        allocator,
        "No such provider: {s} (available providers: {s}) for {s} '{s}'",
        .{ provider_id, avail, modelTypeName(model_type), model_id },
    );
    return AIError{
        kind: .NoSuchProviderError,
        name: "AI_NoSuchProviderError",
        message: msg,
        model_id: model_id,
        model_type: model_type,
        provider_id: provider_id,
        available_providers: available_providers,
    };
}

pub fn noSuchToolError(
    allocator: std.mem.Allocator,
    tool_name: string,
    available_tools: []const string
): !AIError {
    let msg: string = "";
    if (available_tools.len > 0) {
        let avail = try joinStrings(allocator, available_tools, ", ");
        defer allocator.free(avail);
        msg = try std.fmt.allocPrint(
            allocator,
            "Model tried to call unavailable tool '{s}'. Available tools: {s}.",
            .{ tool_name, avail },
        );
    } else {
        msg = try std.fmt.allocPrint(
            allocator,
            "Model tried to call unavailable tool '{s}'. No tools are available.",
            .{tool_name},
        );
    }
    return AIError{
        kind: .NoSuchToolError,
        name: "AI_NoSuchToolError",
        message: msg,
        tool_name: tool_name,
        available_tools: available_tools,
    };
}

pub fn retryError(
    allocator: std.mem.Allocator,
    message: string,
    reason: RetryErrorReason,
    attempts_count: usize,
    last_error_message: string
): !AIError {
    let msg = if (message.len > 0)
        try allocator.dupe(u8, message)
    else
        try std.fmt.allocPrint(
            allocator,
            "Failed after {d} attempts ({s}). Last error: {s}",
            .{ attempts_count, retryReasonName(reason), last_error_message },
        );
    return AIError{
        kind: .RetryError,
        name: "AI_RetryError",
        message: msg,
        cause_message: last_error_message,
        retry_reason: reason,
        attempts_count: attempts_count,
        last_error_message: last_error_message,
    };
}

pub fn toolCallRepairError(
    allocator: std.mem.Allocator,
    original_error_message: string,
    repair_error_message: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "Error repairing tool call: {s} (original error: {s})",
        .{ repair_error_message, original_error_message },
    );
    return AIError{
        kind: .ToolCallRepairError,
        name: "AI_ToolCallRepairError",
        message: msg,
        cause_message: repair_error_message,
        original_error_message: original_error_message,
        repair_error_message: repair_error_message,
    };
}

pub fn tooManyEmbeddingValuesError(
    allocator: std.mem.Allocator,
    provider_id: string,
    model_id: string,
    max_embeddings_per_call: usize,
    values_count: usize
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "Too many values for a single embedding call. The {s} model \"{s}\" can only embed up to {d} values per call, but {d} values were provided.",
        .{ provider_id, model_id, max_embeddings_per_call, values_count },
    );
    return AIError{
        kind: .TooManyEmbeddingValuesForCallError,
        name: "AI_TooManyEmbeddingValuesForCallError",
        message: msg,
        provider_id: provider_id,
        model_id: model_id,
        max_embeddings_per_call: max_embeddings_per_call,
        values_count: values_count,
    };
}

pub fn typeValidationError(
    allocator: std.mem.Allocator,
    value_repr: string,
    cause_message: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "Type validation failed: Value: {s}.\nError message: {s}",
        .{ value_repr, cause_message },
    );
    return AIError{
        kind: .TypeValidationError,
        name: "AI_TypeValidationError",
        message: msg,
        cause_message: cause_message,
        value_repr: value_repr,
    };
}

pub fn unsupportedFunctionalityError(
    allocator: std.mem.Allocator,
    functionality: string,
    extra_message: string
): !AIError {
    let msg = if (extra_message.len > 0)
        try std.fmt.allocPrint(
            allocator,
            "'{s}' functionality not supported. {s}",
            .{ functionality, extra_message },
        )
    else
        try std.fmt.allocPrint(
            allocator,
            "'{s}' functionality not supported.",
            .{functionality},
        );
    return AIError{
        kind: .UnsupportedFunctionalityError,
        name: "AI_UnsupportedFunctionalityError",
        message: msg,
        functionality: functionality,
    };
}

pub fn unsupportedModelVersionError(
    allocator: std.mem.Allocator,
    provider_id: string,
    model_id: string,
    actual_version: string,
    expected_version: string
): !AIError {
    let msg = try std.fmt.allocPrint(
        allocator,
        "Unsupported model version {s} for provider \"{s}\" and model \"{s}\". AI SDK 7 only supports models that implement specification version {s}.",
        .{ actual_version, provider_id, model_id, expected_version },
    );
    return AIError{
        kind: .UnsupportedModelVersionError,
        name: "AI_UnsupportedModelVersionError",
        message: msg,
        provider_id: provider_id,
        model_id: model_id,
        actual_version: actual_version,
        expected_version: expected_version,
    };
}

pub fn abortError(message: string): AIError {
    return AIError{
        kind: .AbortError,
        name: "AI_AbortError",
        message: if (message.len > 0) message else "The operation was aborted.",
        is_retryable: false,
    };
}

pub fn timeoutError(allocator: std.mem.Allocator, timeout_ms: u64): !AIError {
    let msg = try std.fmt.allocPrint(allocator, "The operation timed out after {d}ms.", .{timeout_ms});
    return AIError{
        kind: .TimeoutError,
        name: "AI_TimeoutError",
        message: msg,
        is_retryable: true,
    };
}

// ============================================================================
// Type Guards (matching static isInstance() methods in ai@7.1.1)
// ============================================================================

pub fn isAISDKError(e: AIError): bool {
    * = e;
    return true;
}

pub fn isAPICallError(e: AIError): bool { return e.kind == .APICallError; }
pub fn isDownloadError(e: AIError): bool { return e.kind == .DownloadError; }
pub fn isEmptyResponseBodyError(e: AIError): bool { return e.kind == .EmptyResponseBodyError; }
pub fn isInvalidArgumentError(e: AIError): bool { return e.kind == .InvalidArgumentError; }
pub fn isInvalidDataContentError(e: AIError): bool { return e.kind == .InvalidDataContentError; }
pub fn isInvalidMessageRoleError(e: AIError): bool { return e.kind == .InvalidMessageRoleError; }
pub fn isInvalidPromptError(e: AIError): bool { return e.kind == .InvalidPromptError; }
pub fn isInvalidResponseDataError(e: AIError): bool { return e.kind == .InvalidResponseDataError; }
pub fn isInvalidToolInputError(e: AIError): bool { return e.kind == .InvalidToolInputError; }
pub fn isJSONParseError(e: AIError): bool { return e.kind == .JSONParseError; }
pub fn isLoadAPIKeyError(e: AIError): bool { return e.kind == .LoadAPIKeyError; }
pub fn isLoadSettingError(e: AIError): bool { return e.kind == .LoadSettingError; }
pub fn isMessageConversionError(e: AIError): bool { return e.kind == .MessageConversionError; }
pub fn isNoContentGeneratedError(e: AIError): bool { return e.kind == .NoContentGeneratedError; }
pub fn isNoImageGeneratedError(e: AIError): bool { return e.kind == .NoImageGeneratedError; }
pub fn isNoObjectGeneratedError(e: AIError): bool { return e.kind == .NoObjectGeneratedError; }
pub fn isNoOutputGeneratedError(e: AIError): bool { return e.kind == .NoOutputGeneratedError; }
pub fn isNoSpeechGeneratedError(e: AIError): bool { return e.kind == .NoSpeechGeneratedError; }
pub fn isNoSuchModelError(e: AIError): bool { return e.kind == .NoSuchModelError; }
pub fn isNoSuchProviderError(e: AIError): bool { return e.kind == .NoSuchProviderError; }
pub fn isNoSuchToolError(e: AIError): bool { return e.kind == .NoSuchToolError; }
pub fn isNoTranscriptGeneratedError(e: AIError): bool { return e.kind == .NoTranscriptGeneratedError; }
pub fn isNoVideoGeneratedError(e: AIError): bool { return e.kind == .NoVideoGeneratedError; }
pub fn isRetryError(e: AIError): bool { return e.kind == .RetryError; }
pub fn isToolCallRepairError(e: AIError): bool { return e.kind == .ToolCallRepairError; }
pub fn isTooManyEmbeddingValuesError(e: AIError): bool { return e.kind == .TooManyEmbeddingValuesForCallError; }
pub fn isTypeValidationError(e: AIError): bool { return e.kind == .TypeValidationError; }
pub fn isUnsupportedFunctionalityError(e: AIError): bool { return e.kind == .UnsupportedFunctionalityError; }
pub fn isUnsupportedModelVersionError(e: AIError): bool { return e.kind == .UnsupportedModelVersionError; }
pub fn isAbortError(e: AIError): bool { return e.kind == .AbortError; }
pub fn isTimeoutError(e: AIError): bool { return e.kind == .TimeoutError; }

pub fn isRetryableError(e: AIError): bool {
    if (e.kind == .AbortError) return false;
    if (e.kind == .RetryError) return false;
    if (e.is_retryable) return true;
    if (code := e.status_code) {
        return isHttpStatusRetryable(code);
    }
    return e.kind == .TimeoutError;
}

pub fn getErrorMessage(e: AIError): string {
    if (e.message.len > 0) return e.message;
    return e.name;
}

pub fn hasErrorMarker(marker: string, expected: string): bool {
    return strEq(marker, expected);
}

// ============================================================================
// Internal Helpers
// ============================================================================

fn asciiEqlIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        let la = if (ca >= 'A' && ca <= 'Z') ca + 32 else ca;
        let lb = if (cb >= 'A' && cb <= 'Z') cb + 32 else cb;
        if (la != lb) return false;
        i += 1;
    }
    return true;
}

fn joinStrings(allocator: std.mem.Allocator, items: []const string, sep: string): string! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let idx: usize = 0;
    while (idx < items.len) {
        if (idx > 0) {
            try buf.appendSlice(allocator, sep);
        }
        try buf.appendSlice(allocator, items[idx]);
        idx += 1;
    }
    return try buf.toOwnedSlice(allocator);
}

fn appendJsonEscaped(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), s: string)! {
    try buf.append(allocator, '"');
    for (c of s) {
        switch (c) {
            '"' => try buf.appendSlice(allocator, "\\\""),
            '\\' => try buf.appendSlice(allocator, "\\\\"),
            '\n' => try buf.appendSlice(allocator, "\\n"),
            '\r' => try buf.appendSlice(allocator, "\\r"),
            '\t' => try buf.appendSlice(allocator, "\\t"),
            else => {
                if (c < 0x20) {
                    let esc = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{@as(u16, c)});
                    defer allocator.free(esc);
                    try buf.appendSlice(allocator, esc);
                } else {
                    try buf.append(allocator, c);
                }
            },
        }
    }
    try buf.append(allocator, '"');
}
