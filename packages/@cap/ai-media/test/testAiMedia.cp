// packages/@cap/ai-media/test/testAiMedia.cp
// Comprehensive executable test for `@cap/ai-media` covering Gemini, Seedream, ComfyUI,
// PNG/JPEG/WebP header sniffing, Base64/Data URI, AlphaMask ROI/feathering, RgbaImage composite,
// prompt builders, fallback routing, JSON escaping, and DebugAllocator 0-byte leaks.

const std = @import("std");
import { OwnedStr, ManagedVec } from "cap:col";
import {
    ImageFormat,
    RoiBox,
    AlphaMask,
    RgbaImage,
    DesignStyle,
    StagingPromptOptions,
    InpaintPromptOptions,
    detectImageFormat,
    parseImageInfo,
    encodeBase64,
    decodeBase64,
    stripDataUri,
    buildDataUri,
    buildStagingPrompt,
    buildInpaintPrompt,
    MediaProvider,
    ProviderError,
    InlineImageRef,
    GeminiConfig,
    SeedreamConfig,
    ComfyUiConfig,
    appendJsonEscaped,
    buildGeminiGeneratePlan,
    buildGeminiInpaintPlan,
    parseGeminiResponse,
    buildSeedreamGeneratePlan,
    buildSeedreamEditPlan,
    parseSeedreamResponse,
    buildComfyUiGenerateWorkflow,
    buildComfyUiInpaintWorkflow,
    buildComfyUiPromptPlan,
    buildComfyUiHistoryUrl,
    parseComfyUiPromptResponse,
    parseComfyUiHistoryResponse,
    RetryPolicy,
    GenerateRequest,
    InpaintRequest,
    AiMediaClient,
} from "../src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{ msg });
        std.process.exit(1);
    }
}

fn testImageSniffingAndBase64(alloc: std.mem.Allocator)! {
    // 1. Minimal valid PNG IHDR (2048x1024 RGBA)
    const png_hdr: [26]u8 = [
        0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A,
        0x00, 0x00, 0x00, 0x0D, 'I', 'H', 'D', 'R',
        0x00, 0x00, 0x08, 0x00, // width = 2048
        0x00, 0x00, 0x04, 0x00, // height = 1024
        0x08, 0x06,             // 8-bit RGBA
    ];
    assertTrue(detectImageFormat(&png_hdr) == ImageFormat.Png, "PNG magic detection");
    const png_info = parseImageInfo(&png_hdr)?;
    assertTrue(png_info.width == 2048 && png_info.height == 1024 && png_info.channels == 4, "PNG IHDR dimensions");

    // 2. Minimal valid JPEG with SOF0 (640x480 RGB)
    const jpg_hdr: [19]u8 = [
        0xFF, 0xD8,             // SOI
        0xFF, 0xE0, 0x00, 0x04, 0x00, 0x00, // tiny APP0
        0xFF, 0xC0, 0x00, 0x09, // SOF0 len=9
        0x08,                   // precision
        0x01, 0xE0,             // height = 480
        0x02, 0x80,             // width = 640
        0x03,                   // components = 3
        0xFF,                   // trailing byte
    ];
    assertTrue(detectImageFormat(&jpg_hdr) == ImageFormat.Jpeg, "JPEG magic detection");
    const jpg_info = parseImageInfo(&jpg_hdr)?;
    assertTrue(jpg_info.width == 640 && jpg_info.height == 480 && jpg_info.channels == 3, "JPEG SOF0 dimensions");

    // 3. Minimal WebP VP8X (1920x1080 RGBA)
    const webp_hdr: [30]u8 = [
        'R', 'I', 'F', 'F', 0x16, 0x00, 0x00, 0x00, 'W', 'E', 'B', 'P',
        'V', 'P', '8', 'X', 0x0A, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, // alpha flag set
        0x7F, 0x07, 0x00,       // width - 1 = 1919 -> 1920
        0x37, 0x04, 0x00,       // height - 1 = 1079 -> 1080
    ];
    assertTrue(detectImageFormat(&webp_hdr) == ImageFormat.WebP, "WebP magic detection");
    const webp_info = parseImageInfo(&webp_hdr)?;
    assertTrue(webp_info.width == 1920 && webp_info.height == 1080 && webp_info.channels == 4, "WebP VP8X dimensions");

    // 4. Base64 & Data URI round-trip
    let b64 = encodeBase64(alloc, &png_hdr)?;
    defer b64.deinit();
    let decoded = decodeBase64(alloc, b64.asSlice())?;
    defer decoded.deinit();
    assertTrue(std.mem.eql(u8, decoded.asSlice(), &png_hdr), "Base64 encode/decode exact round-trip");

    let uri = buildDataUri(alloc, "image/png", &png_hdr)?;
    defer uri.deinit();
    const parts = stripDataUri(uri.asSlice());
    assertTrue(std.mem.eql(u8, parts.mime, "image/png"), "Data URI mime parsed");
    assertTrue(std.mem.eql(u8, parts.b64, b64.asSlice()), "Data URI payload matches b64");
}

