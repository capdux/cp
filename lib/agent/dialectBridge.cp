// Origin: /data/dev/capcode/src/opencode/core/aiSdkBridge.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// Origin: /data/dev/capcode/src/opencode/core/liveLlmBridge.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// Pure-CP Strict-RAII 9-Provider Endpoint Resolver, 6-Dialect Request Body Builder,
// Unified Incremental SSE Chunk Parser & Live LLM Bridge Adapter (cap:agent/dialectBridge).
// Coexists collision-free with `cap:agent/{providers,sse,llmStream,httpLlm}`.
// Zero `unsafe`, zero manual heap allocations (`OwnedBytes`).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    LlmProviderKind,
    LlmRequestConfig,
    streamChatCompletion,
    parseSseStreamBytes,
} from "./httpLlm.cp";

// ============================================================================
// 1. Errors & 6-Dialect Wire Taxonomy
// ============================================================================

pub err DialectBridgeError {
    OutOfMemory,
    InvalidProvider,
    InvalidChunk,
    Disabled,
    UpstreamFailed,
}

/// Wire request/response dialect across 6 major LLM API families.
pub enum DialectWireKind: u8 {
    OpenAiResponses = 0,
    OpenAiChatCompletions = 1,
    AnthropicMessages = 2,
    OllamaChat = 3,
    GoogleGemini = 4,
    BedrockConverse = 5,

    fn asStr(): []const u8 {
        return switch (_) {
            DialectWireKind.OpenAiResponses => "openai_responses",
            DialectWireKind.OpenAiChatCompletions => "openai_chat_completions",
            DialectWireKind.AnthropicMessages => "anthropic_messages",
            DialectWireKind.OllamaChat => "ollama_chat",
            DialectWireKind.GoogleGemini => "google_gemini",
            DialectWireKind.BedrockConverse => "bedrock_converse",
        };
    }

    static fn fromStr(s: []const u8): DialectWireKind? {
        if (std.mem.eql(u8, s, "openai_responses")) return DialectWireKind.OpenAiResponses;
        if (std.mem.eql(u8, s, "openai_chat_completions")) return DialectWireKind.OpenAiChatCompletions;
        if (std.mem.eql(u8, s, "anthropic_messages")) return DialectWireKind.AnthropicMessages;
        if (std.mem.eql(u8, s, "ollama_chat")) return DialectWireKind.OllamaChat;
        if (std.mem.eql(u8, s, "google_gemini")) return DialectWireKind.GoogleGemini;
        if (std.mem.eql(u8, s, "bedrock_converse")) return DialectWireKind.BedrockConverse;
        return null;
    }
}

/// Resolved endpoint metadata for an LLM provider ID.
pub struct DialectEndpointConfig {
    pub provider_id: []const u8 = "",
    pub base_url: []const u8 = "",
    pub path: []const u8 = "",
    pub dialect: DialectWireKind = DialectWireKind.OpenAiChatCompletions,
    pub auth_header_name: []const u8 = "Authorization",
    pub auth_prefix: []const u8 = "Bearer ",
}

// ============================================================================
// 2. 9-Provider Endpoint Resolution & `httpLlm` Interop Mapping
// ============================================================================

