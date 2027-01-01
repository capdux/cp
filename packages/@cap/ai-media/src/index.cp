// packages/@cap/ai-media/src/index.cp
// Unified `AiMediaClient` facade dispatching `GenerateRequest` / `InpaintRequest` across
// Gemini, Seedream, and ComfyUI with ordered fallback chain, retry policy, dry-run planning,
// and optional live HTTP execution via `cap:http` + `std.http.Client`.
// 100% Pure Safe CP Strict-RAII (0 zig{}, 0 var, 0 anyopaque, 0 raw allocs, 0 unmanaged containers).

const std = @import("std");
const builtin = @import("builtin");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import { Method, HTTPClient } from "cap:http";

export * from "./inpaint.cp";
export * from "./providers.cp";

import {
    ProviderError,
    MediaProvider,
    InlineImageRef,
    ProviderHttpPlan,
    ProviderMediaOutput,
    GeminiConfig,
    SeedreamConfig,
    ComfyUiConfig,
    buildGeminiGeneratePlan,
    buildGeminiInpaintPlan,
    parseGeminiResponse,
    buildSeedreamGeneratePlan,
    buildSeedreamEditPlan,
    parseSeedreamResponse,
    buildComfyUiGenerateWorkflow,
    buildComfyUiInpaintWorkflow,
    buildComfyUiPromptPlan,
    parseComfyUiPromptResponse,
} from "./providers.cp";

pub const DEFAULT_HTTP_RESPONSE_CAPACITY: usize = 2 * 1024 * 1024;

/// Exponential backoff retry policy for transient provider HTTP errors (429 / 5xx).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RetryPolicy {
    pub max_attempts: u8 = 2,
    pub initial_backoff_ms: u32 = 250,
    pub max_backoff_ms: u32 = 4000,
    pub retry_on_http_429: bool = true,
    pub retry_on_http_5xx: bool = true,

    pub fn shouldRetryStatus(status: u16, attempt: u8): bool {
        if (attempt >= _.max_attempts) return false;
        if (status == 429 && _.retry_on_http_429) return true;
        if (status >= 500 && status <= 599 && _.retry_on_http_5xx) return true;
        return false;
    }

    pub fn backoffMsForAttempt(attempt: u8): u32 {
        let delay = _.initial_backoff_ms;
        let i: u8 = 1;
        while (i < attempt) : (i += 1) {
            delay = if (delay * 2 > _.max_backoff_ms) _.max_backoff_ms else (delay * 2);
        }
        return delay;
    }
}

/// Unified image generation request routed across Gemini, Seedream, or ComfyUI.
pub struct GenerateRequest {
    pub alloc: std.mem.Allocator,
    pub prompt: OwnedStr,
    pub negative_prompt: OwnedStr,
    pub aspect_ratio: OwnedStr,
    pub size: OwnedStr,
    pub width: u32 = 1024,
    pub height: u32 = 1024,
    pub seed: u64 = 0,
    pub refs: ManagedVec<InlineImageRef>,
    pub control_image_name: OwnedStr,
    pub preferred_provider: MediaProvider? = null,

    pub static fn init(alloc: std.mem.Allocator, prompt: []const u8): GenerateRequest ! ProviderError {
        if (prompt.len == 0) return ProviderError.InvalidRequest;
        let p = OwnedStr.fromSlice(alloc, prompt) catch return ProviderError.OutOfMemory;
        errdefer p.deinit();
        let ar = OwnedStr.fromSlice(alloc, "1:1") catch return ProviderError.OutOfMemory;
        errdefer ar.deinit();
        let sz = OwnedStr.fromSlice(alloc, "1024x1024") catch return ProviderError.OutOfMemory;
        return GenerateRequest{
            alloc: alloc,
            prompt: p,
            negative_prompt: OwnedStr.init(alloc),
            aspect_ratio: ar,
            size: sz,
            width: 1024,
            height: 1024,
            seed: 0,
            refs: ManagedVec<InlineImageRef>.init(alloc),
            control_image_name: OwnedStr.init(alloc),
            preferred_provider: null,
        };
    }

