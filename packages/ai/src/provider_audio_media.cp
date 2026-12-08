// Audio & Media Provider Wire Codecs:
//   1. OpenAI Images (gpt-image-1 / dall-e-3 / dall-e-2) request serializer & response parser
//   2. OpenAI Speech TTS & Whisper / gpt-4o-transcribe request serializer & verbose_json parser
//   3. ElevenLabs TTS request serializer, voice settings & character-alignment timestamp parser
//   4. Deepgram Nova transcription query builder & response parser (channels, alternatives, utterances, diarization)
//   5. AssemblyAI transcript request, polling status & webhook payload parser
//   6. Unified cross-provider transcript normalization & subtitle formatting
// Pure data transformation bridging provider wire JSON <-> AI SDK media types.

import { strEq } from "cap:ascii";
import { AIError, apiCallError, APICallErrorParams } from "./errors.cp";
import {
    JSONValue,
    JSONEntry,
    GeneratedFile,
    parseJson,
    stringifyJson,
} from "./types.cp";
import {
    eqlIgnoreCase,
    trimWhitespace,
    decodeBase64,
    encodeBase64,
    detectMediaType,
    currentTimeMs,
    HeaderPair,
} from "./util.cp";
const std = @import("std");

// ============================================================================
// Internal JSON & Formatting Helpers
// ============================================================================

fn jsonIntToU64(v: i64): u64 {
    if (v <= 0) return 0;
    return @intCast(v);
}

fn appendJsonEntry(
    allocator: std.mem.Allocator,
    entries: *std.ArrayListUnmanaged(JSONEntry),
    key: string,
    value: JSONValue
): !void {
    try entries.append(allocator, JSONEntry{ key: key, value: value });
}

fn appendStringArrayField(
    allocator: std.mem.Allocator,
    entries: *std.ArrayListUnmanaged(JSONEntry),
    key: string,
    values: []const string
): !void {
    let arr = try allocator.alloc(JSONValue, values.len);
    let i: usize = 0;
    while (i < values.len) {
        arr[i] = JSONValue.fromString(values[i]);
        i += 1;
    }
    try entries.append(allocator, JSONEntry{ key: key, value: JSONValue.fromArray(arr) });
}

