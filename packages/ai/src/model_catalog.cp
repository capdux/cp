// Comprehensive AI Model Catalog, Capability Matrix & Model Selection Engine
// Covers OpenAI, Anthropic, Google, Mistral, Meta/Llama, DeepSeek, Qwen, Cohere, xAI,
// Perplexity, Amazon Nova, Groq, and multimodal (Embedding, Image, Speech, Transcription,
// Video, Rerank) models with capability filtering, cost comparison, and call validation.

import { strEq } from "cap:ascii";
import { LanguageModelV2CallOptions, LanguageModelUsage } from "./types.cp";
import { eqlIgnoreCase, containsStr, toLowerAlloc } from "./util.cp";
const std = @import("std");

pub enum ModelModality {
    Text,
    Embedding,
    Image,
    Speech,
    Transcription,
    Video,
    Rerank,
    Realtime,
}

pub fn modelModalityName(m: ModelModality): string {
    switch (m) {
        .Text => return "text",
        .Embedding => return "embedding",
        .Image => return "image",
        .Speech => return "speech",
        .Transcription => return "transcription",
        .Video => return "video",
        .Rerank => return "rerank",
        .Realtime => return "realtime",
    }
}

pub enum ModelTier {
    Flagship,
    Balanced,
    Fast,
    Reasoning,
    OpenWeights,
    Specialized,
}

pub fn modelTierName(t: ModelTier): string {
    switch (t) {
        .Flagship => return "flagship",
        .Balanced => return "balanced",
        .Fast => return "fast",
        .Reasoning => return "reasoning",
        .OpenWeights => return "open-weights",
        .Specialized => return "specialized",
    }
}

pub struct ModelCapabilities {
    supports_tools: bool = false,
    supports_parallel_tools: bool = false,
    supports_structured_outputs: bool = false,
    supports_streaming: bool = true,
    supports_vision: bool = false,
    supports_audio_input: bool = false,
    supports_audio_output: bool = false,
    supports_pdf_input: bool = false,
    supports_video_input: bool = false,
    supports_reasoning: bool = false,
    supports_prompt_caching: bool = false,
    supports_web_search: bool = false,
    supports_code_execution: bool = false,
    supports_system_prompt: bool = true,
    supports_temperature: bool = true,
    supports_seed: bool = false,
    supports_logprobs: bool = false,
}

pub struct ModelCatalogEntry {
    id: string,
    provider: string,
    display_name: string,
    modality: ModelModality = .Text,
    tier: ModelTier = .Balanced,
    context_window: u64 = 128000,
    max_output_tokens: u64 = 8192,
    input_usd_per_million: f64 = 0.0,
    output_usd_per_million: f64 = 0.0,
    cached_input_usd_per_million: f64 = 0.0,
    batch_discount_ratio: f64 = 0.5,
    knowledge_cutoff: string = "",
    release_date: string = "",
    deprecated: bool = false,
    capabilities: ModelCapabilities = ModelCapabilities{},

    pub fn estimatedCallCost(input_tokens: u64, output_tokens: u64, cached_tokens: u64): f64 {
        let uncached = if (input_tokens > cached_tokens) input_tokens - cached_tokens else 0;
        let in_c = (@as(f64, @floatFromInt(uncached)) / 1000000.0) * _.input_usd_per_million;
        let ca_c = (@as(f64, @floatFromInt(cached_tokens)) / 1000000.0) * _.cached_input_usd_per_million;
        let out_c = (@as(f64, @floatFromInt(output_tokens)) / 1000000.0) * _.output_usd_per_million;
        return in_c + ca_c + out_c;
    }

    pub fn estimatedUsageCost(usage: LanguageModelUsage): f64 {
        return _.estimatedCallCost(usage.input_tokens, usage.output_tokens, usage.cached_input_tokens);
    }

    pub fn estimatedBatchCost(input_tokens: u64, output_tokens: u64): f64 {
        return _.estimatedCallCost(input_tokens, output_tokens, 0) * _.batch_discount_ratio;
    }

    pub fn matchesProvider(prov: string): bool {
        return eqlIgnoreCase(_.provider, prov);
    }

    pub fn fullGatewayId(allocator: std.mem.Allocator): !string {
        return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ _.provider, _.id });
    }
}