    pub fn addInlineRef(*_, mime: []const u8, b64_or_uri: []const u8): void ! ProviderError {
        let img = InlineImageRef.init(_.alloc, mime, b64_or_uri)?;
        _.refs.push(img) catch {
            img.deinit();
            return ProviderError.OutOfMemory;
        };
    }

    pub fn setNegativePrompt(*_, neg: []const u8): void ! ProviderError {
        _.negative_prompt.clearRetainingCapacity();
        _.negative_prompt.appendSlice(neg) catch return ProviderError.OutOfMemory;
    }

    pub fn setAspectRatio(*_, ratio: []const u8): void ! ProviderError {
        _.aspect_ratio.clearRetainingCapacity();
        _.aspect_ratio.appendSlice(ratio) catch return ProviderError.OutOfMemory;
    }

    pub fn setDimensions(*_, width: u32, height: u32): void ! ProviderError {
        _.width = width;
        _.height = height;
        _.size.clearRetainingCapacity();
        _.size.appendFmt("{d}x{d}", .{ width, height }) catch return ProviderError.OutOfMemory;
    }

    pub fn setControlImageName(*_, name: []const u8): void ! ProviderError {
        _.control_image_name.clearRetainingCapacity();
        _.control_image_name.appendSlice(name) catch return ProviderError.OutOfMemory;
    }

    pub fn setPreferredProvider(*_, provider: MediaProvider) {
        _.preferred_provider = provider;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.refs.length()) : (i += 1) {
            if (r := _.refs.atMut(i)) r.deinit();
        }
        _.refs.~init();
        _.prompt.~init();
        _.negative_prompt.~init();
        _.aspect_ratio.~init();
        _.size.~init();
        _.control_image_name.~init();
    }
}

/// Unified masked inpainting request routed across Gemini, Seedream, or ComfyUI.
pub struct InpaintRequest {
    pub alloc: std.mem.Allocator,
    pub prompt: OwnedStr,
    pub negative_prompt: OwnedStr,
    pub base_image: InlineImageRef,
    pub mask_image: InlineImageRef,
    pub ref_product: InlineImageRef,
    pub aspect_ratio: OwnedStr,
    pub size: OwnedStr,
    pub image_name: OwnedStr,
    pub mask_name: OwnedStr,
    pub denoise: f64 = 0.78,
    pub seed: u64 = 0,
    pub preferred_provider: MediaProvider? = null,

    pub static fn init(
        alloc: std.mem.Allocator,
        prompt: []const u8,
        base_mime: []const u8,
        base_b64: []const u8,
        mask_mime: []const u8,
        mask_b64: []const u8,
    ): InpaintRequest ! ProviderError {
        if (prompt.len == 0) return ProviderError.InvalidRequest;
        let p = OwnedStr.fromSlice(alloc, prompt) catch return ProviderError.OutOfMemory;
        errdefer p.deinit();
        let bi = InlineImageRef.init(alloc, base_mime, base_b64)?;
        errdefer bi.deinit();
        let mi = InlineImageRef.init(alloc, mask_mime, mask_b64)?;
        errdefer mi.deinit();
        let rp = InlineImageRef.init(alloc, "", "")?;
        errdefer rp.deinit();
        let ar = OwnedStr.fromSlice(alloc, "1:1") catch return ProviderError.OutOfMemory;
        errdefer ar.deinit();
        let sz = OwnedStr.fromSlice(alloc, "1024x1024") catch return ProviderError.OutOfMemory;
        errdefer sz.deinit();
        let iname = OwnedStr.fromSlice(alloc, "input.png") catch return ProviderError.OutOfMemory;
        errdefer iname.deinit();
        let mname = OwnedStr.fromSlice(alloc, "mask.png") catch return ProviderError.OutOfMemory;
        return InpaintRequest{
            alloc: alloc,
            prompt: p,
            negative_prompt: OwnedStr.init(alloc),
            base_image: bi,
            mask_image: mi,
            ref_product: rp,
            aspect_ratio: ar,
            size: sz,
            image_name: iname,
            mask_name: mname,
            denoise: 0.78,
            seed: 0,
            preferred_provider: null,
        };
    }