fn testMaskRoiCompositeAndPrompts(alloc: std.mem.Allocator)! {
    // Feathered rectangle mask
    const roi = RoiBox{ x: 4, y: 4, w: 6, h: 6 };
    let mask = AlphaMask.fromRect(alloc, 16, 16, roi, 2)?;
    defer mask.deinit();

    assertTrue(mask.getPixel(5, 5) == 255, "inside ROI must be 255");
    assertTrue(mask.getPixel(3, 5) > 0 && mask.getPixel(3, 5) < 255, "1px outside ROI must be feathered");
    assertTrue(mask.getPixel(0, 0) == 0, "far outside ROI must be 0");

    const tight = mask.boundingBox(255);
    assertTrue(tight.x == 4 && tight.y == 4 && tight.w == 6 && tight.h == 6, "tight ROI bounding box exact");
    assertTrue(mask.coverageRatio(1) > mask.coverageRatio(255), "feathered coverage exceeds core coverage");

    // Box feather pass on circular mask
    let circ = AlphaMask.fromCircle(alloc, 16, 16, 8, 8, 3, 0)?;
    defer circ.deinit();
    circ.applyBoxFeather(1)?;
    assertTrue(circ.getPixel(8, 8) == 255, "circle center stays opaque");

    // RgbaImage crop & alpha-blended composite
    let canvas = RgbaImage.initSolid(alloc, 16, 16, 10, 20, 30, 255)?;
    defer canvas.deinit();
    let patch = RgbaImage.initSolid(alloc, 16, 16, 250, 100, 50, 255)?;
    defer patch.deinit();
    canvas.compositeWithMask(patch, mask, 0, 0)?;

    const inside_off = canvas.pixelOffset(5, 5);
    const outside_off = canvas.pixelOffset(0, 0);
    const feather_off = canvas.pixelOffset(3, 5);
    assertTrue(canvas.pixels.asSlice()[inside_off] == 250, "composited inside pixel takes patch R");
    assertTrue(canvas.pixels.asSlice()[outside_off] == 10, "composited outside pixel keeps canvas R");
    assertTrue(canvas.pixels.asSlice()[feather_off] > 10 && canvas.pixels.asSlice()[feather_off] < 250, "feathered edge blended");

    let cropped = canvas.cropRoi(alloc, tight)?;
    defer cropped.deinit();
    assertTrue(cropped.width == 6 && cropped.height == 6, "cropped ROI dimensions");
    assertTrue(cropped.pixels.asSlice()[0] == 250, "cropped pixel content");

    // Staging & Inpaint prompt builders
    let stage_p = buildStagingPrompt(alloc, StagingPromptOptions{
        room_label: "Master Living",
        room_dims: "6.4m x 4.8m",
        style: DesignStyle.ItalianMinimalist,
        custom_prompt: "Warm travertine fireplace",
        is_equirectangular_360: true,
        has_struct_ref: true,
        has_depth_ref: true,
    })?;
    defer stage_p.deinit();
    assertTrue(std.mem.indexOf(u8, stage_p.asSlice(), "equirectangular") != null, "360 staging prompt directive");
    assertTrue(std.mem.indexOf(u8, stage_p.asSlice(), "travertine fireplace") != null, "custom staging preference");

    let inp_p = buildInpaintPrompt(alloc, InpaintPromptOptions{
        user_prompt: "curved cream boucle sofa",
        product_name: "Poliform Saint-Germain Sofa",
        has_overlay_highlight: true,
        has_reference_product: true,
        preserve_outside: true,
    })?;
    defer inp_p.deinit();
    assertTrue(std.mem.indexOf(u8, inp_p.asSlice(), "MAGENTA/PINK") != null, "overlay prompt reference");
    assertTrue(std.mem.indexOf(u8, inp_p.asSlice(), "Poliform Saint-Germain Sofa") != null, "product name in prompt");
}