/// Resolves wire dialect, default base URL, endpoint path, and auth header format
/// for 9 providers: `anthropic`, `openai`, `deepseek`, `ollama`, `google` (`gemini`),
/// `openrouter`, `xai`, `groq`, and `bedrock`.
pub fn resolveDialectEndpoint(provider_id: []const u8): DialectEndpointConfig ! DialectBridgeError {
    if (std.mem.eql(u8, provider_id, "anthropic")) {
        return DialectEndpointConfig {
            provider_id: "anthropic",
            base_url: "https://api.anthropic.com",
            path: "/v1/messages",
            dialect: DialectWireKind.AnthropicMessages,
            auth_header_name: "x-api-key",
            auth_prefix: "",
        };
    }
    if (std.mem.eql(u8, provider_id, "openai") || std.mem.eql(u8, provider_id, "openai-responses")) {
        return DialectEndpointConfig {
            provider_id: "openai",
            base_url: "https://api.openai.com",
            path: "/v1/responses",
            dialect: DialectWireKind.OpenAiResponses,
            auth_header_name: "Authorization",
            auth_prefix: "Bearer ",
        };
    }
    if (std.mem.eql(u8, provider_id, "deepseek")) {
        return DialectEndpointConfig {
            provider_id: "deepseek",
            base_url: "https://api.deepseek.com",
            path: "/v1/chat/completions",
            dialect: DialectWireKind.OpenAiChatCompletions,
            auth_header_name: "Authorization",
            auth_prefix: "Bearer ",
        };
    }
    if (std.mem.eql(u8, provider_id, "ollama")) {
        return DialectEndpointConfig {
            provider_id: "ollama",
            base_url: "http://127.0.0.1:11434",
            path: "/api/chat",
            dialect: DialectWireKind.OllamaChat,
            auth_header_name: "Authorization",
            auth_prefix: "Bearer ",
        };
    }
    if (std.mem.eql(u8, provider_id, "google") || std.mem.eql(u8, provider_id, "gemini")) {
        return DialectEndpointConfig {
            provider_id: "google",
            base_url: "https://generativelanguage.googleapis.com",
            path: "/v1beta/models/gemini-2.5-pro:streamGenerateContent?alt=sse",
            dialect: DialectWireKind.GoogleGemini,
            auth_header_name: "x-goog-api-key",
            auth_prefix: "",
        };
    }
    if (std.mem.eql(u8, provider_id, "openrouter")) {
        return DialectEndpointConfig {
            provider_id: "openrouter",
            base_url: "https://openrouter.ai",
            path: "/api/v1/chat/completions",
            dialect: DialectWireKind.OpenAiChatCompletions,
            auth_header_name: "Authorization",
            auth_prefix: "Bearer ",
        };
    }
    if (std.mem.eql(u8, provider_id, "xai")) {
        return DialectEndpointConfig {
            provider_id: "xai",
            base_url: "https://api.x.ai",
            path: "/v1/chat/completions",
            dialect: DialectWireKind.OpenAiChatCompletions,
            auth_header_name: "Authorization",
            auth_prefix: "Bearer ",
        };
    }
    if (std.mem.eql(u8, provider_id, "groq")) {
        return DialectEndpointConfig {
            provider_id: "groq",
            base_url: "https://api.groq.com",
            path: "/openai/v1/chat/completions",
            dialect: DialectWireKind.OpenAiChatCompletions,
            auth_header_name: "Authorization",
            auth_prefix: "Bearer ",
        };
    }
    if (std.mem.eql(u8, provider_id, "bedrock")) {
        return DialectEndpointConfig {
            provider_id: "bedrock",
            base_url: "https://bedrock-runtime.us-east-1.amazonaws.com",
            path: "/model/converse-stream",
            dialect: DialectWireKind.BedrockConverse,
            auth_header_name: "Authorization",
            auth_prefix: "AWS4-HMAC-SHA256 ",
        };
    }
    return DialectBridgeError.InvalidProvider;
}

/// Resolves the default upstream base URL for a provider ID (falls back to OpenAI for custom compat IDs).
pub fn resolveDialectDefaultBaseUrl(provider_id: []const u8): []const u8 {
    if (std.mem.eql(u8, provider_id, "anthropic")) return "https://api.anthropic.com";
    if (std.mem.eql(u8, provider_id, "deepseek")) return "https://api.deepseek.com";
    if (std.mem.eql(u8, provider_id, "ollama")) return "http://127.0.0.1:11434";
    if (std.mem.eql(u8, provider_id, "google") || std.mem.eql(u8, provider_id, "gemini")) {
        return "https://generativelanguage.googleapis.com";
    }
    if (std.mem.eql(u8, provider_id, "openrouter")) return "https://openrouter.ai/api";
    if (std.mem.eql(u8, provider_id, "xai")) return "https://api.x.ai";
    if (std.mem.eql(u8, provider_id, "groq")) return "https://api.groq.com/openai";
    if (std.mem.eql(u8, provider_id, "bedrock")) return "https://bedrock-runtime.us-east-1.amazonaws.com";
    return "https://api.openai.com";
}

/// Maps a provider ID string to `cap:agent/httpLlm`'s `LlmProviderKind`.
pub fn mapDialectToLlmProviderKind(provider_id: []const u8): LlmProviderKind {
    if (std.mem.eql(u8, provider_id, "anthropic")) return LlmProviderKind.Anthropic;
    if (std.mem.eql(u8, provider_id, "deepseek")) return LlmProviderKind.DeepSeek;
    if (std.mem.eql(u8, provider_id, "ollama")) return LlmProviderKind.Ollama;
    if (std.mem.eql(u8, provider_id, "google") || std.mem.eql(u8, provider_id, "gemini")) {
        return LlmProviderKind.Gemini;
    }
    if (std.mem.eql(u8, provider_id, "openai-responses")) return LlmProviderKind.OpenAIResponses;
    return LlmProviderKind.OpenAiCompat;
}