    pub fn setRefProduct(*_, mime: []const u8, b64_or_uri: []const u8): void ! ProviderError {
        let updated = InlineImageRef.init(_.alloc, mime, b64_or_uri)?;
        _.ref_product.deinit();
        _.ref_product = updated;
    }

    pub fn setComfyAssetNames(*_, image_name: []const u8, mask_name: []const u8): void ! ProviderError {
        _.image_name.clearRetainingCapacity();
        _.image_name.appendSlice(image_name) catch return ProviderError.OutOfMemory;
        _.mask_name.clearRetainingCapacity();
        _.mask_name.appendSlice(mask_name) catch return ProviderError.OutOfMemory;
    }

    pub fn setPreferredProvider(*_, provider: MediaProvider) {
        _.preferred_provider = provider;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.prompt.~init();
        _.negative_prompt.~init();
        _.base_image.~init();
        _.mask_image.~init();
        _.ref_product.~init();
        _.aspect_ratio.~init();
        _.size.~init();
        _.image_name.~init();
        _.mask_name.~init();
    }
}

/// Raw HTTP status & response body captured by `executeHttpPost`.
pub struct LiveHttpResponse {
    pub status: u16 = 0,
    pub body: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): LiveHttpResponse {
        return LiveHttpResponse{
            status: 0,
            body: OwnedBytes.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.body.~init();
    }
}

/// Full outcome of a dry-run or live multi-provider dispatch.
pub struct ExecutionResult {
    pub ok: bool = false,
    pub dry_run: bool = true,
    pub provider_used: MediaProvider = MediaProvider.Gemini,
    pub attempts: u8 = 0,
    pub http_status: u16 = 0,
    pub plan: ProviderHttpPlan,
    pub output: ProviderMediaOutput,
    pub error_detail: OwnedStr,
    pub attempted_providers: ManagedVec<MediaProvider>,

    pub static fn init(alloc: std.mem.Allocator, provider: MediaProvider): ExecutionResult ! ProviderError {
        let plan = ProviderHttpPlan.init(alloc, provider)?;
        return ExecutionResult{
            ok: false,
            dry_run: true,
            provider_used: provider,
            attempts: 0,
            http_status: 0,
            plan: plan,
            output: ProviderMediaOutput.init(alloc, provider),
            error_detail: OwnedStr.init(alloc),
            attempted_providers: ManagedVec<MediaProvider>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.plan.~init();
        _.output.~init();
        _.error_detail.~init();
        _.attempted_providers.~init();
    }
}

fn sleepBackoffMs(ms: u32) {
    if (ms == 0) return;
    const sec_part: isize = (ms / 1000) as isize;
    const nsec_part: isize = ((ms % 1000) as isize) * 1_000_000;
    if (builtin.os.tag == .linux) {
        let req: std.os.linux.timespec = undefined;
        req.sec = sec_part;
        req.nsec = nsec_part;
        let rem: std.os.linux.timespec = undefined;
        * = std.os.linux.nanosleep(&req, &rem);
        return;
    }
    let creq: std.c.timespec = undefined;
    creq.sec = sec_part;
    creq.nsec = nsec_part;
    let crem: std.c.timespec = undefined;
    * = std.c.nanosleep(&creq, &crem);
}

/// Unified multi-provider AI media facade with fallback chain, retry policy, dry-run planner,
/// `cap:http` HTTP/1.1 wire request formatter, and optional live HTTPS POST execution.
pub struct AiMediaClient {
    pub alloc: std.mem.Allocator,
    pub gemini: GeminiConfig,
    pub seedream: SeedreamConfig,
    pub comfyui: ComfyUiConfig,
    pub fallback_chain: ManagedVec<MediaProvider>,
    pub retry: RetryPolicy,

