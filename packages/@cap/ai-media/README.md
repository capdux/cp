# `@cap/ai-media`

Pure-CP Strict-RAII multi-provider AI image generation & masked inpainting SDK inspired by CapBIM's Showroom AI worker.

## Modules

- **`src/inpaint.cp`**:
  - PNG / JPEG / WebP (VP8, VP8L, VP8X) magic-byte format sniffing & dimensions parsing (`detectImageFormat`, `parseImageInfo`).
  - Zero-raw-alloc Base64 encode/decode & Data URI helpers reusing `cap:base64` (`encodeBase64`, `decodeBase64`, `stripDataUri`, `buildDataUri`).
  - Binary & feathered `AlphaMask` builder (`fromRect`, `fromCircle`, `applyBoxFeather`, `boundingBox`, `coverageRatio`) and `RgbaImage` ROI crop / alpha-blended composite (`cropRoi`, `compositeWithMask`).
  - Architectural & interior staging + masked inpainting prompt template builders (`DesignStyle`, `buildStagingPrompt`, `buildInpaintPrompt`).
- **`src/providers.cp`**:
  - **Gemini** (`generativelanguage.googleapis.com`): Imagen / Gemini Flash Image JSON payload builders with `inlineData` image/mask/product parts and candidate image/text/error parsers.
  - **Seedream** (Volcengine Ark / OpenAI-compatible): `/images/generations` & `/images/edits` JSON request builders with Bearer auth and `b64_json` / `url` response extractors.
  - **ComfyUI**: Full node-graph JSON builders (`CheckpointLoaderSimple`, `CLIPTextEncode`, `EmptyLatentImage`, `ControlNetLoader`/`ControlNetApply`, `VAEEncodeForInpaint`, `KSampler`, `VAEDecode`, `SaveImage`) + `/prompt`, `/history/{id}`, and `/view` builders/parsers.
- **`src/index.cp`**:
  - Unified `AiMediaClient` facade dispatching `GenerateRequest` / `InpaintRequest` across `MediaProvider` (`Gemini`, `Seedream`, `ComfyUI`) with ordered fallback chain, retry policy, dry-run planning, and optional live HTTP execution via `cap:http` + `std.http.Client`.

## Quick Start

```cp
import { AiMediaClient, GeminiConfig, GenerateRequest, MediaProvider } from "@cap/ai-media";

let client = AiMediaClient.init(alloc);
defer client.deinit();
client.configureGemini(GeminiConfig.init(alloc, "demo-key")?)?;

let req = GenerateRequest.init(alloc, "Italian minimalist living room")?;
defer req.deinit();

let res = client.buildGenerateDryRun(alloc, req)?;
defer res.deinit();
```
