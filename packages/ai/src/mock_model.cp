// Mock V2 Models for Deterministic Unit & Integration Testing
// (1:1 port of ai@7.1.1 src/test/mock-*-model-v2.ts).

import { AIError } from "./errors.cp";
import {
    FinishReason,
    LanguageModelUsage,
    EmbeddingModelUsage,
    ResponseMetadata,
    LanguageModelV2,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamResult,
    LanguageModelV2StreamPart,
    ModelContentPart,
    EmbeddingModelV2,
    EmbeddingModelV2CallOptions,
    EmbeddingModelV2Result,
    ImageModelV2,
    ImageModelV2CallOptions,
    ImageModelV2Result,
    SpeechModelV2,
    SpeechModelV2CallOptions,
    SpeechModelV2Result,
    TranscriptionModelV2,
    TranscriptionModelV2CallOptions,
    TranscriptionModelV2Result,
    ModelTranscriptSegment,
    VideoModelV2,
    VideoModelV2CallOptions,
    VideoModelV2Result,
    RerankingModelV2,
    RerankingModelV2CallOptions,
    RerankingModelV2Result,
    ModelRankedItem,
} from "./types.cp";
import { fnv1aHash64, currentTimeMs, toLowerAlloc, containsStr } from "./util.cp";
const std = @import("std");

// ============================================================================
// MockLanguageModelV2 (Supports Multi-Step Scripted Responses & Streams)
// ============================================================================

const MAX_MOCK_LANG_MODELS: usize = 128;

struct MockLangState {
    active: bool = false,
    provider: string = "mock-provider",
    model_id: string = "mock-model-id",
    generate_responses: [16]LanguageModelV2GenerateResult = undefined,
    generate_response_count: usize = 0,
    generate_call_count: usize = 0,
    stream_responses: [16]LanguageModelV2StreamResult = undefined,
    stream_response_count: usize = 0,
    stream_call_count: usize = 0,
    last_system: string = "",
    last_prompt: string = "",
    last_temperature: f64? = null,
}

let g_mock_lang: [MAX_MOCK_LANG_MODELS]MockLangState = undefined;
let g_mock_lang_count: usize = 0;

fn mockLangDoGenerate(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: LanguageModelV2CallOptions
): !LanguageModelV2GenerateResult {
    * = allocator;
    if (ctx_id >= g_mock_lang_count || !g_mock_lang[ctx_id].active) {
        return error.InvalidMockModel;
    }
    let idx = g_mock_lang[ctx_id].generate_call_count;
    g_mock_lang[ctx_id].generate_call_count += 1;
    g_mock_lang[ctx_id].last_system = opts.system;
    g_mock_lang[ctx_id].last_temperature = opts.temperature;
    if (opts.prompt_messages.len > 0) {
        g_mock_lang[ctx_id].last_prompt = opts.prompt_messages[opts.prompt_messages.len - 1].content;
    }
    let count = g_mock_lang[ctx_id].generate_response_count;
    if (count == 0) {
        return LanguageModelV2GenerateResult{
            finish_reason: .Stop,
            usage: LanguageModelUsage.create(10, 5),
            response: ResponseMetadata{
                id: "mock-resp-0",
                timestamp_ms: currentTimeMs(),
                model_id: g_mock_lang[ctx_id].model_id,
            },
        };
    }
    let pick = if (idx < count) idx else count - 1;
    return g_mock_lang[ctx_id].generate_responses[pick];
}

fn mockLangDoStream(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: LanguageModelV2CallOptions
): !LanguageModelV2StreamResult {
    * = allocator;
    if (ctx_id >= g_mock_lang_count || !g_mock_lang[ctx_id].active) {
        return error.InvalidMockModel;
    }
    let idx = g_mock_lang[ctx_id].stream_call_count;
    g_mock_lang[ctx_id].stream_call_count += 1;
    g_mock_lang[ctx_id].last_system = opts.system;
    g_mock_lang[ctx_id].last_temperature = opts.temperature;
    let count = g_mock_lang[ctx_id].stream_response_count;
    if (count == 0) {
        return LanguageModelV2StreamResult{};
    }
    let pick = if (idx < count) idx else count - 1;
    return g_mock_lang[ctx_id].stream_responses[pick];
}