    pub static fn init(alloc: std.mem.Allocator): AiMediaClient ! ProviderError {
        let g = GeminiConfig.init(alloc, "")?;
        errdefer g.deinit();
        let s = SeedreamConfig.init(alloc, "")?;
        errdefer s.deinit();
        let c = ComfyUiConfig.init(alloc, "")?;
        errdefer c.deinit();
        let chain = ManagedVec<MediaProvider>.init(alloc);
        errdefer chain.deinit();
        chain.push(MediaProvider.Gemini) catch return ProviderError.OutOfMemory;
        chain.push(MediaProvider.Seedream) catch return ProviderError.OutOfMemory;
        chain.push(MediaProvider.ComfyUI) catch return ProviderError.OutOfMemory;
        return AiMediaClient{
            alloc: alloc,
            gemini: g,
            seedream: s,
            comfyui: c,
            fallback_chain: chain,
            retry: RetryPolicy{},
        };
    }

    pub fn configureGemini(*_, api_key: []const u8, model: []const u8, fallback_model: []const u8): void ! ProviderError {
        _.gemini.api_key.clearRetainingCapacity();
        _.gemini.api_key.appendSlice(api_key) catch return ProviderError.OutOfMemory;
        if (model.len > 0) _.gemini.setModel(model)?;
        if (fallback_model.len > 0) _.gemini.setFallbackModel(fallback_model)?;
    }

    pub fn configureSeedream(*_, api_key: []const u8, model: []const u8, base_url: []const u8): void ! ProviderError {
        _.seedream.api_key.clearRetainingCapacity();
        _.seedream.api_key.appendSlice(api_key) catch return ProviderError.OutOfMemory;
        if (model.len > 0) _.seedream.setModel(model)?;
        if (base_url.len > 0) _.seedream.setBaseUrl(base_url)?;
    }

    pub fn configureComfyUi(*_, base_url: []const u8, checkpoint: []const u8, controlnet: []const u8): void ! ProviderError {
        _.comfyui.base_url.clearRetainingCapacity();
        _.comfyui.base_url.appendSlice(base_url) catch return ProviderError.OutOfMemory;
        _.comfyui.enabled = base_url.len > 0;
        if (checkpoint.len > 0) _.comfyui.setCheckpoint(checkpoint)?;
        if (controlnet.len > 0) _.comfyui.setControlNet(controlnet)?;
    }

    pub fn setFallbackChain(*_, providers: []const MediaProvider): void ! ProviderError {
        _.fallback_chain.clearRetainingCapacity();
        _.fallback_chain.appendSlice(providers) catch return ProviderError.OutOfMemory;
    }

    pub fn setRetryPolicy(*_, policy: RetryPolicy) {
        _.retry = policy;
    }

    pub fn isProviderConfigured(provider: MediaProvider): bool {
        return switch (provider) {
            .Gemini => _.gemini.isConfigured(),
            .Seedream => _.seedream.isConfigured(),
            .ComfyUI => _.comfyui.isConfigured(),
        };
    }

    /// Resolves ordered provider dispatch sequence: preferred provider first, followed by fallback chain (deduplicated).
    pub fn resolveProviderOrder(
        alloc: std.mem.Allocator,
        preferred: MediaProvider?,
    ): ManagedVec<MediaProvider> ! ProviderError {
        let order = ManagedVec<MediaProvider>.init(alloc);
        errdefer order.deinit();

        if (pref := preferred) {
            order.push(pref) catch return ProviderError.OutOfMemory;
        }
        const chain = _.fallback_chain.asSlice();
        let i: usize = 0;
        while (i < chain.len) : (i += 1) {
            const p = chain[i];
            let dup = false;
            const cur = order.asSlice();
            let j: usize = 0;
            while (j < cur.len) : (j += 1) {
                if (cur[j] == p) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                order.push(p) catch return ProviderError.OutOfMemory;
            }
        }
        return order;
    }

