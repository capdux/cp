// nan::v8_abi_matrix — Node.js NODE_MODULE_VERSION & V8 ABI compatibility matrix
const std = @import("std");

pub const NAN_MAJOR_VERSION: u32 = 2;
pub const NAN_MINOR_VERSION: u32 = 30;
pub const NAN_PATCH_VERSION: u32 = 0;

/// Node.js / V8 ABI capability record matching NAN version guards (`NODE_MODULE_VERSION`).
pub struct NodeAbiRecord {
    pub module_version: u32,
    pub node_release: []const u8,
    pub v8_version: []const u8,
    pub has_maybe_api: bool,
    pub has_context_aware: bool,
    pub has_private_props: bool,
    pub has_async_hooks: bool,
    pub has_bigint: bool,
    pub has_backing_store: bool,

    pub fn isModernV8(): bool {
        return _.module_version >= 64;
    }

    pub fn supportsWorkerThreads(): bool {
        return _.has_context_aware and _.module_version >= 64;
    }

    pub fn requiresExplicitContext(): bool {
        return _.module_version >= 57;
    }

    pub fn usesNewBufferBackingStore(): bool {
        return _.has_backing_store;
    }
}

/// Look up a `NodeAbiRecord` by `NODE_MODULE_VERSION`.
pub fn lookupNodeAbi(abi: u32): NodeAbiRecord? {
    return switch (abi) {
        11 => NodeAbiRecord{ module_version: 11, node_release: "0.10", v8_version: "3.14.5", has_maybe_api: false, has_context_aware: false, has_private_props: false, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        14 => NodeAbiRecord{ module_version: 14, node_release: "0.12", v8_version: "3.28.73", has_maybe_api: false, has_context_aware: false, has_private_props: false, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        42 => NodeAbiRecord{ module_version: 42, node_release: "1.0", v8_version: "4.1.0", has_maybe_api: true, has_context_aware: false, has_private_props: false, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        43 => NodeAbiRecord{ module_version: 43, node_release: "1.1", v8_version: "4.1.0", has_maybe_api: true, has_context_aware: false, has_private_props: false, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        44 => NodeAbiRecord{ module_version: 44, node_release: "2.0", v8_version: "4.2.77", has_maybe_api: true, has_context_aware: false, has_private_props: false, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        45 => NodeAbiRecord{ module_version: 45, node_release: "3.0", v8_version: "4.4.63", has_maybe_api: true, has_context_aware: false, has_private_props: false, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        46 => NodeAbiRecord{ module_version: 46, node_release: "4.0", v8_version: "4.5.103", has_maybe_api: true, has_context_aware: false, has_private_props: true, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        47 => NodeAbiRecord{ module_version: 47, node_release: "5.0", v8_version: "4.6.85", has_maybe_api: true, has_context_aware: false, has_private_props: true, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        48 => NodeAbiRecord{ module_version: 48, node_release: "6.0", v8_version: "5.1.281", has_maybe_api: true, has_context_aware: false, has_private_props: true, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        51 => NodeAbiRecord{ module_version: 51, node_release: "7.0", v8_version: "5.4.500", has_maybe_api: true, has_context_aware: false, has_private_props: true, has_async_hooks: false, has_bigint: false, has_backing_store: false },
        57 => NodeAbiRecord{ module_version: 57, node_release: "8.0", v8_version: "6.2.414", has_maybe_api: true, has_context_aware: false, has_private_props: true, has_async_hooks: true, has_bigint: false, has_backing_store: false },
        59 => NodeAbiRecord{ module_version: 59, node_release: "9.0", v8_version: "6.2.414", has_maybe_api: true, has_context_aware: false, has_private_props: true, has_async_hooks: true, has_bigint: false, has_backing_store: false },
        64 => NodeAbiRecord{ module_version: 64, node_release: "10.0", v8_version: "6.8.275", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: false, has_backing_store: false },
        67 => NodeAbiRecord{ module_version: 67, node_release: "11.0", v8_version: "7.0.276", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: false },
        72 => NodeAbiRecord{ module_version: 72, node_release: "12.0", v8_version: "7.8.279", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: false },
        79 => NodeAbiRecord{ module_version: 79, node_release: "13.0", v8_version: "7.9.317", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        83 => NodeAbiRecord{ module_version: 83, node_release: "14.0", v8_version: "8.4.371", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        88 => NodeAbiRecord{ module_version: 88, node_release: "15.0", v8_version: "8.6.395", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        93 => NodeAbiRecord{ module_version: 93, node_release: "16.0", v8_version: "9.4.146", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        102 => NodeAbiRecord{ module_version: 102, node_release: "17.0", v8_version: "9.6.180", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        108 => NodeAbiRecord{ module_version: 108, node_release: "18.0", v8_version: "10.2.154", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        111 => NodeAbiRecord{ module_version: 111, node_release: "19.0", v8_version: "10.8.168", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        115 => NodeAbiRecord{ module_version: 115, node_release: "20.0", v8_version: "11.3.244", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        120 => NodeAbiRecord{ module_version: 120, node_release: "21.0", v8_version: "11.8.172", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        127 => NodeAbiRecord{ module_version: 127, node_release: "22.0", v8_version: "12.4.254", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        131 => NodeAbiRecord{ module_version: 131, node_release: "23.0", v8_version: "12.9.202", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        137 => NodeAbiRecord{ module_version: 137, node_release: "24.0", v8_version: "13.6.233", has_maybe_api: true, has_context_aware: true, has_private_props: true, has_async_hooks: true, has_bigint: true, has_backing_store: true },
        else => null,
    };
}

/// Look up the latest ABI record supported by NAN 2.30.0.
pub fn latestSupportedNodeAbi(): NodeAbiRecord {
    return lookupNodeAbi(137).?;
}

/// Check whether a given `NODE_MODULE_VERSION` requires `v8::MaybeLocal` APIs.
pub fn abiRequiresMaybeLocal(abi: u32): bool {
    return abi >= 42;
}

/// Check whether a given `NODE_MODULE_VERSION` supports `v8::Global` move semantics.
pub fn abiSupportsGlobalMove(abi: u32): bool {
    return abi >= 46;
}

/// Check whether a given `NODE_MODULE_VERSION` deprecated `v8::Object::ForceSet`.
pub fn abiDeprecatedForceSet(abi: u32): bool {
    return abi >= 57;
}

/// Check whether a given `NODE_MODULE_VERSION` removed `MakeCallback` without `AsyncResource`.
pub fn abiPrefersAsyncResource(abi: u32): bool {
    return abi >= 64;
}

/// Check whether `v8::ArrayBuffer::Externalize` was replaced by `GetBackingStore`.
pub fn abiUsesBackingStore(abi: u32): bool {
    return abi >= 79;
}

/// Check whether `v8::ScriptOrigin` requires `v8::Isolate*` as first constructor argument.
pub fn abiScriptOriginRequiresIsolate(abi: u32): bool {
    return abi >= 93;
}

/// Parse a `"major.minor.patch"` V8 version string into numeric components.
pub struct SemverTriple {
    pub major: u32,
    pub minor: u32,
    pub patch: u32,

    pub fn isAtLeast(maj: u32, min: u32, pat: u32): bool {
        if (_.major != maj) return _.major > maj;
        if (_.minor != min) return _.minor > min;
        return _.patch >= pat;
    }
}

pub fn parseV8Version(s: []const u8): SemverTriple? {
    let it = std.mem.splitScalar(u8, s, '.');
    let p0 = it.next() orelse return null;
    let p1 = it.next() orelse return null;
    let p2 = it.next() orelse "0";
    let maj = std.fmt.parseInt(u32, p0, 10) catch return null;
    let min = std.fmt.parseInt(u32, p1, 10) catch return null;
    let pat = std.fmt.parseInt(u32, p2, 10) catch return null;
    return SemverTriple{ major: maj, minor: min, patch: pat };
}

/// Determine the NAN compatibility layer name for a `NODE_MODULE_VERSION`.
pub fn nanCompatLayerName(abi: u32): []const u8 {
    if (abi < 14) return "pre_12";
    if (abi < 42) return "node_12";
    if (abi < 46) return "v8_43_maybe";
    if (abi < 57) return "v8_46_private";
    if (abi < 64) return "v8_57_context";
    if (abi < 79) return "v8_64_async_resource";
    if (abi < 93) return "v8_79_backing_store";
    if (abi < 115) return "v8_93_isolate_origin";
    return "v8_115_modern";
}

/// Count how many registered Node ABI versions satisfy `min_abi`.
pub fn countAbisSince(min_abi: u32): usize {
    let count: usize = 0;
    let probe: u32 = 11;
    while (probe <= 137) : (probe += 1) {
        if (probe >= min_abi and lookupNodeAbi(probe) != null) {
            count += 1;
        }
    }
    return count;
}

pub const NODE_0_10_MODULE_VERSION: u32 = 11;
pub const NODE_0_12_MODULE_VERSION: u32 = 14;
pub const NODE_1_0_MODULE_VERSION: u32 = 42;
pub const NODE_1_1_MODULE_VERSION: u32 = 43;
pub const NODE_2_0_MODULE_VERSION: u32 = 44;
pub const NODE_3_0_MODULE_VERSION: u32 = 45;
pub const NODE_4_0_MODULE_VERSION: u32 = 46;
pub const NODE_5_0_MODULE_VERSION: u32 = 47;
pub const NODE_6_0_MODULE_VERSION: u32 = 48;
pub const NODE_7_0_MODULE_VERSION: u32 = 51;
pub const NODE_8_0_MODULE_VERSION: u32 = 57;
pub const NODE_9_0_MODULE_VERSION: u32 = 59;
pub const NODE_10_0_MODULE_VERSION: u32 = 64;
pub const NODE_11_0_MODULE_VERSION: u32 = 67;
pub const NODE_12_0_MODULE_VERSION: u32 = 72;
pub const NODE_13_0_MODULE_VERSION: u32 = 79;
pub const NODE_14_0_MODULE_VERSION: u32 = 83;
pub const NODE_15_0_MODULE_VERSION: u32 = 88;
pub const NODE_16_0_MODULE_VERSION: u32 = 93;
pub const NODE_17_0_MODULE_VERSION: u32 = 102;
pub const NODE_18_0_MODULE_VERSION: u32 = 108;
pub const NODE_19_0_MODULE_VERSION: u32 = 111;
pub const NODE_20_0_MODULE_VERSION: u32 = 115;
pub const NODE_21_0_MODULE_VERSION: u32 = 120;
pub const NODE_22_0_MODULE_VERSION: u32 = 127;
pub const NODE_23_0_MODULE_VERSION: u32 = 131;
pub const NODE_24_0_MODULE_VERSION: u32 = 137;