pub struct MockLanguageModelConfig {
    provider: string = "mock-provider",
    model_id: string = "mock-model-id",
    generate_responses: []const LanguageModelV2GenerateResult = [],
    stream_responses: []const LanguageModelV2StreamResult = [],
}

pub fn createMockLanguageModel(cfg: MockLanguageModelConfig): LanguageModelV2 {
    if (g_mock_lang_count >= MAX_MOCK_LANG_MODELS) g_mock_lang_count = 0;
    let id = g_mock_lang_count;
    g_mock_lang_count += 1;

    let g_cnt = if (cfg.generate_responses.len > 16) 16 else cfg.generate_responses.len;
    let s_cnt = if (cfg.stream_responses.len > 16) 16 else cfg.stream_responses.len;

    g_mock_lang[id] = MockLangState{
        active: true,
        provider: cfg.provider,
        model_id: cfg.model_id,
        generate_response_count: g_cnt,
        stream_response_count: s_cnt,
    };
    let i: usize = 0;
    while (i < g_cnt) {
        g_mock_lang[id].generate_responses[i] = cfg.generate_responses[i];
        i += 1;
    }
    let j: usize = 0;
    while (j < s_cnt) {
        g_mock_lang[id].stream_responses[j] = cfg.stream_responses[j];
        j += 1;
    }

    return LanguageModelV2{
        specification_version: "v2",
        provider: cfg.provider,
        model_id: cfg.model_id,
        ctx_id: id,
        do_generate: mockLangDoGenerate,
        do_stream: mockLangDoStream,
    };
}

pub fn mockTextResponse(allocator: std.mem.Allocator, text: string, input_toks: u64, output_toks: u64): !LanguageModelV2GenerateResult {
    let parts = try unsafe { allocator.alloc(ModelContentPart, 1) };
    parts[0] = ModelContentPart{ kind: .Text, text: text };
    return LanguageModelV2GenerateResult{
        content: parts,
        finish_reason: .Stop,
        usage: LanguageModelUsage.create(input_toks, output_toks),
        response: ResponseMetadata{ id: "mock-text-resp", timestamp_ms: currentTimeMs(), model_id: "mock-model-id" },
    };
}

pub fn mockToolCallResponse(
    allocator: std.mem.Allocator,
    tool_call_id: string,
    tool_name: string,
    input_json: string
): !LanguageModelV2GenerateResult {
    let parts = try unsafe { allocator.alloc(ModelContentPart, 1) };
    parts[0] = ModelContentPart{
        kind: .ToolCall,
        tool_call_id: tool_call_id,
        tool_name: tool_name,
        input_json: input_json,
    };
    return LanguageModelV2GenerateResult{
        content: parts,
        finish_reason: .ToolCalls,
        usage: LanguageModelUsage.create(12, 8),
    };
}

pub fn mockStreamTextChunks(allocator: std.mem.Allocator, chunks: []const string): !LanguageModelV2StreamResult {
    let parts = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
    errdefer parts.deinit(allocator);
    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .StreamStart });
    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: "t-0" });
    for (c of chunks) {
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextDelta, id: "t-0", delta: c });
    }
    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: "t-0" });
    try parts.append(allocator, LanguageModelV2StreamPart{
        kind: .Finish,
        finish_reason: .Stop,
        usage: LanguageModelUsage.create(10, @intCast(chunks.len * 2)),
    });
    return LanguageModelV2StreamResult{
        parts: try parts.toOwnedSlice(allocator),
    };
}

pub fn getMockLanguageModelGenerateCallCount(model: LanguageModelV2): usize {
    if (model.ctx_id < g_mock_lang_count) return g_mock_lang[model.ctx_id].generate_call_count;
    return 0;
}