    /// Formats an HTTP/1.1 wire request using `cap:http` `HTTPClient` for inspection or custom transport.
    pub static fn formatWireRequest(alloc: std.mem.Allocator, plan: ProviderHttpPlan): OwnedStr ! ProviderError {
        let client = HTTPClient.init(Method.POST, plan.url.asSlice());
        client.body = plan.body_json.asSlice();
        client.keep_alive = false;

        const cap_needed = plan.url.length() + plan.body_json.length() + 512;
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();
        out.reserve(cap_needed) catch return ProviderError.OutOfMemory;
        let k: usize = 0;
        while (k < cap_needed) : (k += 1) {
            out.appendByte(0) catch return ProviderError.OutOfMemory;
        }
        const formatted = client.formatRequest(out.asMutSlice()) catch return ProviderError.InvalidRequest;
        out.truncate(formatted.len);
        return out;
    }

    /// Executes a live HTTP/HTTPS POST for `plan` using Zig 0.17 `std.http.Client` into Strict-RAII `OwnedBytes`.
    pub static fn executeHttpPost(alloc: std.mem.Allocator, plan: ProviderHttpPlan): LiveHttpResponse ! ProviderError {
        let resp = LiveHttpResponse.init(alloc);
        errdefer resp.deinit();

        let threaded = std.Io.Threaded.init(alloc, .{});
        defer threaded.deinit();
        const io = threaded.io();

        let client: std.http.Client = .{ .allocator = alloc, .io = io };
        defer client.deinit();

        let rx_buf = OwnedBytes.init(alloc);
        defer rx_buf.deinit();
        rx_buf.reserve(DEFAULT_HTTP_RESPONSE_CAPACITY) catch return ProviderError.OutOfMemory;
        let z: usize = 0;
        while (z < DEFAULT_HTTP_RESPONSE_CAPACITY) : (z += 1) {
            rx_buf.appendByte(0) catch return ProviderError.OutOfMemory;
        }

        let writer = std.Io.Writer.fixed(rx_buf.asMutSlice());

        let hdrs: [2]std.http.Header = undefined;
        hdrs[0] = .{ .name = "Content-Type", .value = plan.content_type.asSlice() };
        let hdr_count: usize = 1;
        if (!plan.auth_header.isEmpty()) {
            hdrs[1] = .{ .name = "Authorization", .value = plan.auth_header.asSlice() };
            hdr_count = 2;
        }

        const fetch_res = client.fetch(.{
            .location = .{ .url = plan.url.asSlice() },
            .method = .POST,
            .payload = plan.body_json.asSlice(),
            .extra_headers = hdrs[0..hdr_count],
            .response_writer = &writer,
        }) catch return ProviderError.HttpFailed;

        resp.status = @intFromEnum(fetch_res.status);
        const written = writer.buffered();
        if (written.len > 0) {
            resp.body.appendSlice(written) catch return ProviderError.OutOfMemory;
        }
        return resp;
    }

    fn buildPlanForGenerate(
        alloc: std.mem.Allocator,
        provider: MediaProvider,
        req: GenerateRequest,
    ): ProviderHttpPlan ! ProviderError {
        return switch (provider) {
            .Gemini => buildGeminiGeneratePlan(
                alloc,
                _.gemini,
                req.prompt.asSlice(),
                req.aspect_ratio.asSlice(),
                req.refs.asSlice(),
                "",
            ),
            .Seedream => buildSeedreamGeneratePlan(
                alloc,
                _.seedream,
                req.prompt.asSlice(),
                req.size.asSlice(),
                req.negative_prompt.asSlice(),
                req.seed,
            ),
            .ComfyUI => blk: {
                let wf = buildComfyUiGenerateWorkflow(
                    alloc,
                    _.comfyui,
                    req.prompt.asSlice(),
                    req.negative_prompt.asSlice(),
                    req.width,
                    req.height,
                    req.seed,
                    req.control_image_name.asSlice(),
                )?;
                defer wf.deinit();
                break :blk buildComfyUiPromptPlan(alloc, _.comfyui, wf.asSlice());
            },
        };
    }