fn testThreeProvidersRoundTrip(alloc: std.mem.Allocator)! {
    const sample_bytes = "FAKE_IMAGE_PAYLOAD_12345";
    let sample_b64 = encodeBase64(alloc, sample_bytes)?;
    defer sample_b64.deinit();

    // JSON escaping check
    let esc = OwnedStr.init(alloc);
    defer esc.deinit();
    appendJsonEscaped(*esc, "Line1\n\"Quote\"\\Slash\tTab")?;
    assertTrue(std.mem.eql(u8, esc.asSlice(), "\"Line1\\n\\\"Quote\\\"\\\\Slash\\tTab\""), "JSON escaping exact");

    // 1. Gemini Generate & Inpaint + Response Parse
    {
        let gcfg = GeminiConfig.init(alloc, "gm-test-key")?;
        defer gcfg.deinit();

        let ref1 = InlineImageRef.init(alloc, "image/png", sample_b64.asSlice())?;
        defer ref1.deinit();
        let ref_list = ManagedVec<InlineImageRef>.init(alloc);
        defer {
            let k: usize = 0;
            while (k < ref_list.length()) : (k += 1) {
                if (rp := ref_list.atMut(k)) rp.deinit();
            }
            ref_list.deinit();
        }
        ref_list.push(ref1.clone(alloc)?)?;

        let plan = buildGeminiGeneratePlan(alloc, gcfg, "Render \"Luxury\" Hall\nLine2", "21:9", ref_list.asSlice(), "")?;
        defer plan.deinit();
        assertTrue(std.mem.indexOf(u8, plan.url.asSlice(), "generativelanguage.googleapis.com") != null, "Gemini URL");
        assertTrue(std.mem.indexOf(u8, plan.body_json.asSlice(), "\"aspectRatio\":\"21:9\"") != null, "Gemini aspectRatio");
        assertTrue(std.mem.indexOf(u8, plan.body_json.asSlice(), "\"inlineData\"") != null, "Gemini inlineData");
        assertTrue(std.mem.indexOf(u8, plan.body_json.asSlice(), "\\\"Luxury\\\" Hall\\nLine2") != null, "Gemini prompt escaped");

        let mask_ref = InlineImageRef.init(alloc, "image/png", sample_b64.asSlice())?;
        defer mask_ref.deinit();
        let inp_plan = buildGeminiInpaintPlan(alloc, gcfg, "Replace chair", ref1, mask_ref, null, "1:1")?;
        defer inp_plan.deinit();
        assertTrue(std.mem.indexOf(u8, inp_plan.body_json.asSlice(), "Replace chair") != null, "Gemini inpaint payload");

        let resp_json = OwnedStr.init(alloc);
        defer resp_json.deinit();
        resp_json.appendFmt("{{\"candidates\":[{{\"content\":{{\"parts\":[{{\"text\":\"done\"}},{{\"inline_data\":{{\"mime_type\":\"image/png\",\"data\":\"{s}\"}}}}]}}}}]}}", .{
            sample_b64.asSlice(),
        })?;
        let parsed = parseGeminiResponse(alloc, resp_json.asSlice(), "gemini-3-pro-image-preview")?;
        defer parsed.deinit();
        assertTrue(parsed.completed && parsed.hasImage(), "Gemini candidate parsed");
        assertTrue(std.mem.eql(u8, parsed.mime_type.asSlice(), "image/png"), "Gemini mimeType extracted");
        assertTrue(std.mem.eql(u8, parsed.text_note.asSlice(), "done"), "Gemini text extracted");
        let decoded = parsed.decodeImageBytes(alloc)?;
        defer decoded.deinit();
        assertTrue(std.mem.eql(u8, decoded.asSlice(), sample_bytes), "Gemini decoded bytes match");
    }

    // 2. Seedream (Volcengine Ark / OpenAI-compatible) Generate & Edit + Response Parse
    {
        let scfg = SeedreamConfig.init(alloc, "ark-secret-key")?;
        defer scfg.deinit();
        let gplan = buildSeedreamGeneratePlan(alloc, scfg, "Modern coastal villa", "2048x1024", "blurry", 777)?;
        defer gplan.deinit();
        assertTrue(std.mem.indexOf(u8, gplan.url.asSlice(), "/images/generations") != null, "Seedream gen URL");
        assertTrue(std.mem.eql(u8, gplan.auth_header.asSlice(), "Bearer ark-secret-key"), "Seedream Bearer auth");
        assertTrue(std.mem.indexOf(u8, gplan.body_json.asSlice(), "\"seed\":777") != null, "Seedream seed");

        let base_ref = InlineImageRef.init(alloc, "image/jpeg", sample_b64.asSlice())?;
        defer base_ref.deinit();
        let mask_ref = InlineImageRef.init(alloc, "image/png", sample_b64.asSlice())?;
        defer mask_ref.deinit();
        let eplan = buildSeedreamEditPlan(alloc, scfg, "Add oak dining table", base_ref, mask_ref, "1024x1024")?;
        defer eplan.deinit();
        assertTrue(std.mem.indexOf(u8, eplan.url.asSlice(), "/images/edits") != null, "Seedream edit URL");
        assertTrue(std.mem.indexOf(u8, eplan.body_json.asSlice(), "data:image/png;base64,") != null, "Seedream mask data URI");

        const ark_resp = "{\"created\":1700000000,\"data\":[{\"url\":\"https://cdn.example.com/out.jpg\",\"revised_prompt\":\"refined villa\"}]}";
        let parsed = parseSeedreamResponse(alloc, ark_resp, "doubao-seedream-3-0-t2i-250415")?;
        defer parsed.deinit();
        assertTrue(parsed.completed && std.mem.eql(u8, parsed.image_url.asSlice(), "https://cdn.example.com/out.jpg"), "Seedream URL extracted");
        assertTrue(std.mem.eql(u8, parsed.text_note.asSlice(), "refined villa"), "Seedream revised_prompt extracted");
    }

    // 3. ComfyUI Workflow Graph + /prompt & /history/{id} Parse
    {
        let ccfg = ComfyUiConfig.init(alloc, "http://127.0.0.1:8188")?;
        defer ccfg.deinit();
        ccfg.setControlNet("control_v11f1p_sd15_depth.pth")?;

        let wf = buildComfyUiGenerateWorkflow(alloc, ccfg, "Zen living room", "lowres", 1024, 512, 99, "depth_map.png")?;
        defer wf.deinit();
        assertTrue(std.mem.indexOf(u8, wf.asSlice(), "\"ControlNetLoader\"") != null, "ComfyUI ControlNet node present");
        assertTrue(std.mem.indexOf(u8, wf.asSlice(), "\"KSampler\"") != null, "ComfyUI KSampler node present");
        assertTrue(std.mem.indexOf(u8, wf.asSlice(), "\"depth_map.png\"") != null, "ComfyUI control image bound");

        let pplan = buildComfyUiPromptPlan(alloc, ccfg, wf.asSlice())?;
        defer pplan.deinit();
        assertTrue(std.mem.eql(u8, pplan.url.asSlice(), "http://127.0.0.1:8188/prompt"), "ComfyUI /prompt URL");

        let inp_wf = buildComfyUiInpaintWorkflow(alloc, ccfg, "Oak table", "artifact", "room.png", "room_mask.png", 0.72, 123)?;
        defer inp_wf.deinit();
        assertTrue(std.mem.indexOf(u8, inp_wf.asSlice(), "\"VAEEncodeForInpaint\"") != null, "ComfyUI VAEEncodeForInpaint node");

        const prompt_resp = "{\"prompt_id\":\"pid-abc-99\",\"number\":3,\"node_errors\":{}}";
        let q_out = parseComfyUiPromptResponse(alloc, prompt_resp)?;
        defer q_out.deinit();
        assertTrue(std.mem.eql(u8, q_out.prompt_id.asSlice(), "pid-abc-99"), "ComfyUI prompt_id extracted");

        let h_url = buildComfyUiHistoryUrl(alloc, ccfg, q_out.prompt_id.asSlice())?;
        defer h_url.deinit();
        assertTrue(std.mem.eql(u8, h_url.asSlice(), "http://127.0.0.1:8188/history/pid-abc-99"), "ComfyUI history URL");

        const hist_resp = "{\"pid-abc-99\":{\"outputs\":{\"7\":{\"images\":[{\"filename\":\"cap_ai_media_0001_.png\",\"subfolder\":\"showroom\",\"type\":\"output\"}]}}}}";
        let h_out = parseComfyUiHistoryResponse(alloc, ccfg, hist_resp, "pid-abc-99")?;
        defer h_out.deinit();
        assertTrue(h_out.completed, "ComfyUI history marked completed");
        assertTrue(std.mem.eql(u8, h_out.image_filename.asSlice(), "cap_ai_media_0001_.png"), "ComfyUI filename parsed");
        assertTrue(std.mem.indexOf(u8, h_out.image_url.asSlice(), "/view?filename=cap_ai_media_0001_.png&subfolder=showroom&type=output") != null, "ComfyUI /view URL");
    }
}