pub fn getMockLanguageModelLastTemperature(model: LanguageModelV2): f64? {
    if (model.ctx_id < g_mock_lang_count) return g_mock_lang[model.ctx_id].last_temperature;
    return null;
}

// ============================================================================
// MockEmbeddingModelV2 (Deterministic Hash-Based Embeddings)
// ============================================================================

fn mockDoEmbed(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: EmbeddingModelV2CallOptions
): !EmbeddingModelV2Result {
    let dim: usize = if (ctx_id == 0) 8 else ctx_id;
    let embeddings = try unsafe { allocator.alloc([]const f64, opts.values.len) };
    let total_toks: u64 = 0;

    let i: usize = 0;
    while (i < opts.values.len) {
        let vec = try unsafe { allocator.alloc(f64, dim) };
        let h = fnv1aHash64(opts.values[i]);
        let d: usize = 0;
        while (d < dim) {
            let shift: u6 = @intCast(d % 32);
            let mixed = fnv1aHash64(opts.values[i]) ^ (@as(u64, @intCast(d)) *% 0x9E3779B97F4A7C15) ^ (h >> shift);
            let val: f64 = @as(f64, @floatFromInt(mixed % 1000)) / 1000.0;
            vec[d] = val;
            d += 1;
        }
        embeddings[i] = vec;
        total_toks += @as(u64, @intCast((opts.values[i].len + 3) / 4));
        i += 1;
    }

    return EmbeddingModelV2Result{
        embeddings: embeddings,
        usage: EmbeddingModelUsage{ tokens: total_toks },
        response: ResponseMetadata{ id: "mock-embed-resp", timestamp_ms: currentTimeMs(), model_id: "mock-embed" },
    };
}

pub fn createMockEmbeddingModel(dimensions: usize, max_per_call: usize?): EmbeddingModelV2 {
    return EmbeddingModelV2{
        specification_version: "v2",
        provider: "mock-provider",
        model_id: "mock-embed-v2",
        max_embeddings_per_call: max_per_call,
        ctx_id: if (dimensions == 0) 8 else dimensions,
        do_embed: mockDoEmbed,
    };
}

// ============================================================================
// MockImageModelV2, MockSpeechModelV2, MockTranscriptionModelV2,
// MockVideoModelV2, MockRerankingModelV2
// ============================================================================

const MOCK_PNG_HEADER: [12]u8 = [0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D];
const MOCK_MP3_HEADER: [10]u8 = ['I', 'D', '3', 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10];
const MOCK_MP4_HEADER: [12]u8 = [0x00, 0x00, 0x00, 0x18, 'f', 't', 'y', 'p', 'i', 's', 'o', 'm'];

fn mockDoGenerateImage(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: ImageModelV2CallOptions
): !ImageModelV2Result {
    * = ctx_id;
    let imgs = try unsafe { allocator.alloc([]const u8, opts.n) };
    let i: usize = 0;
    while (i < opts.n) {
        imgs[i] = &MOCK_PNG_HEADER;
        i += 1;
    }
    return ImageModelV2Result{
        images_bytes: imgs,
        media_type: "image/png",
        response: ResponseMetadata{ id: "mock-img-resp", timestamp_ms: currentTimeMs(), model_id: "mock-image-v2" },
    };
}

pub fn createMockImageModel(max_images_per_call: usize): ImageModelV2 {
    return ImageModelV2{
        specification_version: "v2",
        provider: "mock-provider",
        model_id: "mock-image-v2",
        max_images_per_call: if (max_images_per_call == 0) 2 else max_images_per_call,
        do_generate: mockDoGenerateImage,
    };
}

fn mockDoGenerateSpeech(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: SpeechModelV2CallOptions
): !SpeechModelV2Result {
    * = allocator;
    * = ctx_id;
    * = opts;
    return SpeechModelV2Result{
        audio_bytes: &MOCK_MP3_HEADER,
        media_type: "audio/mpeg",
        response: ResponseMetadata{ id: "mock-speech-resp", timestamp_ms: currentTimeMs(), model_id: "mock-speech-v2" },
    };
}