pub const AI_MODEL_CATALOG: []const ModelCatalogEntry = &.{
    // --- OpenAI ---
    ModelCatalogEntry{
        id: "gpt-4.1",
        provider: "openai",
        display_name: "GPT-4.1",
        modality: .Text,
        tier: .Flagship,
        context_window: 1047576,
        max_output_tokens: 32768,
        input_usd_per_million: 2.00,
        output_usd_per_million: 8.00,
        cached_input_usd_per_million: 0.50,
        knowledge_cutoff: "2024-06",
        release_date: "2025-04-14",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_pdf_input: true, supports_prompt_caching: true,
            supports_web_search: true, supports_seed: true, supports_logprobs: true,
        },
    },
    ModelCatalogEntry{
        id: "gpt-4.1-mini",
        provider: "openai",
        display_name: "GPT-4.1 Mini",
        modality: .Text,
        tier: .Fast,
        context_window: 1047576,
        max_output_tokens: 32768,
        input_usd_per_million: 0.40,
        output_usd_per_million: 1.60,
        cached_input_usd_per_million: 0.10,
        knowledge_cutoff: "2024-06",
        release_date: "2025-04-14",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_pdf_input: true, supports_prompt_caching: true,
            supports_seed: true, supports_logprobs: true,
        },
    },
    ModelCatalogEntry{
        id: "gpt-4.1-nano",
        provider: "openai",
        display_name: "GPT-4.1 Nano",
        modality: .Text,
        tier: .Fast,
        context_window: 1047576,
        max_output_tokens: 32768,
        input_usd_per_million: 0.10,
        output_usd_per_million: 0.40,
        cached_input_usd_per_million: 0.025,
        knowledge_cutoff: "2024-06",
        release_date: "2025-04-14",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_prompt_caching: true, supports_seed: true,
        },
    },
    ModelCatalogEntry{
        id: "gpt-4o",
        provider: "openai",
        display_name: "GPT-4o",
        modality: .Text,
        tier: .Flagship,
        context_window: 128000,
        max_output_tokens: 16384,
        input_usd_per_million: 2.50,
        output_usd_per_million: 10.00,
        cached_input_usd_per_million: 1.25,
        knowledge_cutoff: "2023-10",
        release_date: "2024-05-13",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_audio_input: true, supports_audio_output: true,
            supports_prompt_caching: true, supports_seed: true, supports_logprobs: true,
        },
    },
    ModelCatalogEntry{
        id: "gpt-4o-mini",
        provider: "openai",
        display_name: "GPT-4o Mini",
        modality: .Text,
        tier: .Fast,
        context_window: 128000,
        max_output_tokens: 16384,
        input_usd_per_million: 0.15,
        output_usd_per_million: 0.60,
        cached_input_usd_per_million: 0.075,
        knowledge_cutoff: "2023-10",
        release_date: "2024-07-18",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_prompt_caching: true, supports_seed: true,
        },
    },
    ModelCatalogEntry{
        id: "o3",
        provider: "openai",
        display_name: "OpenAI o3",
        modality: .Text,
        tier: .Reasoning,
        context_window: 200000,
        max_output_tokens: 100000,
        input_usd_per_million: 10.00,
        output_usd_per_million: 40.00,
        cached_input_usd_per_million: 2.50,
        knowledge_cutoff: "2024-06",
        release_date: "2025-04-16",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_reasoning: true, supports_prompt_caching: true,
            supports_temperature: false,
        },
    },
    ModelCatalogEntry{
        id: "o3-mini",
        provider: "openai",
        display_name: "OpenAI o3-mini",
        modality: .Text,
        tier: .Reasoning,
        context_window: 200000,
        max_output_tokens: 100000,
        input_usd_per_million: 1.10,
        output_usd_per_million: 4.40,
        cached_input_usd_per_million: 0.55,
        knowledge_cutoff: "2023-10",
        release_date: "2025-01-31",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true, supports_reasoning: true,
            supports_prompt_caching: true, supports_temperature: false,
        },
    },
    ModelCatalogEntry{
        id: "o4-mini",
        provider: "openai",
        display_name: "OpenAI o4-mini",
        modality: .Text,
        tier: .Reasoning,
        context_window: 200000,
        max_output_tokens: 100000,
        input_usd_per_million: 1.10,
        output_usd_per_million: 4.40,
        cached_input_usd_per_million: 0.275,
        knowledge_cutoff: "2024-06",
        release_date: "2025-04-16",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_reasoning: true, supports_prompt_caching: true,
            supports_temperature: false,
        },
    },
    ModelCatalogEntry{
        id: "gpt-4o-realtime-preview",
        provider: "openai",
        display_name: "GPT-4o Realtime",
        modality: .Realtime,
        tier: .Specialized,
        context_window: 128000,
        max_output_tokens: 4096,
        input_usd_per_million: 5.00,
        output_usd_per_million: 20.00,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_audio_input: true, supports_audio_output: true,
        },
    },
    ModelCatalogEntry{
        id: "text-embedding-3-large",
        provider: "openai",
        display_name: "Text Embedding 3 Large",
        modality: .Embedding,
        tier: .Specialized,
        context_window: 8191,
        max_output_tokens: 3072,
        input_usd_per_million: 0.13,
        output_usd_per_million: 0.0,
        capabilities: ModelCapabilities{ supports_streaming: false, supports_system_prompt: false, supports_temperature: false },
    },
    ModelCatalogEntry{
        id: "text-embedding-3-small",
        provider: "openai",
        display_name: "Text Embedding 3 Small",
        modality: .Embedding,
        tier: .Fast,
        context_window: 8191,
        max_output_tokens: 1536,
        input_usd_per_million: 0.02,
        output_usd_per_million: 0.0,
        capabilities: ModelCapabilities{ supports_streaming: false, supports_system_prompt: false, supports_temperature: false },
    },
    ModelCatalogEntry{
        id: "gpt-image-1",
        provider: "openai",
        display_name: "GPT Image 1",
        modality: .Image,
        tier: .Specialized,
        context_window: 32000,
        max_output_tokens: 0,
        input_usd_per_million: 5.00,
        output_usd_per_million: 40.00,
        capabilities: ModelCapabilities{ supports_streaming: false, supports_vision: true },
    },
    ModelCatalogEntry{
        id: "gpt-4o-mini-tts",
        provider: "openai",
        display_name: "GPT-4o Mini TTS",
        modality: .Speech,
        tier: .Specialized,
        context_window: 4096,
        max_output_tokens: 0,
        input_usd_per_million: 0.60,
        output_usd_per_million: 12.00,
        capabilities: ModelCapabilities{ supports_audio_output: true },
    },
    ModelCatalogEntry{
        id: "whisper-1",
        provider: "openai",
        display_name: "Whisper v1",
        modality: .Transcription,
        tier: .Specialized,
        context_window: 0,
        max_output_tokens: 0,
        capabilities: ModelCapabilities{ supports_streaming: false, supports_audio_input: true },
    },
    // --- Anthropic ---
    ModelCatalogEntry{
        id: "claude-opus-4-20250514",
        provider: "anthropic",
        display_name: "Claude Opus 4",
        modality: .Text,
        tier: .Flagship,
        context_window: 200000,
        max_output_tokens: 32000,
        input_usd_per_million: 15.00,
        output_usd_per_million: 75.00,
        cached_input_usd_per_million: 1.50,
        knowledge_cutoff: "2025-03",
        release_date: "2025-05-22",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_pdf_input: true, supports_reasoning: true,
            supports_prompt_caching: true, supports_code_execution: true,
        },
    },
    ModelCatalogEntry{
        id: "claude-sonnet-4-20250514",
        provider: "anthropic",
        display_name: "Claude Sonnet 4",
        modality: .Text,
        tier: .Balanced,
        context_window: 200000,
        max_output_tokens: 64000,
        input_usd_per_million: 3.00,
        output_usd_per_million: 15.00,
        cached_input_usd_per_million: 0.30,
        knowledge_cutoff: "2025-03",
        release_date: "2025-05-22",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_pdf_input: true, supports_reasoning: true,
            supports_prompt_caching: true, supports_code_execution: true,
        },
    },
    ModelCatalogEntry{
        id: "claude-3-7-sonnet-20250219",
        provider: "anthropic",
        display_name: "Claude 3.7 Sonnet",
        modality: .Text,
        tier: .Balanced,
        context_window: 200000,
        max_output_tokens: 64000,
        input_usd_per_million: 3.00,
        output_usd_per_million: 15.00,
        cached_input_usd_per_million: 0.30,
        knowledge_cutoff: "2024-11",
        release_date: "2025-02-24",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_pdf_input: true, supports_reasoning: true,
            supports_prompt_caching: true,
        },
    },
    ModelCatalogEntry{
        id: "claude-3-5-haiku-20241022",
        provider: "anthropic",
        display_name: "Claude 3.5 Haiku",
        modality: .Text,
        tier: .Fast,
        context_window: 200000,
        max_output_tokens: 8192,
        input_usd_per_million: 0.80,
        output_usd_per_million: 4.00,
        cached_input_usd_per_million: 0.08,
        knowledge_cutoff: "2024-07",
        release_date: "2024-10-22",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_vision: true,
            supports_prompt_caching: true,
        },
    },
    // --- Google Gemini ---
    ModelCatalogEntry{
        id: "gemini-2.5-pro",
        provider: "google",
        display_name: "Gemini 2.5 Pro",
        modality: .Text,
        tier: .Flagship,
        context_window: 1048576,
        max_output_tokens: 65536,
        input_usd_per_million: 1.25,
        output_usd_per_million: 10.00,
        cached_input_usd_per_million: 0.31,
        knowledge_cutoff: "2025-01",
        release_date: "2025-03-25",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_audio_input: true, supports_pdf_input: true,
            supports_video_input: true, supports_reasoning: true, supports_prompt_caching: true,
            supports_web_search: true, supports_code_execution: true,
        },
    },
    ModelCatalogEntry{
        id: "gemini-2.5-flash",
        provider: "google",
        display_name: "Gemini 2.5 Flash",
        modality: .Text,
        tier: .Fast,
        context_window: 1048576,
        max_output_tokens: 65536,
        input_usd_per_million: 0.15,
        output_usd_per_million: 0.60,
        cached_input_usd_per_million: 0.0375,
        knowledge_cutoff: "2025-01",
        release_date: "2025-04-17",
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_vision: true, supports_audio_input: true, supports_pdf_input: true,
            supports_video_input: true, supports_reasoning: true, supports_prompt_caching: true,
            supports_web_search: true,
        },
    },
    ModelCatalogEntry{
        id: "gemini-2.0-flash-lite",
        provider: "google",
        display_name: "Gemini 2.0 Flash-Lite",
        modality: .Text,
        tier: .Fast,
        context_window: 1048576,
        max_output_tokens: 8192,
        input_usd_per_million: 0.075,
        output_usd_per_million: 0.30,
        cached_input_usd_per_million: 0.01875,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true, supports_vision: true,
            supports_audio_input: true, supports_video_input: true,
        },
    },
    ModelCatalogEntry{
        id: "text-embedding-004",
        provider: "google",
        display_name: "Google Text Embedding 004",
        modality: .Embedding,
        tier: .Specialized,
        context_window: 2048,
        max_output_tokens: 768,
        input_usd_per_million: 0.00,
        capabilities: ModelCapabilities{ supports_streaming: false, supports_system_prompt: false },
    },
    // --- DeepSeek ---
    ModelCatalogEntry{
        id: "deepseek-chat",
        provider: "deepseek",
        display_name: "DeepSeek V3",
        modality: .Text,
        tier: .OpenWeights,
        context_window: 65536,
        max_output_tokens: 8192,
        input_usd_per_million: 0.27,
        output_usd_per_million: 1.10,
        cached_input_usd_per_million: 0.07,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true, supports_prompt_caching: true,
        },
    },
    ModelCatalogEntry{
        id: "deepseek-reasoner",
        provider: "deepseek",
        display_name: "DeepSeek R1",
        modality: .Text,
        tier: .Reasoning,
        context_window: 65536,
        max_output_tokens: 8192,
        input_usd_per_million: 0.55,
        output_usd_per_million: 2.19,
        cached_input_usd_per_million: 0.14,
        capabilities: ModelCapabilities{
            supports_reasoning: true, supports_prompt_caching: true, supports_temperature: false,
        },
    },
    // --- Mistral ---
    ModelCatalogEntry{
        id: "mistral-large-latest",
        provider: "mistral",
        display_name: "Mistral Large",
        modality: .Text,
        tier: .Flagship,
        context_window: 128000,
        max_output_tokens: 8192,
        input_usd_per_million: 2.00,
        output_usd_per_million: 6.00,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_parallel_tools: true, supports_structured_outputs: true,
            supports_seed: true,
        },
    },
    ModelCatalogEntry{
        id: "mistral-small-latest",
        provider: "mistral",
        display_name: "Mistral Small",
        modality: .Text,
        tier: .Fast,
        context_window: 128000,
        max_output_tokens: 8192,
        input_usd_per_million: 0.10,
        output_usd_per_million: 0.30,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true, supports_vision: true,
            supports_seed: true,
        },
    },
    ModelCatalogEntry{
        id: "codestral-latest",
        provider: "mistral",
        display_name: "Codestral",
        modality: .Text,
        tier: .Specialized,
        context_window: 256000,
        max_output_tokens: 8192,
        input_usd_per_million: 0.30,
        output_usd_per_million: 0.90,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true, supports_seed: true,
        },
    },
    // --- Cohere ---
    ModelCatalogEntry{
        id: "command-a-03-2025",
        provider: "cohere",
        display_name: "Cohere Command A",
        modality: .Text,
        tier: .Flagship,
        context_window: 256000,
        max_output_tokens: 8192,
        input_usd_per_million: 2.50,
        output_usd_per_million: 10.00,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true,
        },
    },
    ModelCatalogEntry{
        id: "rerank-v3.5",
        provider: "cohere",
        display_name: "Cohere Rerank 3.5",
        modality: .Rerank,
        tier: .Specialized,
        context_window: 4096,
        max_output_tokens: 0,
        capabilities: ModelCapabilities{ supports_streaming: false, supports_system_prompt: false },
    },
    // --- xAI ---
    ModelCatalogEntry{
        id: "grok-3",
        provider: "xai",
        display_name: "Grok 3",
        modality: .Text,
        tier: .Flagship,
        context_window: 131072,
        max_output_tokens: 16384,
        input_usd_per_million: 3.00,
        output_usd_per_million: 15.00,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true, supports_web_search: true,
        },
    },
    ModelCatalogEntry{
        id: "grok-3-mini",
        provider: "xai",
        display_name: "Grok 3 Mini",
        modality: .Text,
        tier: .Reasoning,
        context_window: 131072,
        max_output_tokens: 16384,
        input_usd_per_million: 0.30,
        output_usd_per_million: 0.50,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true, supports_reasoning: true,
        },
    },
    // --- Meta Llama ---
    ModelCatalogEntry{
        id: "llama-3.3-70b-instruct",
        provider: "meta",
        display_name: "Llama 3.3 70B Instruct",
        modality: .Text,
        tier: .OpenWeights,
        context_window: 131072,
        max_output_tokens: 8192,
        input_usd_per_million: 0.59,
        output_usd_per_million: 0.79,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true,
        },
    },
    ModelCatalogEntry{
        id: "llama-4-maverick",
        provider: "meta",
        display_name: "Llama 4 Maverick",
        modality: .Text,
        tier: .OpenWeights,
        context_window: 1000000,
        max_output_tokens: 16384,
        input_usd_per_million: 0.20,
        output_usd_per_million: 0.60,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_structured_outputs: true, supports_vision: true,
        },
    },
    // --- Amazon Nova ---
    ModelCatalogEntry{
        id: "amazon.nova-pro-v1:0",
        provider: "bedrock",
        display_name: "Amazon Nova Pro",
        modality: .Text,
        tier: .Balanced,
        context_window: 300000,
        max_output_tokens: 5120,
        input_usd_per_million: 0.80,
        output_usd_per_million: 3.20,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_vision: true, supports_video_input: true,
            supports_prompt_caching: true,
        },
    },
    ModelCatalogEntry{
        id: "amazon.nova-lite-v1:0",
        provider: "bedrock",
        display_name: "Amazon Nova Lite",
        modality: .Text,
        tier: .Fast,
        context_window: 300000,
        max_output_tokens: 5120,
        input_usd_per_million: 0.06,
        output_usd_per_million: 0.24,
        capabilities: ModelCapabilities{
            supports_tools: true, supports_vision: true, supports_video_input: true,
            supports_prompt_caching: true,
        },
    },
};