    fn buildPlanForInpaint(
        alloc: std.mem.Allocator,
        provider: MediaProvider,
        req: InpaintRequest,
    ): ProviderHttpPlan ! ProviderError {
        return switch (provider) {
            .Gemini => if (!req.ref_product.isEmpty())
                buildGeminiInpaintPlan(
                    alloc,
                    _.gemini,
                    req.prompt.asSlice(),
                    req.base_image,
                    req.mask_image,
                    req.ref_product,
                    req.aspect_ratio.asSlice(),
                )
            else
                buildGeminiInpaintPlan(
                    alloc,
                    _.gemini,
                    req.prompt.asSlice(),
                    req.base_image,
                    req.mask_image,
                    null,
                    req.aspect_ratio.asSlice(),
                ),
            .Seedream => buildSeedreamEditPlan(
                alloc,
                _.seedream,
                req.prompt.asSlice(),
                req.base_image,
                req.mask_image,
                req.size.asSlice(),
            ),
            .ComfyUI => blk: {
                let wf = buildComfyUiInpaintWorkflow(
                    alloc,
                    _.comfyui,
                    req.prompt.asSlice(),
                    req.negative_prompt.asSlice(),
                    req.image_name.asSlice(),
                    req.mask_name.asSlice(),
                    req.denoise,
                    req.seed,
                )?;
                defer wf.deinit();
                break :blk buildComfyUiPromptPlan(alloc, _.comfyui, wf.asSlice());
            },
        };
    }

    static fn parseLiveBody(
        alloc: std.mem.Allocator,
        provider: MediaProvider,
        body: []const u8,
        model_name: []const u8,
    ): ProviderMediaOutput ! ProviderError {
        return switch (provider) {
            .Gemini => parseGeminiResponse(alloc, body, model_name),
            .Seedream => parseSeedreamResponse(alloc, body, model_name),
            .ComfyUI => parseComfyUiPromptResponse(alloc, body),
        };
    }

    fn executePlanWithRetry(
        alloc: std.mem.Allocator,
        p: MediaProvider,
        plan: ProviderHttpPlan,
        res: *ExecutionResult,
    ): bool ! ProviderError {
        let attempt: u8 = 1;
        const max_att: u8 = if (_.retry.max_attempts == 0) 1 else _.retry.max_attempts;
        while (attempt <= max_att) : (attempt += 1) {
            res.attempts += 1;
            let http_resp = AiMediaClient.executeHttpPost(alloc, plan) catch {
                res.error_detail.clearRetainingCapacity();
                res.error_detail.appendFmt("http_transport_error:{s}", .{ p.asStr() }) catch return ProviderError.OutOfMemory;
                if (attempt < max_att) sleepBackoffMs(_.retry.backoffMsForAttempt(attempt));
                continue;
            };
            defer http_resp.deinit();
            res.http_status = http_resp.status;

            if (http_resp.status >= 200 && http_resp.status < 300) {
                let parsed = AiMediaClient.parseLiveBody(alloc, p, http_resp.body.asSlice(), plan.model_name.asSlice()) catch {
                    res.error_detail.clearRetainingCapacity();
                    res.error_detail.appendFmt("response_parse_failed:{s}", .{ p.asStr() }) catch return ProviderError.OutOfMemory;
                    return false;
                };
                res.ok = true;
                res.provider_used = p;
                res.output.deinit();
                res.output = parsed;
                res.error_detail.clearRetainingCapacity();
                return true;
            }

            res.error_detail.clearRetainingCapacity();
            res.error_detail.appendFmt("http_status_{d}:{s}", .{ http_resp.status, p.asStr() }) catch return ProviderError.OutOfMemory;
            if (_.retry.shouldRetryStatus(http_resp.status, attempt)) {
                sleepBackoffMs(_.retry.backoffMsForAttempt(attempt));
            } else {
                return false;
            }
        }
        return false;
    }

    /// Dry-run payload builder for `GenerateRequest` (selects first configured provider in fallback chain).
    pub fn buildGenerateDryRun(alloc: std.mem.Allocator, req: GenerateRequest): ExecutionResult ! ProviderError {
        return _.executeGenerateWithFallback(alloc, req, false);
    }

