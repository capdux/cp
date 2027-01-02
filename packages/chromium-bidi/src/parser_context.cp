// packages/chromium-bidi/src/parser_context.cp
// Pure-CP port of `src/protocol-parser/` & `bidiTab/BidiParser.js` for all 12 `browsingContext.*` commands.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { ReadinessState, CreateContextType, BidiViewport, PrintOptions, ScreenshotClip } from "./browsing_context.cp";
import { NodeLocator } from "./locator_engine.cp";
import { SerializationOptions } from "./serialization_engine.cp";

/// Screenshot image format (`browsingContext.ImageFormat`).
pub enum ScreenshotFormat {
    Png = 0,
    Jpeg = 1,
    Webp = 2,
}

pub fn parseScreenshotFormat(mime: string): ScreenshotFormat? {
    if (eqIgnoreCase(mime, "image/png")) return ScreenshotFormat.Png;
    if (eqIgnoreCase(mime, "image/jpeg")) return ScreenshotFormat.Jpeg;
    if (eqIgnoreCase(mime, "image/webp")) return ScreenshotFormat.Webp;
    return null;
}

pub fn screenshotFormatMime(f: ScreenshotFormat): string {
    return switch (f) {
        ScreenshotFormat.Png => "image/png",
        ScreenshotFormat.Jpeg => "image/jpeg",
        ScreenshotFormat.Webp => "image/webp",
    };
}

/// Screenshot origin (`viewport` | `document`).
pub enum ScreenshotOrigin {
    Viewport = 0,
    Document = 1,
}

/// Validated `browsingContext.activate` parameters.
pub struct ActivateParams {
    pub context: string = "";

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        return null;
    }
}

/// Validated `browsingContext.captureScreenshot` parameters.
pub struct CaptureScreenshotParams {
    pub context: string = "";
    pub origin: ScreenshotOrigin = ScreenshotOrigin.Viewport;
    pub format: ScreenshotFormat = ScreenshotFormat.Png;
    pub quality: f64? = null; // 0.0 .. 1.0
    pub clip: ScreenshotClip? = null;

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        if (q := _.quality) {
            if (q < 0.0 || q > 1.0) return BidiException.invalidArgument("quality must be between 0.0 and 1.0");
        }
        if (c := _.clip) {
            if (c.width <= 0.0 || c.height <= 0.0) {
                return BidiException.invalidArgument("clip width and height must be positive");
            }
        }
        return null;
    }
}

/// Validated `browsingContext.close` parameters.
pub struct CloseContextParams {
    pub context: string = "";
    pub promptUnload: bool = false;

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        return null;
    }
}

/// Validated `browsingContext.create` parameters.
pub struct CreateContextParams {
    pub createType: CreateContextType = CreateContextType.Tab;
    pub referenceContext: string = "";
    pub background: bool = false;
    pub userContext: string = "";

    pub fn validate(): BidiException? {
        if (_.referenceContext.len > 0 && _.userContext.len > 0) {
            return BidiException.invalidArgument("Cannot specify both referenceContext and userContext");
        }
        return null;
    }
}

/// Validated `browsingContext.getTree` parameters.
pub struct GetTreeParams {
    pub maxDepth: u32? = null;
    pub root: string = "";
}

/// Validated `browsingContext.handleUserPrompt` parameters.
pub struct HandleUserPromptParams {
    pub context: string = "";
    pub accept: bool = true;
    pub userText: string = "";

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        return null;
    }
}

/// Validated `browsingContext.locateNodes` parameters.
pub struct LocateNodesParams {
    pub context: string = "";
    pub locator: NodeLocator = NodeLocator{},
    pub maxNodeCount: usize? = null;
    pub serializationOptions: SerializationOptions = SerializationOptions{},
    pub startNodeSharedIds: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.startNodeSharedIds.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        if (err := _.locator.validate()) return err;
        if (mc := _.maxNodeCount) {
            if (mc == 0) return BidiException.invalidArgument("maxNodeCount must be >= 1");
        }
        return null;
    }
}

/// Validated `browsingContext.navigate` parameters.
pub struct NavigateParams {
    pub context: string = "";
    pub url: string = "";
    pub wait: ReadinessState = ReadinessState.None;

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        if (_.url.len == 0) return BidiException.invalidArgument("url is required");
        return null;
    }
}

/// Validated `browsingContext.print` parameters.
pub struct PrintParams {
    pub context: string = "";
    pub options: PrintOptions = PrintOptions{},

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        return _.options.validate();
    }
}

/// Validated `browsingContext.reload` parameters.
pub struct ReloadParams {
    pub context: string = "";
    pub ignoreCache: bool = false;
    pub wait: ReadinessState = ReadinessState.None;

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        return null;
    }
}

/// Validated `browsingContext.setViewport` parameters.
pub struct SetViewportParams {
    pub context: string = "";
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub viewport: BidiViewport? = null;
    pub devicePixelRatio: f64? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.context.len == 0 && _.userContexts.items.len == 0) {
            return BidiException.invalidArgument("setViewport requires context or userContexts");
        }
        if (_.context.len > 0 && _.userContexts.items.len > 0) {
            return BidiException.invalidArgument("setViewport cannot specify both context and userContexts");
        }
        if (vp := _.viewport) {
            if (vp.width == 0 || vp.height == 0) {
                return BidiException.invalidArgument("viewport width and height must be positive");
            }
        }
        if (dpr := _.devicePixelRatio) {
            if (dpr <= 0.0) return BidiException.invalidArgument("devicePixelRatio must be positive");
        }
        return null;
    }
}

/// Validated `browsingContext.traverseHistory` parameters.
pub struct TraverseHistoryParams {
    pub context: string = "";
    pub delta: i32 = 0;

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        return null;
    }
}