pub fn createMockSpeechModel(): SpeechModelV2 {
    return SpeechModelV2{
        specification_version: "v2",
        provider: "mock-provider",
        model_id: "mock-speech-v2",
        do_generate: mockDoGenerateSpeech,
    };
}

fn mockDoTranscribe(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: TranscriptionModelV2CallOptions
): !TranscriptionModelV2Result {
    * = ctx_id;
    let segs = try unsafe { allocator.alloc(ModelTranscriptSegment, 2) };
    segs[0] = ModelTranscriptSegment{ text: "Hello from mock transcription.", start_second: 0.0, end_second: 1.5 };
    segs[1] = ModelTranscriptSegment{ text: "Testing AI SDK audio pipeline.", start_second: 1.6, end_second: 3.4 };
    return TranscriptionModelV2Result{
        text: "Hello from mock transcription. Testing AI SDK audio pipeline.",
        segments: segs,
        language: if (opts.language.len > 0) opts.language else "en",
        duration_in_seconds: 3.4,
        response: ResponseMetadata{ id: "mock-transcribe-resp", timestamp_ms: currentTimeMs(), model_id: "mock-whisper-v2" },
    };
}

pub fn createMockTranscriptionModel(): TranscriptionModelV2 {
    return TranscriptionModelV2{
        specification_version: "v2",
        provider: "mock-provider",
        model_id: "mock-whisper-v2",
        do_generate: mockDoTranscribe,
    };
}

fn mockDoGenerateVideo(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: VideoModelV2CallOptions
): !VideoModelV2Result {
    * = ctx_id;
    let vids = try unsafe { allocator.alloc([]const u8, opts.n) };
    let i: usize = 0;
    while (i < opts.n) {
        vids[i] = &MOCK_MP4_HEADER;
        i += 1;
    }
    return VideoModelV2Result{
        videos_bytes: vids,
        media_type: "video/mp4",
        duration_seconds: opts.duration_seconds,
        fps: opts.fps,
        response: ResponseMetadata{ id: "mock-video-resp", timestamp_ms: currentTimeMs(), model_id: "mock-video-v2" },
    };
}

pub fn createMockVideoModel(): VideoModelV2 {
    return VideoModelV2{
        specification_version: "v2",
        provider: "mock-provider",
        model_id: "mock-video-v2",
        do_generate: mockDoGenerateVideo,
    };
}

fn mockDoRerank(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: RerankingModelV2CallOptions
): !RerankingModelV2Result {
    * = ctx_id;
    let q_low = try toLowerAlloc(allocator, opts.query);
    defer { unsafe { allocator.free(q_low); } }

    let items = try unsafe { allocator.alloc(ModelRankedItem, opts.documents.len) };
    let i: usize = 0;
    while (i < opts.documents.len) {
        let d_low = try toLowerAlloc(allocator, opts.documents[i]);
        defer { unsafe { allocator.free(d_low); } }
        let score: f64 = 0.1;
        if (containsStr(d_low, q_low)) score += 0.8;
        // Count word overlaps
        let start: usize = 0;
        let p: usize = 0;
        while (p <= q_low.len) {
            if (p == q_low.len || q_low[p] == ' ') {
                if (p > start) {
                    let word = q_low[start..p];
                    if (containsStr(d_low, word)) score += 0.25;
                }
                start = p + 1;
            }
            p += 1;
        }
        items[i] = ModelRankedItem{ index: i, relevance_score: score };
        i += 1;
    }
    return RerankingModelV2Result{
        ranking: items,
        response: ResponseMetadata{ id: "mock-rerank-resp", timestamp_ms: currentTimeMs(), model_id: "mock-rerank-v2" },
    };
}

pub fn createMockRerankingModel(): RerankingModelV2 {
    return RerankingModelV2{
        specification_version: "v2",
        provider: "mock-provider",
        model_id: "mock-rerank-v2",
        do_rerank: mockDoRerank,
    };
}
