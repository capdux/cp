// packages/@cap/ai-media/src/providers.cp
// Multi-Provider AI Media Protocol Builders & Parsers:
//   - Gemini (generativelanguage.googleapis.com Imagen / Gemini Flash Image)
//   - Seedream (Volcengine Ark / OpenAI-compatible image generation & edit)
//   - ComfyUI (KSampler / Checkpoint / ControlNet / VAEEncodeForInpaint workflow graph + /prompt & /history/{id})
// 100% Pure Safe CP Strict-RAII (0 zig{}, 0 var, 0 anyopaque, 0 raw allocs, 0 unmanaged containers).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, RaiiColError } from "cap:col";
import { stripDataUri, decodeBase64, ImageFormat } from "./inpaint.cp";

pub const DEFAULT_GEMINI_BASE_URL: []const u8 = "https://generativelanguage.googleapis.com/v1beta";
pub const DEFAULT_GEMINI_MODEL: []const u8 = "gemini-3-pro-image-preview";
pub const DEFAULT_GEMINI_FALLBACK_MODEL: []const u8 = "gemini-2.5-flash-image";

pub const DEFAULT_SEEDREAM_BASE_URL: []const u8 = "https://ark.cn-beijing.volces.com/api/v3";
pub const DEFAULT_SEEDREAM_MODEL: []const u8 = "doubao-seedream-3-0-t2i-250415";

pub const DEFAULT_COMFYUI_BASE_URL: []const u8 = "http://127.0.0.1:8188";
pub const DEFAULT_COMFYUI_CHECKPOINT: []const u8 = "sd_xl_base_1.0.safetensors";

pub err ProviderError {
    OutOfMemory,
    InvalidConfig,
    MissingApiKey,
    InvalidRequest,
    InvalidResponse,
    ApiError,
    NoImageInResponse,
    UnsupportedOperation,
    HttpFailed,
}

/// Supported image generation / inpainting backends.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MediaProvider: u8 {
    Gemini = 0,
    Seedream = 1,
    ComfyUI = 2,

    fn asStr(): []const u8 {
        return switch (_) {
            .Gemini => "gemini",
            .Seedream => "seedream",
            .ComfyUI => "comfyui",
        };
    }

    static fn parse(s: []const u8): MediaProvider? {
        if (std.mem.eql(u8, s, "gemini")) return .Gemini;
        if (std.mem.eql(u8, s, "seedream") || std.mem.eql(u8, s, "ark")) return .Seedream;
        if (std.mem.eql(u8, s, "comfyui") || std.mem.eql(u8, s, "comfy")) return .ComfyUI;
        return null;
    }
}

/// Media pipeline operation kind.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MediaOperation: u8 {
    Generate = 0,
    Inpaint = 1,

    fn asStr(): []const u8 {
        return switch (_) {
            .Generate => "generate",
            .Inpaint => "inpaint",
        };
    }
}

/// Owned inline Base64 image attachment (mime + raw base64 payload without data URI prefix).
pub struct InlineImageRef {
    pub alloc: std.mem.Allocator,
    pub mime_type: OwnedStr,
    pub b64_data: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator, mime_or_empty: []const u8, b64_or_data_uri: []const u8): InlineImageRef ! ProviderError {
        const parts = stripDataUri(b64_or_data_uri);
        const eff_mime = if (mime_or_empty.len > 0) mime_or_empty else parts.mime;
        let m = OwnedStr.fromSlice(alloc, eff_mime) catch return ProviderError.OutOfMemory;
        errdefer m.deinit();
        let d = OwnedStr.fromSlice(alloc, parts.b64) catch return ProviderError.OutOfMemory;
        return InlineImageRef{
            alloc: alloc,
            mime_type: m,
            b64_data: d,
        };
    }

    pub fn isEmpty(): bool {
        return _.b64_data.isEmpty();
    }

    pub fn clone(alloc: std.mem.Allocator): InlineImageRef ! ProviderError {
        return InlineImageRef.init(alloc, _.mime_type.asSlice(), _.b64_data.asSlice());
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.mime_type.~init();
        _.b64_data.~init();
    }
}

/// Materialized HTTP request plan produced by provider payload builders (supports dry-run & live execution).
pub struct ProviderHttpPlan {
    pub alloc: std.mem.Allocator,
    pub provider: MediaProvider = MediaProvider.Gemini,
    pub method: OwnedStr,
    pub url: OwnedStr,
    pub auth_header: OwnedStr,
    pub content_type: OwnedStr,
    pub body_json: OwnedStr,
    pub model_name: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator, provider: MediaProvider): ProviderHttpPlan ! ProviderError {
        let m = OwnedStr.fromSlice(alloc, "POST") catch return ProviderError.OutOfMemory;
        errdefer m.deinit();
        let ct = OwnedStr.fromSlice(alloc, "application/json") catch return ProviderError.OutOfMemory;
        return ProviderHttpPlan{
            alloc: alloc,
            provider: provider,
            method: m,
            url: OwnedStr.init(alloc),
            auth_header: OwnedStr.init(alloc),
            content_type: ct,
            body_json: OwnedStr.init(alloc),
            model_name: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.method.~init();
        _.url.~init();
        _.auth_header.~init();
        _.content_type.~init();
        _.body_json.~init();
        _.model_name.~init();
    }
}

/// Unified parsed output returned by Gemini, Seedream, or ComfyUI response extractors.
pub struct ProviderMediaOutput {
    pub alloc: std.mem.Allocator,
    pub provider: MediaProvider = MediaProvider.Gemini,
    pub model_used: OwnedStr,
    pub mime_type: OwnedStr,
    pub image_b64: OwnedStr,
    pub image_url: OwnedStr,
    pub text_note: OwnedStr,
    pub prompt_id: OwnedStr,
    pub image_filename: OwnedStr,
    pub image_subfolder: OwnedStr,
    pub image_folder_type: OwnedStr,
    pub completed: bool = false,

    pub static fn init(alloc: std.mem.Allocator, provider: MediaProvider): ProviderMediaOutput {
        return ProviderMediaOutput{
            alloc: alloc,
            provider: provider,
            model_used: OwnedStr.init(alloc),
            mime_type: OwnedStr.init(alloc),
            image_b64: OwnedStr.init(alloc),
            image_url: OwnedStr.init(alloc),
            text_note: OwnedStr.init(alloc),
            prompt_id: OwnedStr.init(alloc),
            image_filename: OwnedStr.init(alloc),
            image_subfolder: OwnedStr.init(alloc),
            image_folder_type: OwnedStr.init(alloc),
            completed: false,
        };
    }