fn parseStringArray(allocator: std.mem.Allocator, jv_opt: JSONValue?): ![]const string {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let out = std.ArrayListUnmanaged(string).empty;
    errdefer out.deinit(allocator);
    for (item of arr) {
        if (s := item.asString()) {
            try out.append(allocator, s);
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn parseFloatArray(allocator: std.mem.Allocator, jv_opt: JSONValue?): ![]const f64 {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let out = std.ArrayListUnmanaged(f64).empty;
    errdefer out.deinit(allocator);
    for (item of arr) {
        if (f := item.asFloat()) {
            try out.append(allocator, f);
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn clampFloat(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

fn appendUrlQueryParam(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    has_query: *bool,
    key: string,
    val: string
): !void {
    if (has_query.*) {
        try buf.append(allocator, '&');
    } else {
        try buf.append(allocator, '?');
        has_query.* = true;
    }
    try buf.appendSlice(allocator, key);
    try buf.append(allocator, '=');
    try appendUrlEncoded(allocator, buf, val);
}

fn appendUrlEncoded(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    raw: string
): !void {
    const hex = "0123456789ABCDEF";
    for (b of raw) {
        let is_unreserved = (b >= 'a' && b <= 'z') ||
            (b >= 'A' && b <= 'Z') ||
            (b >= '0' && b <= '9') ||
            b == '-' || b == '_' || b == '.' || b == '~';
        if (is_unreserved) {
            try buf.append(allocator, b);
        } else {
            let hi: usize = @intCast((b >> 4) & 0x0F);
            let lo: usize = @intCast(b & 0x0F);
            try buf.append(allocator, '%');
            try buf.append(allocator, hex[hi]);
            try buf.append(allocator, hex[lo]);
        }
    }
}

// ============================================================================
// SECTION 1: OpenAI Images (gpt-image-1 / dall-e-3 / dall-e-2)
// ============================================================================

pub enum OpenAIImageQuality {
    Auto,
    Low,
    Medium,
    High,
    Standard,
    Hd,
}

pub fn openAIImageQualityName(q: OpenAIImageQuality): string {
    switch (q) {
        .Auto => return "auto",
        .Low => return "low",
        .Medium => return "medium",
        .High => return "high",
        .Standard => return "standard",
        .Hd => return "hd",
    }
}

pub enum OpenAIImageStyle {
    Vivid,
    Natural,
}

pub fn openAIImageStyleName(s: OpenAIImageStyle): string {
    switch (s) {
        .Vivid => return "vivid",
        .Natural => return "natural",
    }
}

pub enum OpenAIImageResponseFormat {
    B64Json,
    Url,
}

pub fn openAIImageResponseFormatName(f: OpenAIImageResponseFormat): string {
    switch (f) {
        .B64Json => return "b64_json",
        .Url => return "url",
    }
}

pub enum OpenAIImageOutputFormat {
    Png,
    Jpeg,
    Webp,
}

pub fn openAIImageOutputFormatName(f: OpenAIImageOutputFormat): string {
    switch (f) {
        .Png => return "png",
        .Jpeg => return "jpeg",
        .Webp => return "webp",
    }
}

pub enum OpenAIImageBackground {
    Auto,
    Transparent,
    Opaque,
}

pub fn openAIImageBackgroundName(bg: OpenAIImageBackground): string {
    switch (bg) {
        .Auto => return "auto",
        .Transparent => return "transparent",
        .Opaque => return "opaque",
    }
}

pub enum OpenAIImageModeration {
    Auto,
    Low,
}

pub fn openAIImageModerationName(m: OpenAIImageModeration): string {
    switch (m) {
        .Auto => return "auto",
        .Low => return "low",
    }
}

pub struct OpenAIImageRequest {
    model: string = "gpt-image-1",
    prompt: string = "",
    n: u32 = 1,
    size: string = "auto",
    quality: OpenAIImageQuality? = null,
    style: OpenAIImageStyle? = null,
    response_format: OpenAIImageResponseFormat? = null,
    output_format: OpenAIImageOutputFormat? = null,
    output_compression: u32? = null,
    background: OpenAIImageBackground? = null,
    moderation: OpenAIImageModeration? = null,
    partial_images: u32? = null,
    user: string = "",
}

pub struct OpenAIImageValidationIssue {
    field: string = "",
    message: string = "",
    is_fatal: bool = false,
}

pub fn isGptImageModel(model: string): bool {
    return std.mem.startsWith(u8, model, "gpt-image-");
}

pub fn validateOpenAIImageRequest(
    allocator: std.mem.Allocator,
    req: OpenAIImageRequest
): ![]const OpenAIImageValidationIssue {
    let issues = std.ArrayListUnmanaged(OpenAIImageValidationIssue).empty;
    errdefer issues.deinit(allocator);

    if (trimWhitespace(req.prompt).len == 0) {
        try issues.append(allocator, OpenAIImageValidationIssue{ field: "prompt", message: "Image generation prompt must not be empty", is_fatal: true });
    }
    if (req.n == 0 || req.n > 10) {
        try issues.append(allocator, OpenAIImageValidationIssue{ field: "n", message: "Image count n must be between 1 and 10", is_fatal: true });
    }
    if (strEq(req.model, "dall-e-3")) {
        if (req.n > 1) {
            try issues.append(allocator, OpenAIImageValidationIssue{ field: "n", message: "dall-e-3 only supports n=1 per request", is_fatal: true });
        }
        if (req.prompt.len > 4000) {
            try issues.append(allocator, OpenAIImageValidationIssue{ field: "prompt", message: "dall-e-3 prompt exceeds 4000 character limit", is_fatal: false });
        }
        if (req.background != null) {
            try issues.append(allocator, OpenAIImageValidationIssue{ field: "background", message: "background parameter is only supported on gpt-image-1 models", is_fatal: false });
        }
    } else if (strEq(req.model, "dall-e-2")) {
        if (req.prompt.len > 1000) {
            try issues.append(allocator, OpenAIImageValidationIssue{ field: "prompt", message: "dall-e-2 prompt exceeds 1000 character limit", is_fatal: false });
        }
        if (req.style != null) {
            try issues.append(allocator, OpenAIImageValidationIssue{ field: "style", message: "style parameter is not supported by dall-e-2", is_fatal: false });
        }
    } else if (isGptImageModel(req.model)) {
        if (req.prompt.len > 32000) {
            try issues.append(allocator, OpenAIImageValidationIssue{ field: "prompt", message: "gpt-image-1 prompt exceeds 32000 character limit", is_fatal: false });
        }
        if (comp := req.output_compression) {
            if (comp > 100) {
                try issues.append(allocator, OpenAIImageValidationIssue{ field: "output_compression", message: "output_compression must be between 0 and 100", is_fatal: true });
            }
        }
        if (bg := req.background) {
            if (bg == .Transparent) {
                if (fmt := req.output_format) {
                    if (fmt == .Jpeg) {
                        try issues.append(allocator, OpenAIImageValidationIssue{ field: "background", message: "transparent background requires png or webp output_format", is_fatal: true });
                    }
                }
            }
        }
    }

    return try issues.toOwnedSlice(allocator);
}

pub fn serializeOpenAIImageRequest(
    allocator: std.mem.Allocator,
    req: OpenAIImageRequest
): !string {
    let entries = std.ArrayListUnmanaged(JSONEntry).empty;
    defer entries.deinit(allocator);

    let model = if (req.model.len > 0) req.model else "gpt-image-1";
    try appendJsonEntry(allocator, &entries, "model", JSONValue.fromString(model));
    try appendJsonEntry(allocator, &entries, "prompt", JSONValue.fromString(req.prompt));

    if (req.n > 0) {
        try appendJsonEntry(allocator, &entries, "n", JSONValue.fromInt(@intCast(req.n)));
    }

    if (req.size.len > 0) {
        let is_gpt_img = isGptImageModel(model);
        if (!strEq(req.size, "auto") || is_gpt_img) {
            try appendJsonEntry(allocator, &entries, "size", JSONValue.fromString(req.size));
        }
    }

    if (q := req.quality) {
        try appendJsonEntry(allocator, &entries, "quality", JSONValue.fromString(openAIImageQualityName(q)));
    }

    if (isGptImageModel(model)) {
        if (fmt := req.output_format) {
            try appendJsonEntry(allocator, &entries, "output_format", JSONValue.fromString(openAIImageOutputFormatName(fmt)));
        }
        if (comp := req.output_compression) {
            let clamped: u32 = if (comp > 100) 100 else comp;
            try appendJsonEntry(allocator, &entries, "output_compression", JSONValue.fromInt(@intCast(clamped)));
        }
        if (bg := req.background) {
            try appendJsonEntry(allocator, &entries, "background", JSONValue.fromString(openAIImageBackgroundName(bg)));
        }
        if (mod := req.moderation) {
            try appendJsonEntry(allocator, &entries, "moderation", JSONValue.fromString(openAIImageModerationName(mod)));
        }
        if (pi := req.partial_images) {
            try appendJsonEntry(allocator, &entries, "partial_images", JSONValue.fromInt(@intCast(pi)));
        }
    } else {
        if (rf := req.response_format) {
            try appendJsonEntry(allocator, &entries, "response_format", JSONValue.fromString(openAIImageResponseFormatName(rf)));
        } else {
            try appendJsonEntry(allocator, &entries, "response_format", JSONValue.fromString("b64_json"));
        }
        if (st := req.style) {
            if (strEq(model, "dall-e-3")) {
                try appendJsonEntry(allocator, &entries, "style", JSONValue.fromString(openAIImageStyleName(st)));
            }
        }
    }

    if (req.user.len > 0) {
        try appendJsonEntry(allocator, &entries, "user", JSONValue.fromString(req.user));
    }

    return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
}

pub struct OpenAIImageItem {
    b64_json: string = "",
    url: string = "",
    revised_prompt: string = "",
}

pub struct OpenAIImageInputTokenDetails {
    text_tokens: u64 = 0,
    image_tokens: u64 = 0,
}

pub struct OpenAIImageUsage {
    input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    total_tokens: u64 = 0,
    input_tokens_details: OpenAIImageInputTokenDetails = OpenAIImageInputTokenDetails{},
}

pub struct OpenAIImageResponse {
    created: i64 = 0,
    data: []const OpenAIImageItem = [],
    background: string = "",
    output_format: string = "png",
    quality: string = "",
    size: string = "",
    usage: OpenAIImageUsage? = null,
    err_info: AIError? = null,
}

pub fn parseOpenAIImageUsage(jv_opt: JSONValue?): OpenAIImageUsage? {
    let u = jv_opt orelse return null;
    if (!u.isObject()) return null;
    let in_t = jsonIntToU64(u.getIntField("input_tokens") orelse 0);
    let out_t = jsonIntToU64(u.getIntField("output_tokens") orelse 0);
    let tot_t = jsonIntToU64(u.getIntField("total_tokens") orelse @intCast(in_t + out_t));
    let details = OpenAIImageInputTokenDetails{};
    if (det := u.getField("input_tokens_details")) {
        details.text_tokens = jsonIntToU64(det.getIntField("text_tokens") orelse 0);
        details.image_tokens = jsonIntToU64(det.getIntField("image_tokens") orelse 0);
    }
    return OpenAIImageUsage{
        input_tokens: in_t,
        output_tokens: out_t,
        total_tokens: tot_t,
        input_tokens_details: details,
    };
}

pub fn parseOpenAIImageResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !OpenAIImageResponse {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = err_obj.getStringField("message") orelse "OpenAI Images API error";
        return OpenAIImageResponse{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }

    let created = root.getIntField("created") orelse 0;
    let background = root.getStringField("background") orelse "";
    let output_format = root.getStringField("output_format") orelse "png";
    let quality = root.getStringField("quality") orelse "";
    let size = root.getStringField("size") orelse "";
    let usage = parseOpenAIImageUsage(root.getField("usage"));

    let items = std.ArrayListUnmanaged(OpenAIImageItem).empty;
    errdefer items.deinit(allocator);

    if (data_jv := root.getField("data")) {
        if (arr := data_jv.asArray()) {
            for (elem of arr) {
                try items.append(allocator, OpenAIImageItem{
                    b64_json: elem.getStringField("b64_json") orelse "",
                    url: elem.getStringField("url") orelse "",
                    revised_prompt: elem.getStringField("revised_prompt") orelse "",
                });
            }
        }
    }

    return OpenAIImageResponse{
        created: created,
        data: try items.toOwnedSlice(allocator),
        background: background,
        output_format: output_format,
        quality: quality,
        size: size,
        usage: usage,
    };
}

pub fn extractOpenAIImageFiles(
    allocator: std.mem.Allocator,
    resp: OpenAIImageResponse
): ![]const GeneratedFile {
    let files = std.ArrayListUnmanaged(GeneratedFile).empty;
    errdefer files.deinit(allocator);

    let default_mt = if (eqlIgnoreCase(resp.output_format, "jpeg") || eqlIgnoreCase(resp.output_format, "jpg"))
        "image/jpeg"
    else if (eqlIgnoreCase(resp.output_format, "webp"))
        "image/webp"
    else
        "image/png";

    for (item of resp.data) {
        if (item.b64_json.len > 0) {
            let f = try GeneratedFile.fromBase64(allocator, item.b64_json, default_mt);
            try files.append(allocator, f);
        }
    }
    return try files.toOwnedSlice(allocator);
}

// ============================================================================
// SECTION 2: OpenAI Speech TTS & Whisper / gpt-4o-transcribe
// ============================================================================

pub enum OpenAISpeechFormat {
    Mp3,
    Opus,
    Aac,
    Flac,
    Wav,
    Pcm,
}

pub fn openAISpeechFormatName(f: OpenAISpeechFormat): string {
    switch (f) {
        .Mp3 => return "mp3",
        .Opus => return "opus",
        .Aac => return "aac",
        .Flac => return "flac",
        .Wav => return "wav",
        .Pcm => return "pcm",
    }
}

pub fn openAISpeechContentType(f: OpenAISpeechFormat): string {
    switch (f) {
        .Mp3 => return "audio/mpeg",
        .Opus => return "audio/opus",
        .Aac => return "audio/aac",
        .Flac => return "audio/flac",
        .Wav => return "audio/wav",
        .Pcm => return "audio/pcm",
    }
}

pub const OPENAI_SPEECH_VOICES: []const string = &.{
    "alloy", "ash", "ballad", "coral", "echo", "fable", "nova", "onyx", "sage", "shimmer", "verse",
};

pub fn isKnownOpenAISpeechVoice(voice: string): bool {
    for (v of OPENAI_SPEECH_VOICES) {
        if (eqlIgnoreCase(v, voice)) return true;
    }
    return false;
}

pub struct OpenAISpeechRequest {
    model: string = "gpt-4o-mini-tts",
    input: string = "",
    voice: string = "alloy",
    response_format: OpenAISpeechFormat = .Mp3,
    speed: f64? = null,
    instructions: string = "",
}

pub fn validateOpenAISpeechRequest(req: OpenAISpeechRequest): string? {
    if (trimWhitespace(req.input).len == 0) {
        return "Speech synthesis input text must not be empty";
    }
    if (req.input.len > 4096) {
        return "OpenAI TTS input text exceeds 4096 character limit";
    }
    if (req.voice.len == 0) {
        return "Speech synthesis voice must not be empty";
    }
    if (spd := req.speed) {
        if (spd < 0.25 || spd > 4.0) {
            return "OpenAI TTS speed must be between 0.25 and 4.0";
        }
    }
    return null;
}

pub fn serializeOpenAISpeechRequest(
    allocator: std.mem.Allocator,
    req: OpenAISpeechRequest
): !string {
    let entries = std.ArrayListUnmanaged(JSONEntry).empty;
    defer entries.deinit(allocator);

    let model = if (req.model.len > 0) req.model else "gpt-4o-mini-tts";
    let voice = if (req.voice.len > 0) req.voice else "alloy";

    try appendJsonEntry(allocator, &entries, "model", JSONValue.fromString(model));
    try appendJsonEntry(allocator, &entries, "input", JSONValue.fromString(req.input));
    try appendJsonEntry(allocator, &entries, "voice", JSONValue.fromString(voice));
    try appendJsonEntry(allocator, &entries, "response_format", JSONValue.fromString(openAISpeechFormatName(req.response_format)));

    if (spd := req.speed) {
        let clamped = clampFloat(spd, 0.25, 4.0);
        try appendJsonEntry(allocator, &entries, "speed", JSONValue.fromFloat(clamped));
    }

    if (req.instructions.len > 0 && std.mem.startsWith(u8, model, "gpt-4o")) {
        try appendJsonEntry(allocator, &entries, "instructions", JSONValue.fromString(req.instructions));
    }

    return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
}

// --- OpenAI Whisper / gpt-4o-transcribe ---

pub enum OpenAITranscriptionFormat {
    Json,
    VerboseJson,
    Text,
    Srt,
    Vtt,
}

pub fn openAITranscriptionFormatName(f: OpenAITranscriptionFormat): string {
    switch (f) {
        .Json => return "json",
        .VerboseJson => return "verbose_json",
        .Text => return "text",
        .Srt => return "srt",
        .Vtt => return "vtt",
    }
}

pub struct OpenAITranscriptionRequest {
    model: string = "whisper-1",
    language: string = "",
    prompt: string = "",
    response_format: OpenAITranscriptionFormat = .VerboseJson,
    temperature: f64? = null,
    include_word_timestamps: bool = true,
    include_segment_timestamps: bool = true,
    include_logprobs: bool = false,
}

pub struct FormField {
    name: string,
    value: string,
}

pub fn buildOpenAITranscriptionFormFields(
    allocator: std.mem.Allocator,
    req: OpenAITranscriptionRequest
): ![]const FormField {
    let fields = std.ArrayListUnmanaged(FormField).empty;
    errdefer fields.deinit(allocator);

    let model = if (req.model.len > 0) req.model else "whisper-1";
    try fields.append(allocator, FormField{ name: "model", value: model });
    try fields.append(allocator, FormField{
        name: "response_format",
        value: openAITranscriptionFormatName(req.response_format),
    });

    if (req.language.len > 0) {
        try fields.append(allocator, FormField{ name: "language", value: req.language });
    }
    if (req.prompt.len > 0) {
        try fields.append(allocator, FormField{ name: "prompt", value: req.prompt });
    }
    if (temp := req.temperature) {
        let clamped = clampFloat(temp, 0.0, 1.0);
        let t_str = try std.fmt.allocPrint(allocator, "{d:.3}", .{clamped});
        try fields.append(allocator, FormField{ name: "temperature", value: t_str });
    }

    if (req.response_format == .VerboseJson && strEq(model, "whisper-1")) {
        if (req.include_word_timestamps) {
            try fields.append(allocator, FormField{ name: "timestamp_granularities[]", value: "word" });
        }
        if (req.include_segment_timestamps) {
            try fields.append(allocator, FormField{ name: "timestamp_granularities[]", value: "segment" });
        }
    }

    if (req.include_logprobs && std.mem.startsWith(u8, model, "gpt-4o")) {
        try fields.append(allocator, FormField{ name: "include[]", value: "logprobs" });
    }

    return try fields.toOwnedSlice(allocator);
}

pub struct OpenAITranscriptionWord {
    word: string = "",
    start: f64 = 0.0,
    end: f64 = 0.0,
}

pub struct OpenAITranscriptionSegment {
    id: i64 = 0,
    seek: i64 = 0,
    start: f64 = 0.0,
    end: f64 = 0.0,
    text: string = "",
    temperature: f64 = 0.0,
    avg_logprob: f64 = 0.0,
    compression_ratio: f64 = 0.0,
    no_speech_prob: f64 = 0.0,
}

pub struct OpenAITranscriptionUsage {
    usage_type: string = "",
    input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    total_tokens: u64 = 0,
    seconds: f64 = 0.0,
}

pub struct OpenAITranscriptionResponse {
    task: string = "",
    language: string = "",
    duration: f64 = 0.0,
    text: string = "",
    words: []const OpenAITranscriptionWord = [],
    segments: []const OpenAITranscriptionSegment = [],
    usage: OpenAITranscriptionUsage? = null,
    err_info: AIError? = null,
}

pub fn parseOpenAITranscriptionWords(
    allocator: std.mem.Allocator,
    jv_opt: JSONValue?
): ![]const OpenAITranscriptionWord {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let out = std.ArrayListUnmanaged(OpenAITranscriptionWord).empty;
    errdefer out.deinit(allocator);

    for (elem of arr) {
        try out.append(allocator, OpenAITranscriptionWord{
            word: elem.getStringField("word") orelse "",
            start: elem.getFloatField("start") orelse 0.0,
            end: elem.getFloatField("end") orelse 0.0,
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parseOpenAITranscriptionSegments(
    allocator: std.mem.Allocator,
    jv_opt: JSONValue?
): ![]const OpenAITranscriptionSegment {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let out = std.ArrayListUnmanaged(OpenAITranscriptionSegment).empty;
    errdefer out.deinit(allocator);

    for (elem of arr) {
        try out.append(allocator, OpenAITranscriptionSegment{
            id: elem.getIntField("id") orelse 0,
            seek: elem.getIntField("seek") orelse 0,
            start: elem.getFloatField("start") orelse 0.0,
            end: elem.getFloatField("end") orelse 0.0,
            text: elem.getStringField("text") orelse "",
            temperature: elem.getFloatField("temperature") orelse 0.0,
            avg_logprob: elem.getFloatField("avg_logprob") orelse 0.0,
            compression_ratio: elem.getFloatField("compression_ratio") orelse 0.0,
            no_speech_prob: elem.getFloatField("no_speech_prob") orelse 0.0,
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parseOpenAITranscriptionResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !OpenAITranscriptionResponse {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = err_obj.getStringField("message") orelse "OpenAI Transcription API error";
        return OpenAITranscriptionResponse{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }

    let words = try parseOpenAITranscriptionWords(allocator, root.getField("words"));
    let segments = try parseOpenAITranscriptionSegments(allocator, root.getField("segments"));

    let usage: OpenAITranscriptionUsage? = null;
    if (u := root.getField("usage")) {
        if (u.isObject()) {
            usage = OpenAITranscriptionUsage{
                usage_type: u.getStringField("type") orelse "",
                input_tokens: jsonIntToU64(u.getIntField("input_tokens") orelse 0),
                output_tokens: jsonIntToU64(u.getIntField("output_tokens") orelse 0),
                total_tokens: jsonIntToU64(u.getIntField("total_tokens") orelse 0),
                seconds: u.getFloatField("seconds") orelse 0.0,
            };
        }
    }

    return OpenAITranscriptionResponse{
        task: root.getStringField("task") orelse "transcribe",
        language: root.getStringField("language") orelse "",
        duration: root.getFloatField("duration") orelse 0.0,
        text: root.getStringField("text") orelse "",
        words: words,
        segments: segments,
        usage: usage,
    };
}

// ============================================================================
// SECTION 3: ElevenLabs TTS (Voice Settings, Request Serializer & Alignment)
// ============================================================================

pub enum ElevenLabsOutputFormat {
    Mp3_22050_32,
    Mp3_44100_64,
    Mp3_44100_128,
    Mp3_44100_192,
    Pcm_16000,
    Pcm_22050,
    Pcm_24000,
    Pcm_44100,
    Ulaw_8000,
    Opus_48000_64,
    Opus_48000_128,
}

pub fn elevenLabsOutputFormatName(f: ElevenLabsOutputFormat): string {
    switch (f) {
        .Mp3_22050_32 => return "mp3_22050_32",
        .Mp3_44100_64 => return "mp3_44100_64",
        .Mp3_44100_128 => return "mp3_44100_128",
        .Mp3_44100_192 => return "mp3_44100_192",
        .Pcm_16000 => return "pcm_16000",
        .Pcm_22050 => return "pcm_22050",
        .Pcm_24000 => return "pcm_24000",
        .Pcm_44100 => return "pcm_44100",
        .Ulaw_8000 => return "ulaw_8000",
        .Opus_48000_64 => return "opus_48000_64",
        .Opus_48000_128 => return "opus_48000_128",
    }
}

pub enum ElevenLabsTextNormalization {
    Auto,
    On,
    Off,
}

pub fn elevenLabsTextNormalizationName(n: ElevenLabsTextNormalization): string {
    switch (n) {
        .Auto => return "auto",
        .On => return "on",
        .Off => return "off",
    }
}

pub struct ElevenLabsVoiceSettings {
    stability: f64 = 0.5,
    similarity_boost: f64 = 0.75,
    style: f64? = null,
    use_speaker_boost: bool? = null,
    speed: f64? = null,

    pub fn validate(): string? {
        if (_.stability < 0.0 || _.stability > 1.0) {
            return "ElevenLabs stability must be between 0.0 and 1.0";
        }
        if (_.similarity_boost < 0.0 || _.similarity_boost > 1.0) {
            return "ElevenLabs similarity_boost must be between 0.0 and 1.0";
        }
        if (st := _.style) {
            if (st < 0.0 || st > 1.0) {
                return "ElevenLabs style must be between 0.0 and 1.0";
            }
        }
        if (spd := _.speed) {
            if (spd < 0.7 || spd > 1.2) {
                return "ElevenLabs speed must be between 0.7 and 1.2";
            }
        }
        return null;
    }

    pub fn toJsonValue(allocator: std.mem.Allocator): !JSONValue {
        let entries = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer entries.deinit(allocator);
        try appendJsonEntry(allocator, &entries, "stability", JSONValue.fromFloat(clampFloat(_.stability, 0.0, 1.0)));
        try appendJsonEntry(allocator, &entries, "similarity_boost", JSONValue.fromFloat(clampFloat(_.similarity_boost, 0.0, 1.0)));
        if (st := _.style) {
            try appendJsonEntry(allocator, &entries, "style", JSONValue.fromFloat(clampFloat(st, 0.0, 1.0)));
        }
        if (sb := _.use_speaker_boost) {
            try appendJsonEntry(allocator, &entries, "use_speaker_boost", JSONValue.fromBool(sb));
        }
        if (spd := _.speed) {
            try appendJsonEntry(allocator, &entries, "speed", JSONValue.fromFloat(clampFloat(spd, 0.7, 1.2)));
        }
        return JSONValue.fromObject(try entries.toOwnedSlice(allocator));
    }
}

pub struct ElevenLabsRequest {
    voice_id: string = "",
    text: string = "",
    model_id: string = "eleven_multilingual_v2",
    language_code: string = "",
    voice_settings: ElevenLabsVoiceSettings? = null,
    seed: i64? = null,
    previous_text: string = "",
    next_text: string = "",
    previous_request_ids: []const string = [],
    next_request_ids: []const string = [],
    apply_text_normalization: ElevenLabsTextNormalization? = null,
    output_format: ElevenLabsOutputFormat = .Mp3_44100_128,
    optimize_streaming_latency: u32? = null,
    with_timestamps: bool = false,
}

pub fn buildElevenLabsEndpointUrl(
    allocator: std.mem.Allocator,
    base_url: string,
    req: ElevenLabsRequest
): !string {
    let base = if (base_url.len > 0) std.mem.trimEnd(u8, base_url, "/") else "https://api.elevenlabs.io/v1";
    let suffix = if (req.with_timestamps) "/with-timestamps" else "";
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    let path = try std.fmt.allocPrint(allocator, "{s}/text-to-speech/{s}{s}", .{ base, req.voice_id, suffix });
    defer allocator.free(path);
    try buf.appendSlice(allocator, path);

    let has_q = false;
    try appendUrlQueryParam(allocator, &buf, &has_q, "output_format", elevenLabsOutputFormatName(req.output_format));
    if (lat := req.optimize_streaming_latency) {
        let clamped: u32 = if (lat > 4) 4 else lat;
        let lat_s = try std.fmt.allocPrint(allocator, "{d}", .{clamped});
        defer allocator.free(lat_s);
        try appendUrlQueryParam(allocator, &buf, &has_q, "optimize_streaming_latency", lat_s);
    }

    return try buf.toOwnedSlice(allocator);
}

pub fn serializeElevenLabsRequest(
    allocator: std.mem.Allocator,
    req: ElevenLabsRequest
): !string {
    let entries = std.ArrayListUnmanaged(JSONEntry).empty;
    defer entries.deinit(allocator);

    try appendJsonEntry(allocator, &entries, "text", JSONValue.fromString(req.text));
    if (req.model_id.len > 0) {
        try appendJsonEntry(allocator, &entries, "model_id", JSONValue.fromString(req.model_id));
    }
    if (req.language_code.len > 0) {
        try appendJsonEntry(allocator, &entries, "language_code", JSONValue.fromString(req.language_code));
    }
    if (vs := req.voice_settings) {
        let vs_jv = try vs.toJsonValue(allocator);
        try appendJsonEntry(allocator, &entries, "voice_settings", vs_jv);
    }
    if (seed := req.seed) {
        try appendJsonEntry(allocator, &entries, "seed", JSONValue.fromInt(seed));
    }
    if (req.previous_text.len > 0) {
        try appendJsonEntry(allocator, &entries, "previous_text", JSONValue.fromString(req.previous_text));
    }
    if (req.next_text.len > 0) {
        try appendJsonEntry(allocator, &entries, "next_text", JSONValue.fromString(req.next_text));
    }
    if (req.previous_request_ids.len > 0) {
        try appendStringArrayField(allocator, &entries, "previous_request_ids", req.previous_request_ids);
    }
    if (req.next_request_ids.len > 0) {
        try appendStringArrayField(allocator, &entries, "next_request_ids", req.next_request_ids);
    }
    if (norm := req.apply_text_normalization) {
        try appendJsonEntry(allocator, &entries, "apply_text_normalization", JSONValue.fromString(elevenLabsTextNormalizationName(norm)));
    }

    return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
}

pub struct ElevenLabsCharAlignment {
    character: string = "",
    start_seconds: f64 = 0.0,
    end_seconds: f64 = 0.0,
}

pub struct ElevenLabsWordTiming {
    word: string = "",
    start_seconds: f64 = 0.0,
    end_seconds: f64 = 0.0,
    char_start_index: usize = 0,
    char_end_index: usize = 0,
}

pub struct ElevenLabsAlignmentResult {
    characters: []const ElevenLabsCharAlignment = [],
    words: []const ElevenLabsWordTiming = [],
    total_duration_seconds: f64 = 0.0,
    full_text: string = "",
}

pub struct ElevenLabsWithTimestampsResponse {
    audio_base64: string = "",
    audio_bytes: []const u8 = [],
    alignment: ElevenLabsAlignmentResult = ElevenLabsAlignmentResult{},
    normalized_alignment: ElevenLabsAlignmentResult? = null,
    err_info: AIError? = null,
}

pub fn parseElevenLabsAlignment(
    allocator: std.mem.Allocator,
    alignment_jv: JSONValue
): !ElevenLabsAlignmentResult {
    let chars_raw = try parseStringArray(allocator, alignment_jv.getField("characters"));
    let starts_raw = try parseFloatArray(allocator, alignment_jv.getField("character_start_times_seconds"));
    let ends_raw = try parseFloatArray(allocator, alignment_jv.getField("character_end_times_seconds"));

    let count = chars_raw.len;
    if (starts_raw.len < count) count = starts_raw.len;
    if (ends_raw.len < count) count = ends_raw.len;

    let char_list = std.ArrayListUnmanaged(ElevenLabsCharAlignment).empty;
    errdefer char_list.deinit(allocator);
    let full_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer full_buf.deinit(allocator);

    let max_end: f64 = 0.0;
    let i: usize = 0;
    while (i < count) {
        let s = starts_raw[i];
        let e = ends_raw[i];
        if (e > max_end) max_end = e;
        try char_list.append(allocator, ElevenLabsCharAlignment{
            character: chars_raw[i],
            start_seconds: s,
            end_seconds: e,
        });
        try full_buf.appendSlice(allocator, chars_raw[i]);
        i += 1;
    }

    let chars_owned = try char_list.toOwnedSlice(allocator);
    let words = try groupElevenLabsCharsIntoWords(allocator, chars_owned);

    return ElevenLabsAlignmentResult{
        characters: chars_owned,
        words: words,
        total_duration_seconds: max_end,
        full_text: try full_buf.toOwnedSlice(allocator),
    };
}

fn isAlignmentWhitespace(s: string): bool {
    if (s.len == 0) return true;
    for (b of s) {
        if (b != ' ' && b != '\t' && b != '\n' && b != '\r') return false;
    }
    return true;
}

pub fn groupElevenLabsCharsIntoWords(
    allocator: std.mem.Allocator,
    chars: []const ElevenLabsCharAlignment
): ![]const ElevenLabsWordTiming {
    let words = std.ArrayListUnmanaged(ElevenLabsWordTiming).empty;
    errdefer words.deinit(allocator);

    let cur_word = std.ArrayListUnmanaged(u8).empty;
    defer cur_word.deinit(allocator);

    let in_word = false;
    let word_start_time: f64 = 0.0;
    let word_end_time: f64 = 0.0;
    let word_start_idx: usize = 0;

    let i: usize = 0;
    while (i < chars.len) {
        let ch = chars[i];
        if (isAlignmentWhitespace(ch.character)) {
            if (in_word) {
                try words.append(allocator, ElevenLabsWordTiming{
                    word: try allocator.dupe(u8, cur_word.items),
                    start_seconds: word_start_time,
                    end_seconds: word_end_time,
                    char_start_index: word_start_idx,
                    char_end_index: i,
                });
                cur_word.clearRetainingCapacity();
                in_word = false;
            }
        } else {
            if (!in_word) {
                in_word = true;
                word_start_time = ch.start_seconds;
                word_start_idx = i;
            }
            word_end_time = ch.end_seconds;
            try cur_word.appendSlice(allocator, ch.character);
        }
        i += 1;
    }

    if (in_word && cur_word.items.len > 0) {
        try words.append(allocator, ElevenLabsWordTiming{
            word: try allocator.dupe(u8, cur_word.items),
            start_seconds: word_start_time,
            end_seconds: word_end_time,
            char_start_index: word_start_idx,
            char_end_index: chars.len,
        });
    }

    return try words.toOwnedSlice(allocator);
}

pub fn parseElevenLabsWithTimestampsResponse(
    allocator: std.mem.Allocator,
    raw_json: string,
    decode_audio: bool
): !ElevenLabsWithTimestampsResponse {
    let root = try parseJson(allocator, raw_json);
    if (det := root.getField("detail")) {
        let msg = if (det.isString()) (det.asString() orelse "ElevenLabs API error")
        else (det.getStringField("message") orelse "ElevenLabs API error");
        return ElevenLabsWithTimestampsResponse{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }

    let audio_b64 = root.getStringField("audio_base64") orelse "";
    let audio_bytes: []const u8 = [];
    if (decode_audio && audio_b64.len > 0) {
        audio_bytes = decodeBase64(allocator, audio_b64) catch [];
    }

    let alignment = ElevenLabsAlignmentResult{};
    if (al_jv := root.getField("alignment")) {
        if (al_jv.isObject()) {
            alignment = try parseElevenLabsAlignment(allocator, al_jv);
        }
    }

    let norm_alignment: ElevenLabsAlignmentResult? = null;
    if (nal_jv := root.getField("normalized_alignment")) {
        if (nal_jv.isObject()) {
            norm_alignment = try parseElevenLabsAlignment(allocator, nal_jv);
        }
    }

    return ElevenLabsWithTimestampsResponse{
        audio_base64: audio_b64,
        audio_bytes: audio_bytes,
        alignment: alignment,
        normalized_alignment: norm_alignment,
    };
}

// ============================================================================
// SECTION 4: Deepgram Nova Transcription
// ============================================================================

pub struct DeepgramListenOptions {
    model: string = "nova-3",
    language: string = "",
    detect_language: bool = false,
    punctuate: bool = true,
    smart_format: bool = true,
    diarize: bool = false,
    utterances: bool = false,
    utt_split: f64? = null,
    paragraphs: bool = false,
    filler_words: bool = false,
    profanity_filter: bool = false,
    multichannel: bool = false,
    numerals: bool = false,
    summarize: bool = false,
    topics: bool = false,
    sentiment: bool = false,
    intents: bool = false,
    keywords: []const string = [],
    keyterm: []const string = [],
    encoding: string = "",
    sample_rate: u32? = null,
    channels: u32? = null,
}

pub fn buildDeepgramQueryUrl(
    allocator: std.mem.Allocator,
    base_url: string,
    opts: DeepgramListenOptions
): !string {
    let base = if (base_url.len > 0) std.mem.trimEnd(u8, base_url, "/") else "https://api.deepgram.com/v1/listen";
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    try buf.appendSlice(allocator, base);

    let has_q = false;
    let model = if (opts.model.len > 0) opts.model else "nova-3";
    try appendUrlQueryParam(allocator, &buf, &has_q, "model", model);

    if (opts.language.len > 0) {
        try appendUrlQueryParam(allocator, &buf, &has_q, "language", opts.language);
    } else if (opts.detect_language) {
        try appendUrlQueryParam(allocator, &buf, &has_q, "detect_language", "true");
    }

    if (opts.punctuate) try appendUrlQueryParam(allocator, &buf, &has_q, "punctuate", "true");
    if (opts.smart_format) try appendUrlQueryParam(allocator, &buf, &has_q, "smart_format", "true");
    if (opts.diarize) try appendUrlQueryParam(allocator, &buf, &has_q, "diarize", "true");
    if (opts.utterances) try appendUrlQueryParam(allocator, &buf, &has_q, "utterances", "true");
    if (us := opts.utt_split) {
        let s = try std.fmt.allocPrint(allocator, "{d:.2}", .{us});
        defer allocator.free(s);
        try appendUrlQueryParam(allocator, &buf, &has_q, "utt_split", s);
    }
    if (opts.paragraphs) try appendUrlQueryParam(allocator, &buf, &has_q, "paragraphs", "true");
    if (opts.multichannel) try appendUrlQueryParam(allocator, &buf, &has_q, "multichannel", "true");
    if (opts.summarize) try appendUrlQueryParam(allocator, &buf, &has_q, "summarize", "v2");
    for (kw of opts.keywords) try appendUrlQueryParam(allocator, &buf, &has_q, "keywords", kw);
    for (kt of opts.keyterm) try appendUrlQueryParam(allocator, &buf, &has_q, "keyterm", kt);
    if (opts.encoding.len > 0) try appendUrlQueryParam(allocator, &buf, &has_q, "encoding", opts.encoding);
    if (sr := opts.sample_rate) {
        let s = try std.fmt.allocPrint(allocator, "{d}", .{sr});
        defer allocator.free(s);
        try appendUrlQueryParam(allocator, &buf, &has_q, "sample_rate", s);
    }
    if (ch := opts.channels) {
        let s = try std.fmt.allocPrint(allocator, "{d}", .{ch});
        defer allocator.free(s);
        try appendUrlQueryParam(allocator, &buf, &has_q, "channels", s);
    }

    return try buf.toOwnedSlice(allocator);
}

pub struct DeepgramWord {
    word: string = "",
    punctuated_word: string = "",
    start: f64 = 0.0,
    end: f64 = 0.0,
    confidence: f64 = 0.0,
    speaker: i64? = null,
    speaker_confidence: f64? = null,
    language: string = "",
}

pub struct DeepgramAlternative {
    transcript: string = "",
    confidence: f64 = 0.0,
    words: []const DeepgramWord = [],
    languages: []const string = [],
}

pub struct DeepgramChannel {
    alternatives: []const DeepgramAlternative = [],
    detected_language: string = "",
    language_confidence: f64 = 0.0,
}

pub struct DeepgramUtterance {
    id: string = "",
    start: f64 = 0.0,
    end: f64 = 0.0,
    confidence: f64 = 0.0,
    channel: i64 = 0,
    transcript: string = "",
    words: []const DeepgramWord = [],
    speaker: i64? = null,
}

pub struct DeepgramMetadata {
    request_id: string = "",
    sha256: string = "",
    created: string = "",
    duration: f64 = 0.0,
    channels: u32 = 1,
    model_names: []const string = [],
}

pub struct DeepgramResponse {
    metadata: DeepgramMetadata = DeepgramMetadata{},
    channels: []const DeepgramChannel = [],
    utterances: []const DeepgramUtterance = [],
    summary_text: string = "",
    err_info: AIError? = null,

    pub fn primaryTranscript(): string {
        if (_.channels.len == 0) return "";
        if (_.channels[0].alternatives.len == 0) return "";
        return _.channels[0].alternatives[0].transcript;
    }

    pub fn primaryConfidence(): f64 {
        if (_.channels.len == 0) return 0.0;
        if (_.channels[0].alternatives.len == 0) return 0.0;
        return _.channels[0].alternatives[0].confidence;
    }

    pub fn primaryWords(): []const DeepgramWord {
        if (_.channels.len == 0) return [];
        if (_.channels[0].alternatives.len == 0) return [];
        return _.channels[0].alternatives[0].words;
    }
}

pub fn parseDeepgramWords(
    allocator: std.mem.Allocator,
    jv_opt: JSONValue?
): ![]const DeepgramWord {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let out = std.ArrayListUnmanaged(DeepgramWord).empty;
    errdefer out.deinit(allocator);

    for (elem of arr) {
        let w = elem.getStringField("word") orelse "";
        let pw = elem.getStringField("punctuated_word") orelse w;
        try out.append(allocator, DeepgramWord{
            word: w,
            punctuated_word: pw,
            start: elem.getFloatField("start") orelse 0.0,
            end: elem.getFloatField("end") orelse 0.0,
            confidence: elem.getFloatField("confidence") orelse 0.0,
            speaker: elem.getIntField("speaker"),
            speaker_confidence: elem.getFloatField("speaker_confidence"),
            language: elem.getStringField("language") orelse "",
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parseDeepgramChannels(
    allocator: std.mem.Allocator,
    jv_opt: JSONValue?
): ![]const DeepgramChannel {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let channels = std.ArrayListUnmanaged(DeepgramChannel).empty;
    errdefer channels.deinit(allocator);

    for (ch of arr) {
        let alts = std.ArrayListUnmanaged(DeepgramAlternative).empty;
        errdefer alts.deinit(allocator);
        if (a_jv := ch.getField("alternatives")) {
            if (a_arr := a_jv.asArray()) {
                for (ae of a_arr) {
                    let words = try parseDeepgramWords(allocator, ae.getField("words"));
                    let langs = try parseStringArray(allocator, ae.getField("languages"));
                    try alts.append(allocator, DeepgramAlternative{
                        transcript: ae.getStringField("transcript") orelse "",
                        confidence: ae.getFloatField("confidence") orelse 0.0,
                        words: words,
                        languages: langs,
                    });
                }
            }
        }
        try channels.append(allocator, DeepgramChannel{
            alternatives: try alts.toOwnedSlice(allocator),
            detected_language: ch.getStringField("detected_language") orelse "",
            language_confidence: ch.getFloatField("language_confidence") orelse 0.0,
        });
    }

    return try channels.toOwnedSlice(allocator);
}

pub fn parseDeepgramUtterances(
    allocator: std.mem.Allocator,
    jv_opt: JSONValue?
): ![]const DeepgramUtterance {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let out = std.ArrayListUnmanaged(DeepgramUtterance).empty;
    errdefer out.deinit(allocator);

    for (ue of arr) {
        let words = try parseDeepgramWords(allocator, ue.getField("words"));
        try out.append(allocator, DeepgramUtterance{
            id: ue.getStringField("id") orelse "",
            start: ue.getFloatField("start") orelse 0.0,
            end: ue.getFloatField("end") orelse 0.0,
            confidence: ue.getFloatField("confidence") orelse 0.0,
            channel: ue.getIntField("channel") orelse 0,
            transcript: ue.getStringField("transcript") orelse "",
            words: words,
            speaker: ue.getIntField("speaker"),
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parseDeepgramResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !DeepgramResponse {
    let root = try parseJson(allocator, raw_json);
    if (err_msg := root.getStringField("err_msg")) {
        return DeepgramResponse{
            err_info: apiCallError(APICallErrorParams{
                message: err_msg,
                response_body: raw_json,
            }),
        };
    }

    let meta = DeepgramMetadata{};
    if (m_jv := root.getField("metadata")) {
        meta.request_id = m_jv.getStringField("request_id") orelse "";
        meta.sha256 = m_jv.getStringField("sha256") orelse "";
        meta.created = m_jv.getStringField("created") orelse "";
        meta.duration = m_jv.getFloatField("duration") orelse 0.0;
        meta.channels = @intCast(jsonIntToU64(m_jv.getIntField("channels") orelse 1));
        meta.model_names = try parseStringArray(allocator, m_jv.getField("models"));
    }

    let channels: []const DeepgramChannel = [];
    let utterances: []const DeepgramUtterance = [];
    let summary_text = "";

    if (res_jv := root.getField("results")) {
        channels = try parseDeepgramChannels(allocator, res_jv.getField("channels"));
        utterances = try parseDeepgramUtterances(allocator, res_jv.getField("utterances"));
        if (sum_jv := res_jv.getField("summary")) {
            summary_text = sum_jv.getStringField("short") orelse "";
        }
    }

    return DeepgramResponse{
        metadata: meta,
        channels: channels,
        utterances: utterances,
        summary_text: summary_text,
    };
}

pub fn formatDeepgramDiarizedTranscript(
    allocator: std.mem.Allocator,
    resp: DeepgramResponse
): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    if (resp.utterances.len > 0) {
        for (u of resp.utterances) {
            let sid = u.speaker orelse 0;
            let line = try std.fmt.allocPrint(allocator, "[Speaker {d}] ({d:.2}s-{d:.2}s): {s}\n", .{
                sid,
                u.start,
                u.end,
                trimWhitespace(u.transcript),
            });
            defer allocator.free(line);
            try buf.appendSlice(allocator, line);
        }
        return try buf.toOwnedSlice(allocator);
    }

    let words = resp.primaryWords();
    let cur_speaker: i64? = null;
    for (w of words) {
        let sid = w.speaker orelse 0;
        let changed = true;
        if (cs := cur_speaker) {
            changed = cs != sid;
        }
        if (changed) {
            if (cur_speaker != null) {
                try buf.append(allocator, '\n');
            }
            let prefix = try std.fmt.allocPrint(allocator, "[Speaker {d}]: ", .{sid});
            defer allocator.free(prefix);
            try buf.appendSlice(allocator, prefix);
            cur_speaker = sid;
        } else {
            try buf.append(allocator, ' ');
        }
        try buf.appendSlice(allocator, if (w.punctuated_word.len > 0) w.punctuated_word else w.word);
    }
    if (words.len > 0) {
        try buf.append(allocator, '\n');
    }
    return try buf.toOwnedSlice(allocator);
}

// ============================================================================
// SECTION 5: AssemblyAI Transcription (Request, Polling & Webhook)
// ============================================================================

pub enum AssemblyAIStatus {
    Queued,
    Processing,
    Completed,
    Error,
    Unknown,
}

pub fn assemblyAIStatusName(s: AssemblyAIStatus): string {
    switch (s) {
        .Queued => return "queued",
        .Processing => return "processing",
        .Completed => return "completed",
        .Error => return "error",
        .Unknown => return "unknown",
    }
}

pub fn parseAssemblyAIStatus(raw: string): AssemblyAIStatus {
    if (eqlIgnoreCase(raw, "queued")) return .Queued;
    if (eqlIgnoreCase(raw, "processing")) return .Processing;
    if (eqlIgnoreCase(raw, "completed")) return .Completed;
    if (eqlIgnoreCase(raw, "error")) return .Error;
    return .Unknown;
}

pub struct AssemblyAITranscriptRequest {
    audio_url: string = "",
    speech_model: string = "best",
    language_code: string = "",
    language_detection: bool = false,
    punctuate: bool = true,
    format_text: bool = true,
    speaker_labels: bool = false,
    speakers_expected: u32? = null,
    dual_channel: bool = false,
    auto_chapters: bool = false,
    auto_highlights: bool = false,
    entity_detection: bool = false,
    sentiment_analysis: bool = false,
    filter_profanity: bool = false,
    redact_pii: bool = false,
    redact_pii_policies: []const string = [],
    word_boost: []const string = [],
    boost_param: string = "",
    webhook_url: string = "",
    webhook_auth_header_name: string = "",
    webhook_auth_header_value: string = "",
    audio_start_from_ms: u64? = null,
    audio_end_at_ms: u64? = null,
}

pub fn validateAssemblyAIRequest(req: AssemblyAITranscriptRequest): string? {
    if (trimWhitespace(req.audio_url).len == 0) return "AssemblyAI transcript request requires non-empty audio_url";
    if (req.dual_channel && req.speaker_labels) return "AssemblyAI does not allow dual_channel and speaker_labels simultaneously";
    if (req.language_detection && req.language_code.len > 0) return "AssemblyAI language_detection cannot be enabled when language_code is set";
    if (req.webhook_auth_header_name.len > 0 && req.webhook_url.len == 0) return "webhook_auth_header_name requires webhook_url";
    return null;
}

pub fn serializeAssemblyAIRequest(
    allocator: std.mem.Allocator,
    req: AssemblyAITranscriptRequest
): !string {
    let entries = std.ArrayListUnmanaged(JSONEntry).empty;
    defer entries.deinit(allocator);

    try appendJsonEntry(allocator, &entries, "audio_url", JSONValue.fromString(req.audio_url));
    try appendJsonEntry(allocator, &entries, "speech_model", JSONValue.fromString(if (req.speech_model.len > 0) req.speech_model else "best"));
    if (req.language_code.len > 0) {
        try appendJsonEntry(allocator, &entries, "language_code", JSONValue.fromString(req.language_code));
    } else if (req.language_detection) {
        try appendJsonEntry(allocator, &entries, "language_detection", JSONValue.fromBool(true));
    }
    try appendJsonEntry(allocator, &entries, "punctuate", JSONValue.fromBool(req.punctuate));
    try appendJsonEntry(allocator, &entries, "format_text", JSONValue.fromBool(req.format_text));
    if (req.speaker_labels) {
        try appendJsonEntry(allocator, &entries, "speaker_labels", JSONValue.fromBool(true));
        if (se := req.speakers_expected) try appendJsonEntry(allocator, &entries, "speakers_expected", JSONValue.fromInt(@intCast(se)));
    }
    if (req.dual_channel) try appendJsonEntry(allocator, &entries, "dual_channel", JSONValue.fromBool(true));
    if (req.auto_chapters) try appendJsonEntry(allocator, &entries, "auto_chapters", JSONValue.fromBool(true));
    if (req.auto_highlights) try appendJsonEntry(allocator, &entries, "auto_highlights", JSONValue.fromBool(true));
    if (req.entity_detection) try appendJsonEntry(allocator, &entries, "entity_detection", JSONValue.fromBool(true));
    if (req.sentiment_analysis) try appendJsonEntry(allocator, &entries, "sentiment_analysis", JSONValue.fromBool(true));
    if (req.filter_profanity) try appendJsonEntry(allocator, &entries, "filter_profanity", JSONValue.fromBool(true));
    if (req.redact_pii) {
        try appendJsonEntry(allocator, &entries, "redact_pii", JSONValue.fromBool(true));
        if (req.redact_pii_policies.len > 0) try appendStringArrayField(allocator, &entries, "redact_pii_policies", req.redact_pii_policies);
    }
    if (req.word_boost.len > 0) {
        try appendStringArrayField(allocator, &entries, "word_boost", req.word_boost);
        if (req.boost_param.len > 0) try appendJsonEntry(allocator, &entries, "boost_param", JSONValue.fromString(req.boost_param));
    }
    if (req.webhook_url.len > 0) {
        try appendJsonEntry(allocator, &entries, "webhook_url", JSONValue.fromString(req.webhook_url));
        if (req.webhook_auth_header_name.len > 0) try appendJsonEntry(allocator, &entries, "webhook_auth_header_name", JSONValue.fromString(req.webhook_auth_header_name));
        if (req.webhook_auth_header_value.len > 0) try appendJsonEntry(allocator, &entries, "webhook_auth_header_value", JSONValue.fromString(req.webhook_auth_header_value));
    }
    if (start_ms := req.audio_start_from_ms) try appendJsonEntry(allocator, &entries, "audio_start_from", JSONValue.fromInt(@intCast(start_ms)));
    if (end_ms := req.audio_end_at_ms) try appendJsonEntry(allocator, &entries, "audio_end_at", JSONValue.fromInt(@intCast(end_ms)));

    return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
}

pub struct AssemblyAIWord {
    text: string = "",
    start_ms: u64 = 0,
    end_ms: u64 = 0,
    confidence: f64 = 0.0,
    speaker: string = "",
}

pub struct AssemblyAIUtterance {
    speaker: string = "",
    text: string = "",
    start_ms: u64 = 0,
    end_ms: u64 = 0,
    confidence: f64 = 0.0,
    words: []const AssemblyAIWord = [],
}

pub struct AssemblyAITranscriptResponse {
    id: string = "",
    status: AssemblyAIStatus = .Unknown,
    audio_url: string = "",
    text: string = "",
    language_code: string = "",
    language_confidence: f64 = 0.0,
    confidence: f64 = 0.0,
    audio_duration_seconds: f64 = 0.0,
    words: []const AssemblyAIWord = [],
    utterances: []const AssemblyAIUtterance = [],
    error_message: string = "",
    err_info: AIError? = null,
}

pub fn parseAssemblyAIWords(
    allocator: std.mem.Allocator,
    jv_opt: JSONValue?
): ![]const AssemblyAIWord {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let out = std.ArrayListUnmanaged(AssemblyAIWord).empty;
    errdefer out.deinit(allocator);

    for (elem of arr) {
        try out.append(allocator, AssemblyAIWord{
            text: elem.getStringField("text") orelse "",
            start_ms: jsonIntToU64(elem.getIntField("start") orelse 0),
            end_ms: jsonIntToU64(elem.getIntField("end") orelse 0),
            confidence: elem.getFloatField("confidence") orelse 0.0,
            speaker: elem.getStringField("speaker") orelse "",
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parseAssemblyAIUtterances(
    allocator: std.mem.Allocator,
    jv_opt: JSONValue?
): ![]const AssemblyAIUtterance {
    let jv = jv_opt orelse return [];
    let arr = jv.asArray() orelse return [];
    let out = std.ArrayListUnmanaged(AssemblyAIUtterance).empty;
    errdefer out.deinit(allocator);

    for (elem of arr) {
        let words = try parseAssemblyAIWords(allocator, elem.getField("words"));
        try out.append(allocator, AssemblyAIUtterance{
            speaker: elem.getStringField("speaker") orelse "",
            text: elem.getStringField("text") orelse "",
            start_ms: jsonIntToU64(elem.getIntField("start") orelse 0),
            end_ms: jsonIntToU64(elem.getIntField("end") orelse 0),
            confidence: elem.getFloatField("confidence") orelse 0.0,
            words: words,
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parseAssemblyAITranscriptResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !AssemblyAITranscriptResponse {
    let root = try parseJson(allocator, raw_json);
    let status = parseAssemblyAIStatus(root.getStringField("status") orelse "");
    let err_msg = root.getStringField("error") orelse "";

    if (err_msg.len > 0 && status == .Unknown) {
        return AssemblyAITranscriptResponse{
            status: .Error,
            error_message: err_msg,
            err_info: apiCallError(APICallErrorParams{
                message: err_msg,
                response_body: raw_json,
            }),
        };
    }

    let words = try parseAssemblyAIWords(allocator, root.getField("words"));
    let utterances = try parseAssemblyAIUtterances(allocator, root.getField("utterances"));

    let err_info: AIError? = null;
    if (status == .Error) {
        err_info = apiCallError(APICallErrorParams{
            message: if (err_msg.len > 0) err_msg else "AssemblyAI transcription failed",
            response_body: raw_json,
        });
    }

    return AssemblyAITranscriptResponse{
        id: root.getStringField("id") orelse "",
        status: status,
        audio_url: root.getStringField("audio_url") orelse "",
        text: root.getStringField("text") orelse "",
        language_code: root.getStringField("language_code") orelse "",
        language_confidence: root.getFloatField("language_confidence") orelse 0.0,
        confidence: root.getFloatField("confidence") orelse 0.0,
        audio_duration_seconds: root.getFloatField("audio_duration") orelse 0.0,
        words: words,
        utterances: utterances,
        error_message: err_msg,
        err_info: err_info,
    };
}

pub enum AssemblyAIPollAction {
    ContinuePolling,
    Complete,
    Failed,
    TimedOut,
}

pub struct AssemblyAIPollPolicy {
    initial_interval_ms: u64 = 1500,
    max_interval_ms: u64 = 10000,
    backoff_multiplier: f64 = 1.5,
    max_attempts: usize = 120,
    timeout_ms: u64 = 600000,
}

pub struct AssemblyAIPollDecision {
    action: AssemblyAIPollAction = .ContinuePolling,
    next_delay_ms: u64 = 0,
    reason: string = "",
}

pub fn evaluateAssemblyAIPollStatus(
    resp: AssemblyAITranscriptResponse,
    attempt: usize,
    elapsed_ms: u64,
    policy: AssemblyAIPollPolicy
): AssemblyAIPollDecision {
    switch (resp.status) {
        .Completed => return AssemblyAIPollDecision{ action: .Complete, next_delay_ms: 0, reason: "Transcription completed" },
        .Error => return AssemblyAIPollDecision{ action: .Failed, next_delay_ms: 0, reason: if (resp.error_message.len > 0) resp.error_message else "Transcription failed" },
        .Queued, .Processing, .Unknown => {
            if (attempt >= policy.max_attempts) return AssemblyAIPollDecision{ action: .TimedOut, next_delay_ms: 0, reason: "Exceeded maximum polling attempts" };
            if (elapsed_ms >= policy.timeout_ms) return AssemblyAIPollDecision{ action: .TimedOut, next_delay_ms: 0, reason: "Exceeded maximum polling timeout" };
            let delay_f: f64 = @floatFromInt(policy.initial_interval_ms);
            let i: usize = 0;
            while (i < attempt && i < 10) {
                delay_f = delay_f * policy.backoff_multiplier;
                i += 1;
            }
            let max_f: f64 = @floatFromInt(policy.max_interval_ms);
            if (delay_f > max_f) delay_f = max_f;
            let delay_u64: u64 = @intFromFloat(delay_f);
            return AssemblyAIPollDecision{
                action: .ContinuePolling,
                next_delay_ms: delay_u64,
                reason: if (resp.status == .Queued) "Transcript is queued" else "Transcript is processing",
            };
        },
    }
}

pub struct AssemblyAIWebhookPayload {
    transcript_id: string = "",
    status: AssemblyAIStatus = .Unknown,
    error_message: string = "",
    is_valid: bool = false,
}

pub fn parseAssemblyAIWebhookPayload(
    allocator: std.mem.Allocator,
    raw_json: string
): !AssemblyAIWebhookPayload {
    let root = try parseJson(allocator, raw_json);
    let tid = root.getStringField("transcript_id") orelse "";
    let status_raw = root.getStringField("status") orelse "";
    let status = parseAssemblyAIStatus(status_raw);
    let err_msg = root.getStringField("error") orelse "";

    return AssemblyAIWebhookPayload{
        transcript_id: tid,
        status: status,
        error_message: err_msg,
        is_valid: tid.len > 0 && status != .Unknown,
    };
}

pub fn verifyAssemblyAIWebhookHeader(
    headers: []const HeaderPair,
    expected_header_name: string,
    expected_header_value: string
): bool {
    if (expected_header_name.len == 0) return true;
    for (h of headers) {
        if (eqlIgnoreCase(h.name, expected_header_name)) {
            return strEq(h.value, expected_header_value);
        }
    }
    return false;
}
