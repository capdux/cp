const std = @import("std");
import { LoaderLoadingError } from "./loaderLoadingError.cp";

pub enum LoaderValueKind {
    String,
    Buffer,
    None,
}

pub struct LoaderValue {
    pub kind: LoaderValueKind = .None,
    pub bytes: []const u8 = "",

    pub static fn fromString(s: []const u8): LoaderValue {
        return LoaderValue{ kind: .String, bytes: s };
    }

    pub static fn fromBuffer(b: []const u8): LoaderValue {
        return LoaderValue{ kind: .Buffer, bytes: b };
    }

    pub static fn none(): LoaderValue {
        return LoaderValue{ kind: .None, bytes: "" };
    }

    pub fn isNone(): bool {
        return _.kind == .None;
    }
}

pub struct LoaderExecResult {
    pub value: LoaderValue = LoaderValue.none(),
    pub err_msg: ([]const u8)? = null,
    pub has_value: bool = false,
}

pub type NormalLoaderFn = fn(*anyopaque, LoaderValue): LoaderExecResult;
pub type PitchLoaderFn = fn(*anyopaque, []const u8, []const u8, *std.StringHashMap([]const u8)): LoaderExecResult;

pub struct LoaderModule {
    pub normal: NormalLoaderFn? = null,
    pub pitch: PitchLoaderFn? = null,
    pub raw: bool = false,
}

pub struct LoaderObject {
    pub path: []const u8 = "",
    pub query: []const u8 = "",
    pub fragment: []const u8 = "",
    pub options_json: ([]const u8)? = null,
    pub ident: ([]const u8)? = null,
    pub loader_type: ([]const u8)? = null,
    pub normal: NormalLoaderFn? = null,
    pub pitch: PitchLoaderFn? = null,
    pub raw: bool = false,
    pub data: std.StringHashMap([]const u8),
    pub pitchExecuted: bool = false,
    pub normalExecuted: bool = false,
    pub loaded: bool = false,

    pub static fn init(allocator: std.mem.Allocator): LoaderObject {
        return LoaderObject{
            data: std.StringHashMap([]const u8).init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }
}

pub struct LoaderRegistry {
    pub modules: std.StringHashMap(LoaderModule),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): LoaderRegistry {
        return LoaderRegistry{
            modules: std.StringHashMap(LoaderModule).init(allocator),
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.modules.deinit();
    }

    pub fn register(*_, loader_path: []const u8, module: LoaderModule): !void {
        try _.modules.put(loader_path, module);
    }

    pub fn lookup(loader_path: []const u8): LoaderModule? {
        return _.modules.get(loader_path);
    }
}

/// Validate and bind a resolved module's normal/pitch/raw exports onto a LoaderObject.
pub fn handleResult(loader: *LoaderObject, module_opt: LoaderModule?): LoaderLoadingError? {
    const module = module_opt orelse {
        return LoaderLoadingError.init(
            "Module is not a loader (export function or es6 module)",
            loader.path,
        );
    };
    loader.normal = module.normal;
    loader.pitch = module.pitch;
    loader.raw = module.raw;

    if (loader.normal == null && loader.pitch == null) {
        return LoaderLoadingError.init(
            "Module is not a loader (must have normal or pitch function)",
            loader.path,
        );
    }
    loader.loaded = true;
    return null;
}

/// Resolve a loader by path from the registry (or use already-attached functions).
pub fn loadLoader(loader: *LoaderObject, registry: *const LoaderRegistry): LoaderLoadingError? {
    if (loader.loaded || loader.normal != null || loader.pitch != null) {
        loader.loaded = true;
        return null;
    }
    const found = registry.lookup(loader.path);
    return handleResult(loader, found);
}