    pub fn hasImage(): bool {
        return !_.image_b64.isEmpty() || !_.image_url.isEmpty() || !_.image_filename.isEmpty();
    }

    pub fn decodeImageBytes(alloc: std.mem.Allocator): OwnedBytes ! ProviderError {
        if (_.image_b64.isEmpty()) return ProviderError.NoImageInResponse;
        return decodeBase64(alloc, _.image_b64.asSlice()) catch return ProviderError.InvalidResponse;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.model_used.~init();
        _.mime_type.~init();
        _.image_b64.~init();
        _.image_url.~init();
        _.text_note.~init();
        _.prompt_id.~init();
        _.image_filename.~init();
        _.image_subfolder.~init();
        _.image_folder_type.~init();
    }
}

// ============================================================================
// Strict-RAII JSON Escaping & Field Extraction Helpers
// ============================================================================

/// Appends a RFC 8259 JSON-escaped quoted string to `out`.
pub fn appendJsonEscaped(out: *OwnedStr, s: []const u8): void ! ProviderError {
    out.appendByte('"') catch return ProviderError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '"') {
            out.appendSlice("\\\"") catch return ProviderError.OutOfMemory;
        } else if (b == '\\') {
            out.appendSlice("\\\\") catch return ProviderError.OutOfMemory;
        } else if (b == '\n') {
            out.appendSlice("\\n") catch return ProviderError.OutOfMemory;
        } else if (b == '\r') {
            out.appendSlice("\\r") catch return ProviderError.OutOfMemory;
        } else if (b == '\t') {
            out.appendSlice("\\t") catch return ProviderError.OutOfMemory;
        } else if (b < 32) {
            out.appendFmt("\\u{x:0>4}", .{ b }) catch return ProviderError.OutOfMemory;
        } else {
            out.appendByte(b) catch return ProviderError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return ProviderError.OutOfMemory;
}

fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) : (i += 1) {}
    return i;
}

fn skipJsonString(s: []const u8, start: usize): usize {
    if (start >= s.len || s[start] != '"') return start;
    let i = start + 1;
    while (i < s.len) {
        if (s[i] == '\\' && i + 1 < s.len) {
            i += 2;
            continue;
        }
        if (s[i] == '"') return i + 1;
        i += 1;
    }
    return s.len;
}

/// Finds the value start offset of `"key": <val>` anywhere in `json` at or after `from_pos`.
pub fn findJsonKeyValuePos(json: []const u8, from_pos: usize, key: []const u8): usize? {
    let i = from_pos;
    while (i < json.len) {
        if (json[i] == '"') {
            const k_start = i + 1;
            const after_q = skipJsonString(json, i);
            if (after_q <= k_start) break;
            const k_end = after_q - 1;
            const colon_pos = skipWs(json, after_q);
            if (colon_pos < json.len && json[colon_pos] == ':') {
                if (std.mem.eql(u8, json[k_start..k_end], key)) {
                    return skipWs(json, colon_pos + 1);
                }
            }
            i = after_q;
            continue;
        }
        i += 1;
    }
    return null;
}

/// Unescapes a JSON string literal starting at `pos` into `out`.
pub fn parseJsonStringAtInto(out: *OwnedStr, json: []const u8, pos: usize): bool ! ProviderError {
    if (pos >= json.len || json[pos] != '"') return false;
    out.clearRetainingCapacity();
    let i = pos + 1;
    while (i < json.len) {
        const c = json[i];
        if (c == '"') return true;
        if (c == '\\' && i + 1 < json.len) {
            const nxt = json[i + 1];
            if (nxt == '"') {
                out.appendByte('"') catch return ProviderError.OutOfMemory;
                i += 2;
            } else if (nxt == '\\') {
                out.appendByte('\\') catch return ProviderError.OutOfMemory;
                i += 2;
            } else if (nxt == '/') {
                out.appendByte('/') catch return ProviderError.OutOfMemory;
                i += 2;
            } else if (nxt == 'n') {
                out.appendByte('\n') catch return ProviderError.OutOfMemory;
                i += 2;
            } else if (nxt == 'r') {
                out.appendByte('\r') catch return ProviderError.OutOfMemory;
                i += 2;
            } else if (nxt == 't') {
                out.appendByte('\t') catch return ProviderError.OutOfMemory;
                i += 2;
            } else if (nxt == 'u' && i + 5 < json.len) {
                const hex = json[i + 2 .. i + 6];
                const cp = std.fmt.parseInt(u16, hex, 16) catch 0x3F;
                out.appendByte(if (cp < 128) (cp as u8) else '?') catch return ProviderError.OutOfMemory;
                i += 6;
            } else {
                out.appendByte(nxt) catch return ProviderError.OutOfMemory;
                i += 2;
            }
            continue;
        }
        out.appendByte(c) catch return ProviderError.OutOfMemory;
        i += 1;
    }
    out.clearRetainingCapacity();
    return false;
}

/// Extracts the first string value for `"key"` starting at or after `from_pos` into `out`.
pub fn extractJsonStringInto(out: *OwnedStr, json: []const u8, from_pos: usize, key: []const u8): bool ! ProviderError {
    const val_pos = findJsonKeyValuePos(json, from_pos, key) orelse return false;
    return parseJsonStringAtInto(out, json, val_pos);
}

fn trimTrailingSlashes(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 1 && s[end - 1] == '/') : (end -= 1) {}
    return s[0..end];
}

// ============================================================================
// Provider 1: Google Gemini (Imagen / Gemini Flash Image)
// ============================================================================

pub struct GeminiConfig {
    pub alloc: std.mem.Allocator,
    pub api_key: OwnedStr,
    pub model: OwnedStr,
    pub fallback_model: OwnedStr,
    pub base_url: OwnedStr,
    pub aspect_ratio: OwnedStr,
    pub timeout_sec: u32 = 95,

