// Type definitions for CP

export class PrebuildTarget {
    runtime: &[]u8,
    target: &[]u8,
}

export class LogCollector {
    warnings: std.ArrayList([]u8),
    errors: std.ArrayList([]u8),
    fn init(): LogCollector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn warn(_: auto, allocator: std.mem.Allocator, msg: &[]u8): !void;
    fn logError(_: auto, allocator: std.mem.Allocator, msg: &[]u8): !void;
}

export class NapiEnv {
    node_version: &[]u8,
    process_napi_version: u32?,
    package_napi_versions: &[]u32,
    fn parseNodeMajorMinor(): struct { major: u32, minor: u32 };
    fn getNapiVersion(): u32?;
    fn packageSupportsVersion(napi_version: u32): bool;
    fn isSupportedVersion(napi_version: u32): bool;
    fn getNapiBuildVersions(allocator: std.mem.Allocator): !std.ArrayList(u32);
    fn getBestNapiBuildVersion(): u32?;
    fn logUnsupportedVersion(allocator: std.mem.Allocator, napi_version: u32, log: &mut LogCollector): !void;
    fn logMissingNapiVersions(allocator: std.mem.Allocator, targets: &[]&[]u8, prebuilds: &[]PrebuildTarget, log: &mut LogCollector): !void;
}

export fn isNapiRuntime(runtime: &[]u8): bool;
export fn prebuildExists(prebuilds: &[]PrebuildTarget, napi_version: &[]u8): bool;
export fn filterSupportedPrebuilds(allocator: std.mem.Allocator, env: NapiEnv, prebuilds: &[]PrebuildTarget): !std.ArrayList(PrebuildTarget);
export fn getNapiBuildVersionStrings(allocator: std.mem.Allocator, env: NapiEnv): !std.ArrayList([]u8);