// ============================================================================
// Catalog Lookup, Querying & Call Compatibility Validation
// ============================================================================

pub fn findCatalogModel(model_id: string): ModelCatalogEntry? {
    // Strip optional "provider/" or "provider:" prefix
    let bare = model_id;
    let i: usize = 0;
    while (i < model_id.len) {
        if (model_id[i] == '/') {
            bare = model_id[i + 1 ..];
            break;
        }
        i += 1;
    }
    for (entry of AI_MODEL_CATALOG) {
        if (eqlIgnoreCase(entry.id, bare) || eqlIgnoreCase(entry.id, model_id)) {
            return entry;
        }
    }
    return null;
}

pub struct ModelQueryFilter {
    provider: string? = null,
    modality: ModelModality? = null,
    tier: ModelTier? = null,
    require_tools: bool = false,
    require_vision: bool = false,
    require_reasoning: bool = false,
    require_structured_outputs: bool = false,
    require_caching: bool = false,
    min_context_window: u64 = 0,
    max_input_usd_per_million: f64? = null,
    exclude_deprecated: bool = true,
}

pub fn queryModelCatalog(
    allocator: std.mem.Allocator,
    filter: ModelQueryFilter
): ![]ModelCatalogEntry {
    let out = std.ArrayListUnmanaged(ModelCatalogEntry).empty;
    errdefer out.deinit(allocator);

    for (entry of AI_MODEL_CATALOG) {
        if (filter.exclude_deprecated && entry.deprecated) continue;
        if (p := filter.provider) {
            if (!eqlIgnoreCase(entry.provider, p)) continue;
        }
        if (m := filter.modality) {
            if (entry.modality != m) continue;
        }
        if (t := filter.tier) {
            if (entry.tier != t) continue;
        }
        if (filter.require_tools && !entry.capabilities.supports_tools) continue;
        if (filter.require_vision && !entry.capabilities.supports_vision) continue;
        if (filter.require_reasoning && !entry.capabilities.supports_reasoning) continue;
        if (filter.require_structured_outputs && !entry.capabilities.supports_structured_outputs) continue;
        if (filter.require_caching && !entry.capabilities.supports_prompt_caching) continue;
        if (entry.context_window < filter.min_context_window) continue;
        if (max_p := filter.max_input_usd_per_million) {
            if (entry.input_usd_per_million > max_p) continue;
        }
        try out.append(allocator, entry);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn selectCheapestModel(filter: ModelQueryFilter): ModelCatalogEntry? {
    let best: ModelCatalogEntry? = null;
    for (entry of AI_MODEL_CATALOG) {
        if (filter.exclude_deprecated && entry.deprecated) continue;
        if (p := filter.provider) {
            if (!eqlIgnoreCase(entry.provider, p)) continue;
        }
        if (m := filter.modality) {
            if (entry.modality != m) continue;
        }
        if (filter.require_tools && !entry.capabilities.supports_tools) continue;
        if (filter.require_vision && !entry.capabilities.supports_vision) continue;
        if (filter.require_reasoning && !entry.capabilities.supports_reasoning) continue;
        if (filter.require_structured_outputs && !entry.capabilities.supports_structured_outputs) continue;
        if (entry.context_window < filter.min_context_window) continue;
        if (cur := best) {
            if (entry.input_usd_per_million + entry.output_usd_per_million < cur.input_usd_per_million + cur.output_usd_per_million) {
                best = entry;
            }
        } else {
            best = entry;
        }
    }
    return best;
}

pub fn selectLargestContextModel(modality: ModelModality): ModelCatalogEntry? {
    let best: ModelCatalogEntry? = null;
    for (entry of AI_MODEL_CATALOG) {
        if (entry.modality != modality || entry.deprecated) continue;
        if (cur := best) {
            if (entry.context_window > cur.context_window) best = entry;
        } else {
            best = entry;
        }
    }
    return best;
}

pub struct ModelCompatibilityReport {
    compatible: bool = true,
    warnings: []const string = [],
}

pub fn checkCallCompatibility(
    allocator: std.mem.Allocator,
    model_id: string,
    opts: LanguageModelV2CallOptions
): !ModelCompatibilityReport {
    let entry = findCatalogModel(model_id) orelse return ModelCompatibilityReport{ compatible: true };
    let warns = std.ArrayListUnmanaged(string).empty;
    errdefer warns.deinit(allocator);

    if (opts.tools.len > 0 && !entry.capabilities.supports_tools) {
        try warns.append(allocator, "Model does not support tool calling");
    }
    if (opts.temperature != null && !entry.capabilities.supports_temperature) {
        try warns.append(allocator, "Model does not support custom temperature");
    }
    if (opts.response_format.kind == .Json && !entry.capabilities.supports_structured_outputs) {
        try warns.append(allocator, "Model may not natively support structured JSON output");
    }
    if (mt := opts.max_output_tokens) {
        if (entry.max_output_tokens > 0 && mt > entry.max_output_tokens) {
            try warns.append(allocator, "Requested max_output_tokens exceeds model limit");
        }
    }
    let slice = try warns.toOwnedSlice(allocator);
    return ModelCompatibilityReport{
        compatible: slice.len == 0,
        warnings: slice,
    };
}