    pub static fn init(alloc: std.mem.Allocator, api_key: []const u8): GeminiConfig ! ProviderError {
        let k = OwnedStr.fromSlice(alloc, api_key) catch return ProviderError.OutOfMemory;
        errdefer k.deinit();
        let m = OwnedStr.fromSlice(alloc, DEFAULT_GEMINI_MODEL) catch return ProviderError.OutOfMemory;
        errdefer m.deinit();
        let fm = OwnedStr.fromSlice(alloc, DEFAULT_GEMINI_FALLBACK_MODEL) catch return ProviderError.OutOfMemory;
        errdefer fm.deinit();
        let bu = OwnedStr.fromSlice(alloc, DEFAULT_GEMINI_BASE_URL) catch return ProviderError.OutOfMemory;
        errdefer bu.deinit();
        let ar = OwnedStr.fromSlice(alloc, "1:1") catch return ProviderError.OutOfMemory;
        return GeminiConfig{
            alloc: alloc,
            api_key: k,
            model: m,
            fallback_model: fm,
            base_url: bu,
            aspect_ratio: ar,
            timeout_sec: 95,
        };
    }

    pub fn isConfigured(): bool {
        return !_.api_key.isEmpty() && !_.model.isEmpty();
    }

    pub fn setModel(*_, model: []const u8): void ! ProviderError {
        _.model.clearRetainingCapacity();
        _.model.appendSlice(model) catch return ProviderError.OutOfMemory;
    }

    pub fn setFallbackModel(*_, model: []const u8): void ! ProviderError {
        _.fallback_model.clearRetainingCapacity();
        _.fallback_model.appendSlice(model) catch return ProviderError.OutOfMemory;
    }

    pub fn setBaseUrl(*_, url: []const u8): void ! ProviderError {
        _.base_url.clearRetainingCapacity();
        _.base_url.appendSlice(trimTrailingSlashes(url)) catch return ProviderError.OutOfMemory;
    }

    pub fn setAspectRatio(*_, ratio: []const u8): void ! ProviderError {
        _.aspect_ratio.clearRetainingCapacity();
        _.aspect_ratio.appendSlice(ratio) catch return ProviderError.OutOfMemory;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.api_key.~init();
        _.model.~init();
        _.fallback_model.~init();
        _.base_url.~init();
        _.aspect_ratio.~init();
    }
}

/// Builds `https://generativelanguage.googleapis.com/v1beta/models/<model>:generateContent?key=<api_key>`.
pub fn buildGeminiEndpointUrl(
    alloc: std.mem.Allocator,
    cfg: GeminiConfig,
    model_override: []const u8,
): OwnedStr ! ProviderError {
    if (cfg.api_key.isEmpty()) return ProviderError.MissingApiKey;
    const model = if (model_override.len > 0) model_override else cfg.model.asSlice();
    if (model.len == 0) return ProviderError.InvalidConfig;
    const base = trimTrailingSlashes(cfg.base_url.asSlice());
    let url = OwnedStr.init(alloc);
    url.appendFmt("{s}/models/{s}:generateContent?key={s}", .{ base, model, cfg.api_key.asSlice() }) catch return ProviderError.OutOfMemory;
    return url;
}

/// Builds a Gemini `generateContent` JSON request payload with prompt text + optional `inlineData` images.
pub fn buildGeminiGeneratePayload(
    alloc: std.mem.Allocator,
    prompt: []const u8,
    aspect_ratio: []const u8,
    refs: []const InlineImageRef,
    include_image_config: bool,
): OwnedStr ! ProviderError {
    if (prompt.len == 0) return ProviderError.InvalidRequest;
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"contents\":[{\"role\":\"user\",\"parts\":[{\"text\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, prompt)?;
    out.appendByte('}') catch return ProviderError.OutOfMemory;

    let i: usize = 0;
    while (i < refs.len) : (i += 1) {
        if (refs[i].isEmpty()) continue;
        out.appendSlice(",{\"inlineData\":{\"mimeType\":") catch return ProviderError.OutOfMemory;
        appendJsonEscaped(*out, refs[i].mime_type.asSlice())?;
        out.appendSlice(",\"data\":") catch return ProviderError.OutOfMemory;
        appendJsonEscaped(*out, refs[i].b64_data.asSlice())?;
        out.appendSlice("}}") catch return ProviderError.OutOfMemory;
    }

    out.appendSlice("]}],\"generationConfig\":{\"responseModalities\":[\"IMAGE\"]") catch return ProviderError.OutOfMemory;
    if (include_image_config && aspect_ratio.len > 0) {
        out.appendSlice(",\"imageConfig\":{\"aspectRatio\":") catch return ProviderError.OutOfMemory;
        appendJsonEscaped(*out, aspect_ratio)?;
        out.appendByte('}') catch return ProviderError.OutOfMemory;
    }
    out.appendSlice("}}") catch return ProviderError.OutOfMemory;
    return out;
}