// ============================================================================
// 3. JSON Escaping & 6-Dialect Request Body Construction
// ============================================================================

/// Appends `src` escaped for safe embedding inside a JSON string literal.
pub fn appendDialectJsonEscaped(out: *OwnedBytes, src: []const u8): void ! DialectBridgeError {
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        switch (c) {
            '"' => out.appendSlice("\\\"") catch return DialectBridgeError.OutOfMemory,
            '\\' => out.appendSlice("\\\\") catch return DialectBridgeError.OutOfMemory,
            '\n' => out.appendSlice("\\n") catch return DialectBridgeError.OutOfMemory,
            '\r' => out.appendSlice("\\r") catch return DialectBridgeError.OutOfMemory,
            '\t' => out.appendSlice("\\t") catch return DialectBridgeError.OutOfMemory,
            else => {
                if (c < 0x20) {
                    out.appendFmt("\\u00{x:0>2}", .{c}) catch return DialectBridgeError.OutOfMemory;
                } else {
                    out.appendByte(c) catch return DialectBridgeError.OutOfMemory;
                }
            },
        }
    }
}

fn appendJsonStringLit(out: *OwnedBytes, s: []const u8): void ! DialectBridgeError {
    out.appendByte('"') catch return DialectBridgeError.OutOfMemory;
    appendDialectJsonEscaped(out, s)?;
    out.appendByte('"') catch return DialectBridgeError.OutOfMemory;
}

/// Builds a standard JSON `messages` array (`[{"role":"system",...},{"role":"user",...}]`).
pub fn buildDialectMessagesJson(
    alloc: std.mem.Allocator,
    system_prompt: []const u8,
    user_prompt: []const u8,
): OwnedBytes ! DialectBridgeError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendByte('[') catch return DialectBridgeError.OutOfMemory;
    if (system_prompt.len > 0) {
        out.appendSlice("{\"role\":\"system\",\"content\":") catch return DialectBridgeError.OutOfMemory;
        appendJsonStringLit(*out, system_prompt)?;
        out.appendSlice("},") catch return DialectBridgeError.OutOfMemory;
    }
    out.appendSlice("{\"role\":\"user\",\"content\":") catch return DialectBridgeError.OutOfMemory;
    appendJsonStringLit(*out, user_prompt)?;
    out.appendSlice("}]") catch return DialectBridgeError.OutOfMemory;
    return out;
}