    /// Dry-run payload builder for `InpaintRequest` (selects first configured provider in fallback chain).
    pub fn buildInpaintDryRun(alloc: std.mem.Allocator, req: InpaintRequest): ExecutionResult ! ProviderError {
        return _.executeInpaintWithFallback(alloc, req, false);
    }

    /// Dispatches `GenerateRequest` through the ordered provider fallback chain (dry-run or live HTTP).
    pub fn executeGenerateWithFallback(
        alloc: std.mem.Allocator,
        req: GenerateRequest,
        live_http: bool,
    ): ExecutionResult ! ProviderError {
        let order = _.resolveProviderOrder(alloc, req.preferred_provider)?;
        defer order.deinit();
        const first_p = if (order.length() > 0) order.asSlice()[0] else MediaProvider.Gemini;

        let res = ExecutionResult.init(alloc, first_p)?;
        errdefer res.deinit();
        res.dry_run = !live_http;

        const providers = order.asSlice();
        let i: usize = 0;
        while (i < providers.len) : (i += 1) {
            const p = providers[i];
            res.attempted_providers.push(p) catch return ProviderError.OutOfMemory;
            if (!_.isProviderConfigured(p)) {
                res.error_detail.clearRetainingCapacity();
                res.error_detail.appendFmt("provider_unconfigured:{s}", .{ p.asStr() }) catch return ProviderError.OutOfMemory;
                continue;
            }

            let plan = _.buildPlanForGenerate(alloc, p, req) catch {
                res.error_detail.clearRetainingCapacity();
                res.error_detail.appendFmt("plan_build_failed:{s}", .{ p.asStr() }) catch return ProviderError.OutOfMemory;
                continue;
            };

            if (!live_http) {
                res.ok = true;
                res.provider_used = p;
                res.attempts = 1;
                res.plan.deinit();
                res.plan = plan;
                res.error_detail.clearRetainingCapacity();
                return res;
            }

            if (_.executePlanWithRetry(alloc, p, plan, *res)?) {
                res.plan.deinit();
                res.plan = plan;
                return res;
            }
            plan.deinit();
        }
        return res;
    }

    /// Dispatches `InpaintRequest` through the ordered provider fallback chain (dry-run or live HTTP).
    pub fn executeInpaintWithFallback(
        alloc: std.mem.Allocator,
        req: InpaintRequest,
        live_http: bool,
    ): ExecutionResult ! ProviderError {
        let order = _.resolveProviderOrder(alloc, req.preferred_provider)?;
        defer order.deinit();
        const first_p = if (order.length() > 0) order.asSlice()[0] else MediaProvider.Gemini;

        let res = ExecutionResult.init(alloc, first_p)?;
        errdefer res.deinit();
        res.dry_run = !live_http;

        const providers = order.asSlice();
        let i: usize = 0;
        while (i < providers.len) : (i += 1) {
            const p = providers[i];
            res.attempted_providers.push(p) catch return ProviderError.OutOfMemory;
            if (!_.isProviderConfigured(p)) {
                res.error_detail.clearRetainingCapacity();
                res.error_detail.appendFmt("provider_unconfigured:{s}", .{ p.asStr() }) catch return ProviderError.OutOfMemory;
                continue;
            }

            let plan = _.buildPlanForInpaint(alloc, p, req) catch {
                res.error_detail.clearRetainingCapacity();
                res.error_detail.appendFmt("plan_build_failed:{s}", .{ p.asStr() }) catch return ProviderError.OutOfMemory;
                continue;
            };

            if (!live_http) {
                res.ok = true;
                res.provider_used = p;
                res.attempts = 1;
                res.plan.deinit();
                res.plan = plan;
                res.error_detail.clearRetainingCapacity();
                return res;
            }

            if (_.executePlanWithRetry(alloc, p, plan, *res)?) {
                res.plan.deinit();
                res.plan = plan;
                return res;
            }
            plan.deinit();
        }
        return res;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.gemini.~init();
        _.seedream.~init();
        _.comfyui.~init();
        _.fallback_chain.~init();
    }
}
