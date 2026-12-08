// Rendering execution context (port of core/context.ts)
const std = @import("std");
import { Logger, LoggerOptions } from "./logger.cp";
import { Cache, ResourceOptions } from "./cache_storage.cp";
import { Features } from "./features.cp";
import { Bounds } from "../css/layout/bounds.cp";

pub struct ContextOptions {
    pub logging: bool = false,
    pub allow_taint: bool = false,
    pub image_timeout: u32 = 15000,
    pub proxy: ([]const u8)? = null,
    pub use_cors: bool = false,
    pub origin: []const u8 = "http://localhost",
}

pub struct Context {
    pub instance_id: u32,
    pub window_bounds: Bounds,
    pub logger: Logger,
    pub cache: Cache,
    pub features: Features,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, options: ContextOptions, window_bounds: Bounds, instance_id: u32): Context {
        const res_opts = ResourceOptions {
            allow_taint: options.allow_taint,
            image_timeout: options.image_timeout,
            proxy: options.proxy,
            use_cors: options.use_cors,
        };
        return Context {
            instance_id: instance_id,
            window_bounds: window_bounds,
            logger: Logger.init(alloc, LoggerOptions { id: "#1", enabled: options.logging }),
            cache: Cache.init(alloc, res_opts, options.origin),
            features: Features.defaultFeatures(),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.logger.deinit();
        _.cache.deinit();
    }
}