/// Builds a JSON-escaped, wire-ready request body for any of the 6 `DialectWireKind` formats.
pub fn buildDialectRequestBody(
    alloc: std.mem.Allocator,
    dialect: DialectWireKind,
    model_id: []const u8,
    system_prompt: []const u8,
    user_prompt: []const u8,
    max_tokens: u32,
): OwnedBytes ! DialectBridgeError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    switch (dialect) {
        DialectWireKind.AnthropicMessages => {
            out.appendSlice("{\"model\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, model_id)?;
            out.appendSlice(",\"max_tokens\":") catch return DialectBridgeError.OutOfMemory;
            out.appendFmt("{d}", .{max_tokens}) catch return DialectBridgeError.OutOfMemory;
            out.appendSlice(",\"stream\":true,\"system\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, system_prompt)?;
            out.appendSlice(",\"messages\":[{\"role\":\"user\",\"content\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, user_prompt)?;
            out.appendSlice("}]}") catch return DialectBridgeError.OutOfMemory;
        },
        DialectWireKind.OpenAiResponses => {
            out.appendSlice("{\"model\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, model_id)?;
            out.appendSlice(",\"max_output_tokens\":") catch return DialectBridgeError.OutOfMemory;
            out.appendFmt("{d}", .{max_tokens}) catch return DialectBridgeError.OutOfMemory;
            out.appendSlice(",\"stream\":true,\"instructions\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, system_prompt)?;
            out.appendSlice(",\"input\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, user_prompt)?;
            out.appendByte('}') catch return DialectBridgeError.OutOfMemory;
        },
        DialectWireKind.OpenAiChatCompletions, DialectWireKind.OllamaChat => {
            out.appendSlice("{\"model\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, model_id)?;
            out.appendSlice(",\"max_tokens\":") catch return DialectBridgeError.OutOfMemory;
            out.appendFmt("{d}", .{max_tokens}) catch return DialectBridgeError.OutOfMemory;
            out.appendSlice(",\"stream\":true,\"messages\":[{\"role\":\"system\",\"content\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, system_prompt)?;
            out.appendSlice("},{\"role\":\"user\",\"content\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, user_prompt)?;
            out.appendSlice("}]}") catch return DialectBridgeError.OutOfMemory;
        },
        DialectWireKind.GoogleGemini => {
            out.appendSlice("{\"systemInstruction\":{\"parts\":[{\"text\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, system_prompt)?;
            out.appendSlice("}]},\"contents\":[{\"role\":\"user\",\"parts\":[{\"text\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, user_prompt)?;
            out.appendSlice("}]}],\"generationConfig\":{\"maxOutputTokens\":") catch return DialectBridgeError.OutOfMemory;
            out.appendFmt("{d}", .{max_tokens}) catch return DialectBridgeError.OutOfMemory;
            out.appendSlice("}}") catch return DialectBridgeError.OutOfMemory;
        },
        DialectWireKind.BedrockConverse => {
            out.appendSlice("{\"modelId\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, model_id)?;
            out.appendSlice(",\"system\":[{\"text\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, system_prompt)?;
            out.appendSlice("}],\"messages\":[{\"role\":\"user\",\"content\":[{\"text\":") catch return DialectBridgeError.OutOfMemory;
            appendJsonStringLit(*out, user_prompt)?;
            out.appendSlice("}]}],\"inferenceConfig\":{\"maxTokens\":") catch return DialectBridgeError.OutOfMemory;
            out.appendFmt("{d}", .{max_tokens}) catch return DialectBridgeError.OutOfMemory;
            out.appendSlice("}}") catch return DialectBridgeError.OutOfMemory;
        },
    }
    return out;
}

// ============================================================================
// 4. Unified Incremental SSE Chunk Parser (Cross-Dialect)
// ============================================================================

/// Semantic event kind normalized across OpenAI, Anthropic, DeepSeek, Ollama, Gemini & Bedrock streams.
pub enum DialectSseChunkKind: u8 {
    Ignore = 0,
    TextDelta = 1,
    ReasoningDelta = 2,
    ToolCallDelta = 3,
    Done = 4,
    Error = 5,
}

/// Owned normalized SSE chunk produced by `parseDialectSseLine`.
pub struct DialectSseChunk {
    pub kind: DialectSseChunkKind = DialectSseChunkKind.Ignore,
    pub text: OwnedBytes,
    pub tool_name: OwnedBytes,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, kind: DialectSseChunkKind): DialectSseChunk {
        return DialectSseChunk {
            kind: kind,
            text: OwnedBytes.init(alloc),
            tool_name: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.text.deinit();
            _.tool_name.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn textSlice(): []const u8 {
        return _.text.asSlice();
    }

    pub fn toolNameSlice(): []const u8 {
        return _.tool_name.asSlice();
    }
}

fn hexDigitVal(b: u8): u16? {
    if (b >= '0' && b <= '9') return (b - '0') as u16;
    if (b >= 'A' && b <= 'F') return (b - 'A' + 10) as u16;
    if (b >= 'a' && b <= 'f') return (b - 'a' + 10) as u16;
    return null;
}

fn appendUnescapedJsonSlice(out: *OwnedBytes, raw: []const u8): void ! DialectBridgeError {
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (c == '\\' && i + 1 < raw.len) {
            const esc = raw[i + 1];
            if (esc == 'n') {
                out.appendByte('\n') catch return DialectBridgeError.OutOfMemory;
                i += 2;
                continue;
            }
            if (esc == 'r') {
                out.appendByte('\r') catch return DialectBridgeError.OutOfMemory;
                i += 2;
                continue;
            }
            if (esc == 't') {
                out.appendByte('\t') catch return DialectBridgeError.OutOfMemory;
                i += 2;
                continue;
            }
            if (esc == '"' || esc == '\\' || esc == '/') {
                out.appendByte(esc) catch return DialectBridgeError.OutOfMemory;
                i += 2;
                continue;
            }
            if (esc == 'b') {
                out.appendByte(0x08) catch return DialectBridgeError.OutOfMemory;
                i += 2;
                continue;
            }
            if (esc == 'f') {
                out.appendByte(0x0c) catch return DialectBridgeError.OutOfMemory;
                i += 2;
                continue;
            }
            if (esc == 'u' && i + 5 < raw.len) {
                const d0 = hexDigitVal(raw[i + 2]);
                const d1 = hexDigitVal(raw[i + 3]);
                const d2 = hexDigitVal(raw[i + 4]);
                const d3 = hexDigitVal(raw[i + 5]);
                if (d0 != null && d1 != null && d2 != null && d3 != null) {
                    const cp: u16 = (d0.? << 12) | (d1.? << 8) | (d2.? << 4) | d3.?;
                    if (cp < 0x80) {
                        out.appendByte(cp as u8) catch return DialectBridgeError.OutOfMemory;
                    } else if (cp < 0x800) {
                        out.appendByte((0xc0 | (cp >> 6)) as u8) catch return DialectBridgeError.OutOfMemory;
                        out.appendByte((0x80 | (cp & 0x3f)) as u8) catch return DialectBridgeError.OutOfMemory;
                    } else {
                        out.appendByte((0xe0 | (cp >> 12)) as u8) catch return DialectBridgeError.OutOfMemory;
                        out.appendByte((0x80 | ((cp >> 6) & 0x3f)) as u8) catch return DialectBridgeError.OutOfMemory;
                        out.appendByte((0x80 | (cp & 0x3f)) as u8) catch return DialectBridgeError.OutOfMemory;
                    }
                    i += 6;
                    continue;
                }
            }
        }
        out.appendByte(c) catch return DialectBridgeError.OutOfMemory;
        i += 1;
    }
}

fn extractRawJsonStringField(json: []const u8, key: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i + key.len + 3 < json.len) : (i += 1) {
        if (json[i] != '"') continue;
        if (i + 1 + key.len >= json.len) break;
        if (!std.mem.eql(u8, json[i + 1 .. i + 1 + key.len], key)) continue;
        const after = i + 1 + key.len;
        if (json[after] != '"') continue;
        let p = after + 1;
        while (p < json.len && (json[p] == ' ' || json[p] == '\t')) : (p += 1) {}
        if (p >= json.len || json[p] != ':') continue;
        p += 1;
        while (p < json.len && (json[p] == ' ' || json[p] == '\t')) : (p += 1) {}
        if (p >= json.len || json[p] != '"') continue;
        const start = p + 1;
        let end = start;
        while (end < json.len && json[end] != '"') : (end += 1) {
            if (json[end] == '\\' && end + 1 < json.len) end += 1;
        }
        if (end >= json.len) return null;
        return json[start..end];
    }
    return null;
}

/// Parses a single upstream SSE `data: ...` line (or Ollama NDJSON `{...}` line) into a
/// normalized `DialectSseChunk` with JSON escape decoding.
pub fn parseDialectSseLine(alloc: std.mem.Allocator, line: []const u8): DialectSseChunk ! DialectBridgeError {
    let payload = line;
    while (payload.len > 0 && (payload[payload.len - 1] == '\r' || payload[payload.len - 1] == '\n')) {
        payload = payload[0 .. payload.len - 1];
    }
    while (payload.len > 0 && (payload[0] == ' ' || payload[0] == '\t')) {
        payload = payload[1..];
    }
    if (payload.len == 0) {
        return DialectSseChunk.init(alloc, DialectSseChunkKind.Ignore);
    }

    if (std.mem.startsWith(u8, payload, "data:")) {
        payload = payload[5..];
        while (payload.len > 0 && payload[0] == ' ') {
            payload = payload[1..];
        }
    } else if (payload[0] != '{') {
        // Ignore `event:`, `id:`, `:comment`, or non-JSON lines
        return DialectSseChunk.init(alloc, DialectSseChunkKind.Ignore);
    }

    if (std.mem.eql(u8, payload, "[DONE]") ||
        std.mem.indexOf(u8, payload, "\"message_stop\"") != null ||
        std.mem.indexOf(u8, payload, "\"response.completed\"") != null ||
        std.mem.indexOf(u8, payload, "\"done\":true") != null)
    {
        return DialectSseChunk.init(alloc, DialectSseChunkKind.Done);
    }

    if (std.mem.indexOf(u8, payload, "\"error\"") != null) {
        let ch = DialectSseChunk.init(alloc, DialectSseChunkKind.Error);
        errdefer ch.deinit();
        if (msg := extractRawJsonStringField(payload, "message")) {
            appendUnescapedJsonSlice(*ch.text, msg)?;
        }
        return ch;
    }

    if (r := extractRawJsonStringField(payload, "reasoning_content")) {
        let ch = DialectSseChunk.init(alloc, DialectSseChunkKind.ReasoningDelta);
        errdefer ch.deinit();
        appendUnescapedJsonSlice(*ch.text, r)?;
        return ch;
    }
    if (th := extractRawJsonStringField(payload, "thinking")) {
        let ch = DialectSseChunk.init(alloc, DialectSseChunkKind.ReasoningDelta);
        errdefer ch.deinit();
        appendUnescapedJsonSlice(*ch.text, th)?;
        return ch;
    }

    // Tool call / function arguments delta across OpenAI Chat, OpenAI Responses & Anthropic
    if (std.mem.indexOf(u8, payload, "\"tool_calls\"") != null ||
        std.mem.indexOf(u8, payload, "\"input_json_delta\"") != null ||
        std.mem.indexOf(u8, payload, "\"response.function_call_arguments.delta\"") != null)
    {
        let ch = DialectSseChunk.init(alloc, DialectSseChunkKind.ToolCallDelta);
        errdefer ch.deinit();
        if (nm := extractRawJsonStringField(payload, "name")) {
            appendUnescapedJsonSlice(*ch.tool_name, nm)?;
        }
        if (pj := extractRawJsonStringField(payload, "partial_json")) {
            appendUnescapedJsonSlice(*ch.text, pj)?;
        } else if (args := extractRawJsonStringField(payload, "arguments")) {
            appendUnescapedJsonSlice(*ch.text, args)?;
        } else if (dl := extractRawJsonStringField(payload, "delta")) {
            appendUnescapedJsonSlice(*ch.text, dl)?;
        }
        return ch;
    }

    // OpenAI Responses text delta: `{"type":"response.output_text.delta","delta":"..."}`
    if (std.mem.indexOf(u8, payload, "\"response.output_text.delta\"") != null) {
        if (dl := extractRawJsonStringField(payload, "delta")) {
            let ch = DialectSseChunk.init(alloc, DialectSseChunkKind.TextDelta);
            errdefer ch.deinit();
            appendUnescapedJsonSlice(*ch.text, dl)?;
            return ch;
        }
    }

    if (t := extractRawJsonStringField(payload, "text")) {
        let ch = DialectSseChunk.init(alloc, DialectSseChunkKind.TextDelta);
        errdefer ch.deinit();
        appendUnescapedJsonSlice(*ch.text, t)?;
        return ch;
    }
    if (c := extractRawJsonStringField(payload, "content")) {
        let ch = DialectSseChunk.init(alloc, DialectSseChunkKind.TextDelta);
        errdefer ch.deinit();
        appendUnescapedJsonSlice(*ch.text, c)?;
        return ch;
    }

    return DialectSseChunk.init(alloc, DialectSseChunkKind.Ignore);
}

/// Strict-RAII incremental SSE / NDJSON stream parser handling arbitrary TCP chunk boundaries.
pub struct DialectSseStreamBridge {
    alloc: std.mem.Allocator,
    line_buf: OwnedBytes,
    text_acc: OwnedBytes,
    reasoning_acc: OwnedBytes,
    tool_args_acc: OwnedBytes,
    error_acc: OwnedBytes,
    pub chunk_count: u32 = 0,
    pub tool_delta_count: u32 = 0,
    pub done: bool = false,
    pub has_error: bool = false,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): DialectSseStreamBridge {
        return DialectSseStreamBridge {
            alloc: alloc,
            line_buf: OwnedBytes.init(alloc),
            text_acc: OwnedBytes.init(alloc),
            reasoning_acc: OwnedBytes.init(alloc),
            tool_args_acc: OwnedBytes.init(alloc),
            error_acc: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.line_buf.deinit();
            _.text_acc.deinit();
            _.reasoning_acc.deinit();
            _.tool_args_acc.deinit();
            _.error_acc.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn reset(*_) {
        _.line_buf.clear();
        _.text_acc.clear();
        _.reasoning_acc.clear();
        _.tool_args_acc.clear();
        _.error_acc.clear();
        _.chunk_count = 0;
        _.tool_delta_count = 0;
        _.done = false;
        _.has_error = false;
    }

    fn processLine(*_, line: []const u8): bool ! DialectBridgeError {
        if (_.done) return false;
        let ch = parseDialectSseLine(_.alloc, line)?;
        defer ch.deinit();
        switch (ch.kind) {
            DialectSseChunkKind.TextDelta => {
                _.text_acc.appendSlice(ch.textSlice()) catch return DialectBridgeError.OutOfMemory;
                _.chunk_count += 1;
                return true;
            },
            DialectSseChunkKind.ReasoningDelta => {
                _.reasoning_acc.appendSlice(ch.textSlice()) catch return DialectBridgeError.OutOfMemory;
                _.chunk_count += 1;
                return true;
            },
            DialectSseChunkKind.ToolCallDelta => {
                _.tool_args_acc.appendSlice(ch.textSlice()) catch return DialectBridgeError.OutOfMemory;
                _.tool_delta_count += 1;
                _.chunk_count += 1;
                return true;
            },
            DialectSseChunkKind.Done => {
                _.done = true;
                return true;
            },
            DialectSseChunkKind.Error => {
                _.has_error = true;
                _.error_acc.appendSlice(ch.textSlice()) catch return DialectBridgeError.OutOfMemory;
                return true;
            },
            DialectSseChunkKind.Ignore => return false,
        }
    }

    /// Feeds an arbitrary byte slice from a streaming transport and returns the number of
    /// meaningful events processed in this call.
    pub fn feed(*_, bytes: []const u8): u32 ! DialectBridgeError {
        let emitted: u32 = 0;
        let pos: usize = 0;
        while (pos < bytes.len && !_.done) {
            if (nl := std.mem.indexOfScalarPos(u8, bytes, pos, '\n')) {
                const seg = bytes[pos..nl];
                if (_.line_buf.length() > 0) {
                    _.line_buf.appendSlice(seg) catch return DialectBridgeError.OutOfMemory;
                    const hit = _.processLine(_.line_buf.asSlice())?;
                    _.line_buf.clear();
                    if (hit) emitted += 1;
                } else {
                    const hit = _.processLine(seg)?;
                    if (hit) emitted += 1;
                }
                pos = nl + 1;
            } else {
                _.line_buf.appendSlice(bytes[pos..]) catch return DialectBridgeError.OutOfMemory;
                break;
            }
        }
        return emitted;
    }

    /// Flushes any trailing unterminated line remaining in the internal buffer at EOF.
    pub fn finish(*_): u32 ! DialectBridgeError {
        if (_.line_buf.length() == 0 || _.done) return 0;
        const hit = _.processLine(_.line_buf.asSlice())?;
        _.line_buf.clear();
        return if (hit) 1 else 0;
    }

    pub fn textSlice(): []const u8 { return _.text_acc.asSlice(); }
    pub fn reasoningSlice(): []const u8 { return _.reasoning_acc.asSlice(); }
    pub fn toolArgsSlice(): []const u8 { return _.tool_args_acc.asSlice(); }
    pub fn errorSlice(): []const u8 { return _.error_acc.asSlice(); }
    pub fn isDone(): bool { return _.done; }
    pub fn hasError(): bool { return _.has_error; }
}

/// Convenience helper that feeds a complete SSE/NDJSON stream buffer and returns concatenated text deltas.
pub fn collectDialectSseText(alloc: std.mem.Allocator, sse_stream: []const u8): OwnedBytes ! DialectBridgeError {
    let bridge = DialectSseStreamBridge.init(alloc);
    defer bridge.deinit();
    * = bridge.feed(sse_stream)?;
    * = bridge.finish()?;
    return OwnedBytes.fromSlice(alloc, bridge.textSlice()) catch return DialectBridgeError.OutOfMemory;
}

// ============================================================================
// 5. Live LLM Bridge Config & `cap:agent/httpLlm` Turn Adapter (Zero-Unsafe)
// ============================================================================

/// High-level live LLM execution configuration wrapping `cap:agent/httpLlm`.
pub struct LlmBridgeConfig {
    pub enabled: bool = false,
    pub provider_id: []const u8 = "openai",
    pub base_url: []const u8 = "",
    pub api_key: []const u8 = "",
    pub model: []const u8 = "gpt-5-codex",
    pub max_tokens: u32 = 4096,
    pub temperature_x100: u16 = 20,
    pub timeout_ms: u32 = 30_000,
    pub reasoning_effort: []const u8 = "",
}

/// Strict-RAII turn output returned by `parseLlmBridgeSseBuffer` and `executeLlmBridgeTurn`.
pub struct LlmBridgeTurnOutput {
    pub text: OwnedBytes,
    pub tool_calls: OwnedBytes,
    pub response_id: OwnedBytes,
    pub error_message: OwnedBytes,
    pub prompt_tokens: u64 = 0,
    pub completion_tokens: u64 = 0,
    pub tool_call_count: u32 = 0,
    pub http_status: u16 = 0,
    pub truncated: bool = false,
    pub has_error: bool = false,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): LlmBridgeTurnOutput {
        return LlmBridgeTurnOutput {
            text: OwnedBytes.init(alloc),
            tool_calls: OwnedBytes.init(alloc),
            response_id: OwnedBytes.init(alloc),
            error_message: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.text.deinit();
            _.tool_calls.deinit();
            _.response_id.deinit();
            _.error_message.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn textSlice(): []const u8 { return _.text.asSlice(); }
    pub fn toolCallsSlice(): []const u8 { return _.tool_calls.asSlice(); }
    pub fn responseIdSlice(): []const u8 { return _.response_id.asSlice(); }
    pub fn errorMessageSlice(): []const u8 { return _.error_message.asSlice(); }
}

/// Offline SSE turn parser delegating to `cap:agent/httpLlm.parseSseStreamBytes` with RAII output buffers.
pub fn parseLlmBridgeSseBuffer(
    alloc: std.mem.Allocator,
    provider_id: []const u8,
    raw_sse: []const u8,
): LlmBridgeTurnOutput ! DialectBridgeError {
    let text_buf: [16384]u8 = [0; 16384];
    let tools_buf: [8192]u8 = [0; 8192];
    const kind = mapDialectToLlmProviderKind(provider_id);

    const turn = parseSseStreamBytes(kind, raw_sse, null, 0, text_buf[0..], tools_buf[0..]) catch return DialectBridgeError.UpstreamFailed;
    let out = LlmBridgeTurnOutput.init(alloc);
    errdefer out.deinit();

    if (turn.text_len > 0) {
        out.text.appendSlice(text_buf[0..turn.text_len]) catch return DialectBridgeError.OutOfMemory;
    }
    if (turn.tool_calls_len > 0) {
        out.tool_calls.appendSlice(tools_buf[0..turn.tool_calls_len]) catch return DialectBridgeError.OutOfMemory;
    }
    if (turn.responseId().len > 0) {
        out.response_id.appendSlice(turn.responseId()) catch return DialectBridgeError.OutOfMemory;
    }
    if (turn.errorMessage().len > 0) {
        out.error_message.appendSlice(turn.errorMessage()) catch return DialectBridgeError.OutOfMemory;
    }
    out.prompt_tokens = turn.prompt_tokens;
    out.completion_tokens = turn.completion_tokens;
    out.tool_call_count = turn.tool_call_count;
    out.http_status = 200;
    out.truncated = turn.truncated;
    out.has_error = turn.has_error;
    return out;
}

/// Executes a streaming HTTP/HTTPS LLM completion turn via `cap:agent/httpLlm.streamChatCompletion`.
/// Returns `DialectBridgeError.Disabled` immediately when `cfg.enabled` is false.
pub fn executeLlmBridgeTurn(
    alloc: std.mem.Allocator,
    cfg: LlmBridgeConfig,
    system_prompt: []const u8,
    user_prompt: []const u8,
    tools_json: []const u8,
): LlmBridgeTurnOutput ! DialectBridgeError {
    if (!cfg.enabled) return DialectBridgeError.Disabled;

    let msgs = buildDialectMessagesJson(alloc, system_prompt, user_prompt)?;
    defer msgs.deinit();

    const kind = mapDialectToLlmProviderKind(cfg.provider_id);
    const req_cfg = LlmRequestConfig {
        base_url: if (cfg.base_url.len > 0) cfg.base_url else resolveDialectDefaultBaseUrl(cfg.provider_id),
        api_key: cfg.api_key,
        model: cfg.model,
        max_tokens: cfg.max_tokens,
        temperature_x100: cfg.temperature_x100,
        timeout_ms: cfg.timeout_ms,
        provider: kind,
        instructions: system_prompt,
        reasoning_effort: cfg.reasoning_effort,
    };

    let text_buf: [32768]u8 = [0; 32768];
    let tools_buf: [16384]u8 = [0; 16384];

    const turn = streamChatCompletion(
        alloc,
        req_cfg,
        msgs.asSlice(),
        tools_json,
        null,
        0,
        text_buf[0..],
        tools_buf[0..],
    ) catch return DialectBridgeError.UpstreamFailed;

    let out = LlmBridgeTurnOutput.init(alloc);
    errdefer out.deinit();

    if (turn.text_len > 0) {
        out.text.appendSlice(text_buf[0..turn.text_len]) catch return DialectBridgeError.OutOfMemory;
    }
    if (turn.tool_calls_len > 0) {
        out.tool_calls.appendSlice(tools_buf[0..turn.tool_calls_len]) catch return DialectBridgeError.OutOfMemory;
    }
    if (turn.responseId().len > 0) {
        out.response_id.appendSlice(turn.responseId()) catch return DialectBridgeError.OutOfMemory;
    }
    if (turn.errorMessage().len > 0) {
        out.error_message.appendSlice(turn.errorMessage()) catch return DialectBridgeError.OutOfMemory;
    }
    out.prompt_tokens = turn.prompt_tokens;
    out.completion_tokens = turn.completion_tokens;
    out.tool_call_count = turn.tool_call_count;
    out.http_status = turn.http_status;
    out.truncated = turn.truncated;
    out.has_error = turn.has_error;
    return out;
}