/// Builds a Gemini masked-inpainting `generateContent` payload (prompt + base image + mask + optional product ref).
pub fn buildGeminiInpaintPayload(
    alloc: std.mem.Allocator,
    prompt: []const u8,
    base_image: InlineImageRef,
    mask_image: InlineImageRef,
    ref_product: InlineImageRef?,
    aspect_ratio: []const u8,
): OwnedStr ! ProviderError {
    if (prompt.len == 0 || base_image.isEmpty() || mask_image.isEmpty()) {
        return ProviderError.InvalidRequest;
    }
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"contents\":[{\"role\":\"user\",\"parts\":[{\"text\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, prompt)?;
    out.appendSlice("},{\"inlineData\":{\"mimeType\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, base_image.mime_type.asSlice())?;
    out.appendSlice(",\"data\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, base_image.b64_data.asSlice())?;
    out.appendSlice("}},{\"inlineData\":{\"mimeType\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, mask_image.mime_type.asSlice())?;
    out.appendSlice(",\"data\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, mask_image.b64_data.asSlice())?;
    out.appendSlice("}}") catch return ProviderError.OutOfMemory;

    if (ref_p := ref_product) {
        if (!ref_p.isEmpty()) {
            out.appendSlice(",{\"inlineData\":{\"mimeType\":") catch return ProviderError.OutOfMemory;
            appendJsonEscaped(*out, ref_p.mime_type.asSlice())?;
            out.appendSlice(",\"data\":") catch return ProviderError.OutOfMemory;
            appendJsonEscaped(*out, ref_p.b64_data.asSlice())?;
            out.appendSlice("}}") catch return ProviderError.OutOfMemory;
        }
    }

    out.appendSlice("]}],\"generationConfig\":{\"responseModalities\":[\"IMAGE\"]") catch return ProviderError.OutOfMemory;
    if (aspect_ratio.len > 0) {
        out.appendSlice(",\"imageConfig\":{\"aspectRatio\":") catch return ProviderError.OutOfMemory;
        appendJsonEscaped(*out, aspect_ratio)?;
        out.appendByte('}') catch return ProviderError.OutOfMemory;
    }
    out.appendSlice("}}") catch return ProviderError.OutOfMemory;
    return out;
}

/// Builds a complete Gemini `ProviderHttpPlan` for generation.
pub fn buildGeminiGeneratePlan(
    alloc: std.mem.Allocator,
    cfg: GeminiConfig,
    prompt: []const u8,
    aspect_ratio: []const u8,
    refs: []const InlineImageRef,
    model_override: []const u8,
): ProviderHttpPlan ! ProviderError {
    let plan = ProviderHttpPlan.init(alloc, MediaProvider.Gemini)?;
    errdefer plan.deinit();

    let url = buildGeminiEndpointUrl(alloc, cfg, model_override)?;
    defer url.deinit();
    plan.url.appendSlice(url.asSlice()) catch return ProviderError.OutOfMemory;

    const eff_ratio = if (aspect_ratio.len > 0) aspect_ratio else cfg.aspect_ratio.asSlice();
    let body = buildGeminiGeneratePayload(alloc, prompt, eff_ratio, refs, true)?;
    defer body.deinit();
    plan.body_json.appendSlice(body.asSlice()) catch return ProviderError.OutOfMemory;

    const model_name = if (model_override.len > 0) model_override else cfg.model.asSlice();
    plan.model_name.appendSlice(model_name) catch return ProviderError.OutOfMemory;
    return plan;
}

/// Builds a complete Gemini `ProviderHttpPlan` for masked inpainting.
pub fn buildGeminiInpaintPlan(
    alloc: std.mem.Allocator,
    cfg: GeminiConfig,
    prompt: []const u8,
    base_image: InlineImageRef,
    mask_image: InlineImageRef,
    ref_product: InlineImageRef?,
    aspect_ratio: []const u8,
): ProviderHttpPlan ! ProviderError {
    let plan = ProviderHttpPlan.init(alloc, MediaProvider.Gemini)?;
    errdefer plan.deinit();

    let url = buildGeminiEndpointUrl(alloc, cfg, "")?;
    defer url.deinit();
    plan.url.appendSlice(url.asSlice()) catch return ProviderError.OutOfMemory;

    const eff_ratio = if (aspect_ratio.len > 0) aspect_ratio else "1:1";
    let body = buildGeminiInpaintPayload(alloc, prompt, base_image, mask_image, ref_product, eff_ratio)?;
    defer body.deinit();
    plan.body_json.appendSlice(body.asSlice()) catch return ProviderError.OutOfMemory;
    plan.model_name.appendSlice(cfg.model.asSlice()) catch return ProviderError.OutOfMemory;
    return plan;
}

/// Extracts candidate `inlineData`/`inline_data` image bytes and optional `text` note from a Gemini response.
pub fn parseGeminiResponse(
    alloc: std.mem.Allocator,
    response_json: []const u8,
    model_used: []const u8,
): ProviderMediaOutput ! ProviderError {
    if (response_json.len < 2) return ProviderError.InvalidResponse;

    // Detect API error object (`"error": { "message": ... }`)
    if (err_pos := findJsonKeyValuePos(response_json, 0, "error")) {
        if (err_pos < response_json.len && response_json[err_pos] == '{') {
            return ProviderError.ApiError;
        }
    }

    let out = ProviderMediaOutput.init(alloc, MediaProvider.Gemini);
    errdefer out.deinit();
    out.model_used.appendSlice(if (model_used.len > 0) model_used else DEFAULT_GEMINI_MODEL) catch return ProviderError.OutOfMemory;

    // Optional text commentary in candidates
    * = extractJsonStringInto(*out.text_note, response_json, 0, "text")?;

    // Locate `inlineData` or `inline_data`
    const inline_pos_opt = findJsonKeyValuePos(response_json, 0, "inlineData") orelse
        findJsonKeyValuePos(response_json, 0, "inline_data");
    if (inline_pos := inline_pos_opt) {
        let got_mime = extractJsonStringInto(*out.mime_type, response_json, inline_pos, "mimeType")?;
        if (!got_mime) {
            got_mime = extractJsonStringInto(*out.mime_type, response_json, inline_pos, "mime_type")?;
        }
        if (!got_mime) {
            out.mime_type.appendSlice("image/png") catch return ProviderError.OutOfMemory;
        }
        const got_data = extractJsonStringInto(*out.image_b64, response_json, inline_pos, "data")?;
        if (got_data && !out.image_b64.isEmpty()) {
            out.completed = true;
            return out;
        }
    }

    return ProviderError.NoImageInResponse;
}

// ============================================================================
// Provider 2: Seedream (Volcengine Ark / OpenAI-Compatible Images API)
// ============================================================================

pub struct SeedreamConfig {
    pub alloc: std.mem.Allocator,
    pub api_key: OwnedStr,
    pub model: OwnedStr,
    pub base_url: OwnedStr,
    pub size: OwnedStr,
    pub response_format: OwnedStr,
    pub watermark: bool = false,
    pub timeout_sec: u32 = 90,

    pub static fn init(alloc: std.mem.Allocator, api_key: []const u8): SeedreamConfig ! ProviderError {
        let k = OwnedStr.fromSlice(alloc, api_key) catch return ProviderError.OutOfMemory;
        errdefer k.deinit();
        let m = OwnedStr.fromSlice(alloc, DEFAULT_SEEDREAM_MODEL) catch return ProviderError.OutOfMemory;
        errdefer m.deinit();
        let bu = OwnedStr.fromSlice(alloc, DEFAULT_SEEDREAM_BASE_URL) catch return ProviderError.OutOfMemory;
        errdefer bu.deinit();
        let sz = OwnedStr.fromSlice(alloc, "1024x1024") catch return ProviderError.OutOfMemory;
        errdefer sz.deinit();
        let rf = OwnedStr.fromSlice(alloc, "b64_json") catch return ProviderError.OutOfMemory;
        return SeedreamConfig{
            alloc: alloc,
            api_key: k,
            model: m,
            base_url: bu,
            size: sz,
            response_format: rf,
            watermark: false,
            timeout_sec: 90,
        };
    }

    pub fn isConfigured(): bool {
        return !_.api_key.isEmpty() && !_.model.isEmpty();
    }

    pub fn setModel(*_, model: []const u8): void ! ProviderError {
        _.model.clearRetainingCapacity();
        _.model.appendSlice(model) catch return ProviderError.OutOfMemory;
    }

    pub fn setBaseUrl(*_, url: []const u8): void ! ProviderError {
        _.base_url.clearRetainingCapacity();
        _.base_url.appendSlice(trimTrailingSlashes(url)) catch return ProviderError.OutOfMemory;
    }

    pub fn setSize(*_, size: []const u8): void ! ProviderError {
        _.size.clearRetainingCapacity();
        _.size.appendSlice(size) catch return ProviderError.OutOfMemory;
    }

    pub fn setResponseFormat(*_, fmt: []const u8): void ! ProviderError {
        _.response_format.clearRetainingCapacity();
        _.response_format.appendSlice(fmt) catch return ProviderError.OutOfMemory;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.api_key.~init();
        _.model.~init();
        _.base_url.~init();
        _.size.~init();
        _.response_format.~init();
    }
}

/// Builds a Seedream / Volcengine Ark `/images/generations` HTTP plan.
pub fn buildSeedreamGeneratePlan(
    alloc: std.mem.Allocator,
    cfg: SeedreamConfig,
    prompt: []const u8,
    size_override: []const u8,
    negative_prompt: []const u8,
    seed: u64,
): ProviderHttpPlan ! ProviderError {
    if (cfg.api_key.isEmpty()) return ProviderError.MissingApiKey;
    if (prompt.len == 0) return ProviderError.InvalidRequest;

    let plan = ProviderHttpPlan.init(alloc, MediaProvider.Seedream)?;
    errdefer plan.deinit();

    const base = trimTrailingSlashes(cfg.base_url.asSlice());
    plan.url.appendFmt("{s}/images/generations", .{ base }) catch return ProviderError.OutOfMemory;
    plan.auth_header.appendFmt("Bearer {s}", .{ cfg.api_key.asSlice() }) catch return ProviderError.OutOfMemory;
    plan.model_name.appendSlice(cfg.model.asSlice()) catch return ProviderError.OutOfMemory;

    const eff_size = if (size_override.len > 0) size_override else cfg.size.asSlice();
    plan.body_json.appendSlice("{\"model\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, cfg.model.asSlice())?;
    plan.body_json.appendSlice(",\"prompt\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, prompt)?;
    plan.body_json.appendSlice(",\"size\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, eff_size)?;
    plan.body_json.appendSlice(",\"response_format\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, cfg.response_format.asSlice())?;
    plan.body_json.appendSlice(",\"watermark\":") catch return ProviderError.OutOfMemory;
    plan.body_json.appendSlice(if (cfg.watermark) "true" else "false") catch return ProviderError.OutOfMemory;

    if (negative_prompt.len > 0) {
        plan.body_json.appendSlice(",\"negative_prompt\":") catch return ProviderError.OutOfMemory;
        appendJsonEscaped(*plan.body_json, negative_prompt)?;
    }
    if (seed > 0) {
        plan.body_json.appendFmt(",\"seed\":{d}", .{ seed }) catch return ProviderError.OutOfMemory;
    }
    plan.body_json.appendByte('}') catch return ProviderError.OutOfMemory;
    return plan;
}

/// Builds a Seedream / OpenAI-compatible `/images/edits` HTTP plan with Base64 Data URI image & mask.
pub fn buildSeedreamEditPlan(
    alloc: std.mem.Allocator,
    cfg: SeedreamConfig,
    prompt: []const u8,
    base_image: InlineImageRef,
    mask_image: InlineImageRef?,
    size_override: []const u8,
): ProviderHttpPlan ! ProviderError {
    if (cfg.api_key.isEmpty()) return ProviderError.MissingApiKey;
    if (prompt.len == 0 || base_image.isEmpty()) return ProviderError.InvalidRequest;

    let plan = ProviderHttpPlan.init(alloc, MediaProvider.Seedream)?;
    errdefer plan.deinit();

    const base = trimTrailingSlashes(cfg.base_url.asSlice());
    plan.url.appendFmt("{s}/images/edits", .{ base }) catch return ProviderError.OutOfMemory;
    plan.auth_header.appendFmt("Bearer {s}", .{ cfg.api_key.asSlice() }) catch return ProviderError.OutOfMemory;
    plan.model_name.appendSlice(cfg.model.asSlice()) catch return ProviderError.OutOfMemory;

    let img_uri = OwnedStr.init(alloc);
    defer img_uri.deinit();
    img_uri.appendFmt("data:{s};base64,{s}", .{ base_image.mime_type.asSlice(), base_image.b64_data.asSlice() }) catch return ProviderError.OutOfMemory;

    const eff_size = if (size_override.len > 0) size_override else cfg.size.asSlice();
    plan.body_json.appendSlice("{\"model\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, cfg.model.asSlice())?;
    plan.body_json.appendSlice(",\"prompt\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, prompt)?;
    plan.body_json.appendSlice(",\"image\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, img_uri.asSlice())?;

    if (m := mask_image) {
        if (!m.isEmpty()) {
            let mask_uri = OwnedStr.init(alloc);
            defer mask_uri.deinit();
            mask_uri.appendFmt("data:{s};base64,{s}", .{ m.mime_type.asSlice(), m.b64_data.asSlice() }) catch return ProviderError.OutOfMemory;
            plan.body_json.appendSlice(",\"mask\":") catch return ProviderError.OutOfMemory;
            appendJsonEscaped(*plan.body_json, mask_uri.asSlice())?;
        }
    }

    plan.body_json.appendSlice(",\"size\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, eff_size)?;
    plan.body_json.appendSlice(",\"response_format\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*plan.body_json, cfg.response_format.asSlice())?;
    plan.body_json.appendSlice(",\"watermark\":") catch return ProviderError.OutOfMemory;
    plan.body_json.appendSlice(if (cfg.watermark) "true" else "false") catch return ProviderError.OutOfMemory;
    plan.body_json.appendByte('}') catch return ProviderError.OutOfMemory;
    return plan;
}

/// Extracts `data[0].b64_json` or `data[0].url` and optional `revised_prompt` from a Seedream/Ark response.
pub fn parseSeedreamResponse(
    alloc: std.mem.Allocator,
    response_json: []const u8,
    model_used: []const u8,
): ProviderMediaOutput ! ProviderError {
    if (response_json.len < 2) return ProviderError.InvalidResponse;
    if (err_pos := findJsonKeyValuePos(response_json, 0, "error")) {
        if (err_pos < response_json.len && response_json[err_pos] == '{') {
            return ProviderError.ApiError;
        }
    }

    let out = ProviderMediaOutput.init(alloc, MediaProvider.Seedream);
    errdefer out.deinit();
    out.model_used.appendSlice(if (model_used.len > 0) model_used else DEFAULT_SEEDREAM_MODEL) catch return ProviderError.OutOfMemory;

    const data_pos = findJsonKeyValuePos(response_json, 0, "data") orelse 0;
    * = extractJsonStringInto(*out.text_note, response_json, data_pos, "revised_prompt")?;

    const got_b64 = extractJsonStringInto(*out.image_b64, response_json, data_pos, "b64_json")?;
    const got_url = extractJsonStringInto(*out.image_url, response_json, data_pos, "url")?;

    if (got_b64 && !out.image_b64.isEmpty()) {
        out.mime_type.appendSlice("image/png") catch return ProviderError.OutOfMemory;
        out.completed = true;
        return out;
    }
    if (got_url && !out.image_url.isEmpty()) {
        out.mime_type.appendSlice("image/jpeg") catch return ProviderError.OutOfMemory;
        out.completed = true;
        return out;
    }

    return ProviderError.NoImageInResponse;
}

// ============================================================================
// Provider 3: ComfyUI (Workflow Node Graph Builder + /prompt & /history/{id})
// ============================================================================

pub struct ComfyUiConfig {
    pub alloc: std.mem.Allocator,
    pub base_url: OwnedStr,
    pub checkpoint: OwnedStr,
    pub controlnet_model: OwnedStr,
    pub client_id: OwnedStr,
    pub sampler_name: OwnedStr,
    pub scheduler: OwnedStr,
    pub steps: u32 = 28,
    pub cfg_scale: f64 = 7.0,
    pub denoise: f64 = 1.0,
    pub seed: u64 = 42,
    pub timeout_sec: u32 = 120,
    pub enabled: bool = false,

    pub static fn init(alloc: std.mem.Allocator, base_url: []const u8): ComfyUiConfig ! ProviderError {
        const eff_url = if (base_url.len > 0) trimTrailingSlashes(base_url) else DEFAULT_COMFYUI_BASE_URL;
        let bu = OwnedStr.fromSlice(alloc, eff_url) catch return ProviderError.OutOfMemory;
        errdefer bu.deinit();
        let ck = OwnedStr.fromSlice(alloc, DEFAULT_COMFYUI_CHECKPOINT) catch return ProviderError.OutOfMemory;
        errdefer ck.deinit();
        let cid = OwnedStr.fromSlice(alloc, "cap-ai-media") catch return ProviderError.OutOfMemory;
        errdefer cid.deinit();
        let smp = OwnedStr.fromSlice(alloc, "dpmpp_2m") catch return ProviderError.OutOfMemory;
        errdefer smp.deinit();
        let sch = OwnedStr.fromSlice(alloc, "karras") catch return ProviderError.OutOfMemory;
        return ComfyUiConfig{
            alloc: alloc,
            base_url: bu,
            checkpoint: ck,
            controlnet_model: OwnedStr.init(alloc),
            client_id: cid,
            sampler_name: smp,
            scheduler: sch,
            steps: 28,
            cfg_scale: 7.0,
            denoise: 1.0,
            seed: 42,
            timeout_sec: 120,
            enabled: base_url.len > 0,
        };
    }

    pub fn isConfigured(): bool {
        return _.enabled && !_.base_url.isEmpty() && !_.checkpoint.isEmpty();
    }

    pub fn setCheckpoint(*_, ckpt: []const u8): void ! ProviderError {
        _.checkpoint.clearRetainingCapacity();
        _.checkpoint.appendSlice(ckpt) catch return ProviderError.OutOfMemory;
    }

    pub fn setControlNet(*_, model: []const u8): void ! ProviderError {
        _.controlnet_model.clearRetainingCapacity();
        _.controlnet_model.appendSlice(model) catch return ProviderError.OutOfMemory;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.base_url.~init();
        _.checkpoint.~init();
        _.controlnet_model.~init();
        _.client_id.~init();
        _.sampler_name.~init();
        _.scheduler.~init();
    }
}

/// Builds a ComfyUI `/prompt` JSON workflow graph for text-to-image (with optional ControlNet conditioning).
pub fn buildComfyUiGenerateWorkflow(
    alloc: std.mem.Allocator,
    cfg: ComfyUiConfig,
    prompt: []const u8,
    negative_prompt: []const u8,
    width: u32,
    height: u32,
    seed_override: u64,
    control_image_name: []const u8,
): OwnedStr ! ProviderError {
    if (prompt.len == 0) return ProviderError.InvalidRequest;
    const eff_w: u32 = if (width >= 64) width else 1024;
    const eff_h: u32 = if (height >= 64) height else 1024;
    const eff_seed: u64 = if (seed_override > 0) seed_override else cfg.seed;
    const use_controlnet = !cfg.controlnet_model.isEmpty() && control_image_name.len > 0;

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"client_id\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, cfg.client_id.asSlice())?;
    out.appendSlice(",\"prompt\":{") catch return ProviderError.OutOfMemory;

    // Node 1: CheckpointLoaderSimple
    out.appendSlice("\"1\":{\"class_type\":\"CheckpointLoaderSimple\",\"inputs\":{\"ckpt_name\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, cfg.checkpoint.asSlice())?;
    out.appendSlice("}},") catch return ProviderError.OutOfMemory;

    // Node 2: Positive CLIPTextEncode
    out.appendSlice("\"2\":{\"class_type\":\"CLIPTextEncode\",\"inputs\":{\"text\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, prompt)?;
    out.appendSlice(",\"clip\":[\"1\",1]}},") catch return ProviderError.OutOfMemory;

    // Node 3: Negative CLIPTextEncode
    out.appendSlice("\"3\":{\"class_type\":\"CLIPTextEncode\",\"inputs\":{\"text\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, negative_prompt)?;
    out.appendSlice(",\"clip\":[\"1\",1]}},") catch return ProviderError.OutOfMemory;

    // Node 4: EmptyLatentImage
    out.appendFmt("\"4\":{{\"class_type\":\"EmptyLatentImage\",\"inputs\":{{\"width\":{d},\"height\":{d},\"batch_size\":1}}}},", .{
        eff_w,
        eff_h,
    }) catch return ProviderError.OutOfMemory;

    // Optional Nodes 8, 9, 10: ControlNetLoader + LoadImage + ControlNetApply
    if (use_controlnet) {
        out.appendSlice("\"8\":{\"class_type\":\"ControlNetLoader\",\"inputs\":{\"control_net_name\":") catch return ProviderError.OutOfMemory;
        appendJsonEscaped(*out, cfg.controlnet_model.asSlice())?;
        out.appendSlice("}},\"9\":{\"class_type\":\"LoadImage\",\"inputs\":{\"image\":") catch return ProviderError.OutOfMemory;
        appendJsonEscaped(*out, control_image_name)?;
        out.appendSlice("}},\"10\":{\"class_type\":\"ControlNetApply\",\"inputs\":{\"conditioning\":[\"2\",0],\"control_net\":[\"8\",0],\"image\":[\"9\",0],\"strength\":0.85}},") catch return ProviderError.OutOfMemory;
    }

    // Node 5: KSampler
    const pos_node_ref = if (use_controlnet) "[\"10\",0]" else "[\"2\",0]";
    out.appendFmt("\"5\":{{\"class_type\":\"KSampler\",\"inputs\":{{\"seed\":{d},\"steps\":{d},\"cfg\":{d:.2},\"sampler_name\":", .{
        eff_seed,
        cfg.steps,
        cfg.cfg_scale,
    }) catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, cfg.sampler_name.asSlice())?;
    out.appendSlice(",\"scheduler\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, cfg.scheduler.asSlice())?;
    out.appendFmt(",\"denoise\":{d:.2},\"model\":[\"1\",0],\"positive\":{s},\"negative\":[\"3\",0],\"latent_image\":[\"4\",0]}}}},", .{
        cfg.denoise,
        pos_node_ref,
    }) catch return ProviderError.OutOfMemory;

    // Node 6: VAEDecode
    out.appendSlice("\"6\":{\"class_type\":\"VAEDecode\",\"inputs\":{\"samples\":[\"5\",0],\"vae\":[\"1\",2]}},") catch return ProviderError.OutOfMemory;

    // Node 7: SaveImage
    out.appendSlice("\"7\":{\"class_type\":\"SaveImage\",\"inputs\":{\"filename_prefix\":\"cap_ai_media\",\"images\":[\"6\",0]}}") catch return ProviderError.OutOfMemory;
    out.appendSlice("}}") catch return ProviderError.OutOfMemory;
    return out;
}

/// Builds a ComfyUI `/prompt` JSON workflow graph for masked inpainting (`VAEEncodeForInpaint` -> `KSampler`).
pub fn buildComfyUiInpaintWorkflow(
    alloc: std.mem.Allocator,
    cfg: ComfyUiConfig,
    prompt: []const u8,
    negative_prompt: []const u8,
    image_name: []const u8,
    mask_name: []const u8,
    denoise_override: f64,
    seed_override: u64,
): OwnedStr ! ProviderError {
    if (prompt.len == 0 || image_name.len == 0 || mask_name.len == 0) {
        return ProviderError.InvalidRequest;
    }
    const eff_seed: u64 = if (seed_override > 0) seed_override else cfg.seed;
    const eff_denoise: f64 = if (denoise_override > 0.0 && denoise_override <= 1.0) denoise_override else 0.78;

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"client_id\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, cfg.client_id.asSlice())?;
    out.appendSlice(",\"prompt\":{") catch return ProviderError.OutOfMemory;

    // Node 1: CheckpointLoaderSimple
    out.appendSlice("\"1\":{\"class_type\":\"CheckpointLoaderSimple\",\"inputs\":{\"ckpt_name\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, cfg.checkpoint.asSlice())?;
    out.appendSlice("}},") catch return ProviderError.OutOfMemory;

    // Node 2 & 3: CLIPTextEncode
    out.appendSlice("\"2\":{\"class_type\":\"CLIPTextEncode\",\"inputs\":{\"text\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, prompt)?;
    out.appendSlice(",\"clip\":[\"1\",1]}},\"3\":{\"class_type\":\"CLIPTextEncode\",\"inputs\":{\"text\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, negative_prompt)?;
    out.appendSlice(",\"clip\":[\"1\",1]}},") catch return ProviderError.OutOfMemory;

    // Node 4 & 5: LoadImage (base & mask)
    out.appendSlice("\"4\":{\"class_type\":\"LoadImage\",\"inputs\":{\"image\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, image_name)?;
    out.appendSlice("}},\"5\":{\"class_type\":\"LoadImageMask\",\"inputs\":{\"image\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, mask_name)?;
    out.appendSlice(",\"channel\":\"alpha\"}},") catch return ProviderError.OutOfMemory;

    // Node 6: VAEEncodeForInpaint
    out.appendSlice("\"6\":{\"class_type\":\"VAEEncodeForInpaint\",\"inputs\":{\"pixels\":[\"4\",0],\"vae\":[\"1\",2],\"mask\":[\"5\",0],\"grow_mask_by\":6}},") catch return ProviderError.OutOfMemory;

    // Node 7: KSampler
    out.appendFmt("\"7\":{{\"class_type\":\"KSampler\",\"inputs\":{{\"seed\":{d},\"steps\":{d},\"cfg\":{d:.2},\"sampler_name\":", .{
        eff_seed,
        cfg.steps,
        cfg.cfg_scale,
    }) catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, cfg.sampler_name.asSlice())?;
    out.appendSlice(",\"scheduler\":") catch return ProviderError.OutOfMemory;
    appendJsonEscaped(*out, cfg.scheduler.asSlice())?;
    out.appendFmt(",\"denoise\":{d:.2},\"model\":[\"1\",0],\"positive\":[\"2\",0],\"negative\":[\"3\",0],\"latent_image\":[\"6\",0]}}}},", .{
        eff_denoise,
    }) catch return ProviderError.OutOfMemory;

    // Node 8: VAEDecode & Node 9: SaveImage
    out.appendSlice("\"8\":{\"class_type\":\"VAEDecode\",\"inputs\":{\"samples\":[\"7\",0],\"vae\":[\"1\",2]}},") catch return ProviderError.OutOfMemory;
    out.appendSlice("\"9\":{\"class_type\":\"SaveImage\",\"inputs\":{\"filename_prefix\":\"cap_inpaint\",\"images\":[\"8\",0]}}") catch return ProviderError.OutOfMemory;
    out.appendSlice("}}") catch return ProviderError.OutOfMemory;
    return out;
}

/// Wraps a ComfyUI workflow JSON payload into a `POST <base_url>/prompt` HTTP plan.
pub fn buildComfyUiPromptPlan(
    alloc: std.mem.Allocator,
    cfg: ComfyUiConfig,
    workflow_json: []const u8,
): ProviderHttpPlan ! ProviderError {
    if (cfg.base_url.isEmpty() || workflow_json.len < 2) return ProviderError.InvalidRequest;
    let plan = ProviderHttpPlan.init(alloc, MediaProvider.ComfyUI)?;
    errdefer plan.deinit();
    plan.url.appendFmt("{s}/prompt", .{ trimTrailingSlashes(cfg.base_url.asSlice()) }) catch return ProviderError.OutOfMemory;
    plan.body_json.appendSlice(workflow_json) catch return ProviderError.OutOfMemory;
    plan.model_name.appendSlice(cfg.checkpoint.asSlice()) catch return ProviderError.OutOfMemory;
    return plan;
}

/// Builds `GET <base_url>/history/<prompt_id>` polling URL.
pub fn buildComfyUiHistoryUrl(alloc: std.mem.Allocator, cfg: ComfyUiConfig, prompt_id: []const u8): OwnedStr ! ProviderError {
    if (prompt_id.len == 0) return ProviderError.InvalidRequest;
    let out = OwnedStr.init(alloc);
    out.appendFmt("{s}/history/{s}", .{ trimTrailingSlashes(cfg.base_url.asSlice()), prompt_id }) catch return ProviderError.OutOfMemory;
    return out;
}

/// Builds `GET <base_url>/view?filename=...&subfolder=...&type=...` artifact download URL.
pub fn buildComfyUiViewUrl(
    alloc: std.mem.Allocator,
    cfg: ComfyUiConfig,
    filename: []const u8,
    subfolder: []const u8,
    folder_type: []const u8,
): OwnedStr ! ProviderError {
    if (filename.len == 0) return ProviderError.InvalidRequest;
    const eff_type = if (folder_type.len > 0) folder_type else "output";
    let out = OwnedStr.init(alloc);
    out.appendFmt("{s}/view?filename={s}&subfolder={s}&type={s}", .{
        trimTrailingSlashes(cfg.base_url.asSlice()),
        filename,
        subfolder,
        eff_type,
    }) catch return ProviderError.OutOfMemory;
    return out;
}

/// Parses ComfyUI `POST /prompt` response (`{"prompt_id": "...", "number": 1, "node_errors": {}}`).
pub fn parseComfyUiPromptResponse(alloc: std.mem.Allocator, response_json: []const u8): ProviderMediaOutput ! ProviderError {
    if (response_json.len < 2) return ProviderError.InvalidResponse;
    if (err_pos := findJsonKeyValuePos(response_json, 0, "error")) {
        if (err_pos < response_json.len && (response_json[err_pos] == '{' || response_json[err_pos] == '"')) {
            return ProviderError.ApiError;
        }
    }
    let out = ProviderMediaOutput.init(alloc, MediaProvider.ComfyUI);
    errdefer out.deinit();
    const got_pid = extractJsonStringInto(*out.prompt_id, response_json, 0, "prompt_id")?;
    if (!got_pid || out.prompt_id.isEmpty()) return ProviderError.InvalidResponse;
    out.completed = false;
    return out;
}

/// Parses ComfyUI `GET /history/<prompt_id>` response to extract generated output image filename & URL.
pub fn parseComfyUiHistoryResponse(
    alloc: std.mem.Allocator,
    cfg: ComfyUiConfig,
    response_json: []const u8,
    prompt_id: []const u8,
): ProviderMediaOutput ! ProviderError {
    if (response_json.len < 2) return ProviderError.InvalidResponse;
    let out = ProviderMediaOutput.init(alloc, MediaProvider.ComfyUI);
    errdefer out.deinit();
    out.prompt_id.appendSlice(prompt_id) catch return ProviderError.OutOfMemory;
    out.model_used.appendSlice(cfg.checkpoint.asSlice()) catch return ProviderError.OutOfMemory;

    const search_from = findJsonKeyValuePos(response_json, 0, "outputs") orelse 0;
    const got_file = extractJsonStringInto(*out.image_filename, response_json, search_from, "filename")?;
    if (!got_file || out.image_filename.isEmpty()) {
        return ProviderError.NoImageInResponse;
    }
    * = extractJsonStringInto(*out.image_subfolder, response_json, search_from, "subfolder")?;
    if (!(extractJsonStringInto(*out.image_folder_type, response_json, search_from, "type")?)) {
        out.image_folder_type.appendSlice("output") catch return ProviderError.OutOfMemory;
    }

    let view_url = buildComfyUiViewUrl(
        alloc,
        cfg,
        out.image_filename.asSlice(),
        out.image_subfolder.asSlice(),
        out.image_folder_type.asSlice(),
    )?;
    defer view_url.deinit();
    out.image_url.appendSlice(view_url.asSlice()) catch return ProviderError.OutOfMemory;

    const fmt = if (std.mem.endsWith(u8, out.image_filename.asSlice(), ".jpg") || std.mem.endsWith(u8, out.image_filename.asSlice(), ".jpeg"))
        ImageFormat.Jpeg
    else if (std.mem.endsWith(u8, out.image_filename.asSlice(), ".webp"))
        ImageFormat.WebP
    else
        ImageFormat.Png;
    out.mime_type.appendSlice(fmt.mimeType()) catch return ProviderError.OutOfMemory;
    out.completed = true;
    return out;
}