fn testClientFallbackRoutingAndWireFormat(alloc: std.mem.Allocator)! {
    let client = AiMediaClient.init(alloc)?;
    defer client.deinit();

    // Leave Gemini unconfigured -> Seedream configured -> ComfyUI configured
    client.configureSeedream("ark-key-1", "doubao-seedream-3-0-t2i-250415", "")?;
    client.configureComfyUi("http://127.0.0.1:8188", "sdxl.safetensors", "")?;

    const policy = RetryPolicy{ max_attempts: 3, initial_backoff_ms: 100, max_backoff_ms: 500 };
    client.setRetryPolicy(policy);
    assertTrue(policy.shouldRetryStatus(429, 1), "retry on 429");
    assertTrue(policy.shouldRetryStatus(503, 2), "retry on 503");
    assertTrue(!policy.shouldRetryStatus(400, 1), "no retry on 400");
    assertTrue(policy.backoffMsForAttempt(2) == 200, "exponential backoff");

    // 1. Default chain [Gemini, Seedream, ComfyUI]: Gemini skipped, falls back to Seedream!
    let gen_req = GenerateRequest.init(alloc, "Minimalist oak kitchen")?;
    defer gen_req.deinit();
    gen_req.setDimensions(1280, 720)?;

    let res1 = client.buildGenerateDryRun(alloc, gen_req)?;
    defer res1.deinit();
    assertTrue(res1.ok && res1.dry_run, "dry-run generate succeeded");
    assertTrue(res1.provider_used == MediaProvider.Seedream, "fell back from Gemini to Seedream");
    assertTrue(res1.attempted_providers.length() == 2, "attempted Gemini then Seedream");

    // Verify cap:http wire formatting
    let wire = AiMediaClient.formatWireRequest(alloc, res1.plan)?;
    defer wire.deinit();
    assertTrue(std.mem.startsWith(u8, wire.asSlice(), "POST /api/v3/images/generations HTTP/1.1\r\n"), "cap:http wire POST line");

    // 2. Explicit preferred provider ComfyUI on InpaintRequest
    let b64 = encodeBase64(alloc, "IMG_BYTES")?;
    defer b64.deinit();
    let inp_req = InpaintRequest.init(alloc, "Replace lamp with brass pendant", "image/png", b64.asSlice(), "image/png", b64.asSlice())?;
    defer inp_req.deinit();
    inp_req.setPreferredProvider(MediaProvider.ComfyUI);
    inp_req.setComfyAssetNames("living.png", "living_mask.png")?;

    let res2 = client.buildInpaintDryRun(alloc, inp_req)?;
    defer res2.deinit();
    assertTrue(res2.ok && res2.provider_used == MediaProvider.ComfyUI, "preferred ComfyUI selected");
    assertTrue(std.mem.indexOf(u8, res2.plan.body_json.asSlice(), "VAEEncodeForInpaint") != null, "ComfyUI inpaint workflow built");
}

pub fn main()! {
    let dba: std.heap.DebugAllocator(.{}) = .init;
    const alloc = dba.allocator();

    testImageSniffingAndBase64(alloc)?;
    testMaskRoiCompositeAndPrompts(alloc)?;
    testThreeProvidersRoundTrip(alloc)?;
    testClientFallbackRoutingAndWireFormat(alloc)?;

    const leak_status = dba.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator detected memory leak!");
    std.debug.print("PASS @cap/ai-media: all 4 test suites (14 groups) passed (0-byte leaks)\n", .{});
}
