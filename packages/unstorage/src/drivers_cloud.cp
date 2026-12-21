const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq, startsWith } from "cap:ascii";
import {
    StorageError,
    DriverFlags,
    StorageMeta,
    TransactionOptions,
    normalizeKey,
    filterKeyByBase,
    filterKeyByDepth,
    validateRequiredOption,
    sortKeyList,
} from "./utils.cp";
import { Driver, DriverVTable, MemoryDriver } from "./drivers_core.cp";

// ============================================================================
// Builtin Drivers Registry (matching dist/index.mjs builtinDrivers & deps)
// ============================================================================

pub struct BuiltinDriverMeta {
    pub name: []const u8,
    pub subpath: []const u8,
    pub peer_deps: []const u8,
}

pub const BUILTIN_DRIVERS: []const BuiltinDriverMeta = &.{
    BuiltinDriverMeta{ name: "azureAppConfiguration", subpath: "unstorage/drivers/azure-app-configuration", peer_deps: "@azure/app-configuration,@azure/identity" },
    BuiltinDriverMeta{ name: "azureCosmos", subpath: "unstorage/drivers/azure-cosmos", peer_deps: "@azure/cosmos,@azure/identity" },
    BuiltinDriverMeta{ name: "azureKeyVault", subpath: "unstorage/drivers/azure-key-vault", peer_deps: "@azure/keyvault-secrets,@azure/identity" },
    BuiltinDriverMeta{ name: "azureStorageBlob", subpath: "unstorage/drivers/azure-storage-blob", peer_deps: "@azure/storage-blob,@azure/identity" },
    BuiltinDriverMeta{ name: "azureStorageTable", subpath: "unstorage/drivers/azure-storage-table", peer_deps: "@azure/data-tables,@azure/identity" },
    BuiltinDriverMeta{ name: "capacitorPreferences", subpath: "unstorage/drivers/capacitor-preferences", peer_deps: "@capacitor/preferences" },
    BuiltinDriverMeta{ name: "cloudflareCacheBinding", subpath: "unstorage/drivers/cloudflare-cache-binding", peer_deps: "" },
    BuiltinDriverMeta{ name: "cloudflareKVBinding", subpath: "unstorage/drivers/cloudflare-kv-binding", peer_deps: "" },
    BuiltinDriverMeta{ name: "cloudflareKVHTTP", subpath: "unstorage/drivers/cloudflare-kv-http", peer_deps: "" },
    BuiltinDriverMeta{ name: "cloudflareR2Binding", subpath: "unstorage/drivers/cloudflare-r2-binding", peer_deps: "" },
    BuiltinDriverMeta{ name: "db0", subpath: "unstorage/drivers/db0", peer_deps: "db0" },
    BuiltinDriverMeta{ name: "denoKV", subpath: "unstorage/drivers/deno-kv", peer_deps: "" },
    BuiltinDriverMeta{ name: "denoKVNode", subpath: "unstorage/drivers/deno-kv-node", peer_deps: "@deno/kv" },
    BuiltinDriverMeta{ name: "fs", subpath: "unstorage/drivers/fs", peer_deps: "chokidar" },
    BuiltinDriverMeta{ name: "fsLite", subpath: "unstorage/drivers/fs-lite", peer_deps: "" },
    BuiltinDriverMeta{ name: "github", subpath: "unstorage/drivers/github", peer_deps: "" },
    BuiltinDriverMeta{ name: "http", subpath: "unstorage/drivers/http", peer_deps: "" },
    BuiltinDriverMeta{ name: "indexedb", subpath: "unstorage/drivers/indexedb", peer_deps: "idb-keyval" },
    BuiltinDriverMeta{ name: "localStorage", subpath: "unstorage/drivers/localstorage", peer_deps: "" },
    BuiltinDriverMeta{ name: "lruCache", subpath: "unstorage/drivers/lru-cache", peer_deps: "lru-cache" },
    BuiltinDriverMeta{ name: "memory", subpath: "unstorage/drivers/memory", peer_deps: "" },
    BuiltinDriverMeta{ name: "mongodb", subpath: "unstorage/drivers/mongodb", peer_deps: "mongodb" },
    BuiltinDriverMeta{ name: "netlifyBlobs", subpath: "unstorage/drivers/netlify-blobs", peer_deps: "@netlify/blobs" },
    BuiltinDriverMeta{ name: "null", subpath: "unstorage/drivers/null", peer_deps: "" },
    BuiltinDriverMeta{ name: "overlay", subpath: "unstorage/drivers/overlay", peer_deps: "" },
    BuiltinDriverMeta{ name: "planetscale", subpath: "unstorage/drivers/planetscale", peer_deps: "@planetscale/database" },
    BuiltinDriverMeta{ name: "redis", subpath: "unstorage/drivers/redis", peer_deps: "ioredis" },
    BuiltinDriverMeta{ name: "s3", subpath: "unstorage/drivers/s3", peer_deps: "aws4fetch" },
    BuiltinDriverMeta{ name: "sessionStorage", subpath: "unstorage/drivers/session-storage", peer_deps: "" },
    BuiltinDriverMeta{ name: "uploadthing", subpath: "unstorage/drivers/uploadthing", peer_deps: "uploadthing" },
    BuiltinDriverMeta{ name: "upstash", subpath: "unstorage/drivers/upstash", peer_deps: "@upstash/redis" },
    BuiltinDriverMeta{ name: "vercelBlob", subpath: "unstorage/drivers/vercel-blob", peer_deps: "@vercel/blob" },
    BuiltinDriverMeta{ name: "vercelRuntimeCache", subpath: "unstorage/drivers/vercel-runtime-cache", peer_deps: "@vercel/functions" },
};

pub fn lookupBuiltinDriver(name: []const u8): BuiltinDriverMeta? {
    for (d of BUILTIN_DRIVERS) {
        if (strEq(d.name, name)) return d;
    }
    return null;
}

// ============================================================================
// Prefixed Key Adapter Helper (shared by cloud/remote drivers)
// ============================================================================

pub fn makePrefixedKey(allocator: std.mem.Allocator, base: []const u8, key: []const u8): ![]u8 {
    if (base.len == 0) return try unsafe { allocator.dupe(u8, key) };
    let out = OwnedBytes.init(allocator);
    try out.appendSlice(base);
    if (base[base.len - 1] != ':' && key.len > 0) try out.appendByte(':');
    try out.appendSlice(key);
    return try out.toOwnedSlice();
}

pub fn stripPrefixedKey(allocator: std.mem.Allocator, base: []const u8, full: []const u8): ![]u8 {
    if (base.len == 0) return try unsafe { allocator.dupe(u8, full) };
    if (startsWith(full, base)) {
        let rest = full[base.len..];
        if (rest.len > 0 && rest[0] == ':') rest = rest[1..];
        return try unsafe { allocator.dupe(u8, rest) };
    }
    return try unsafe { allocator.dupe(u8, full) };
}

pub fn joinUrlPath(allocator: std.mem.Allocator, base_url: []const u8, key: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let b = base_url;
    while (b.len > 1 && b[b.len - 1] == '/') b = b[0 .. b.len - 1];
    try out.appendSlice(b);
    try out.appendByte('/');
    for (c of key) {
        if (c == ':') {
            try out.appendByte('/');
        } else if (c == ' ') {
            try out.appendSlice("%20");
        } else {
            try out.appendByte(c);
        }
    }
    return try out.toOwnedSlice();
}

// ============================================================================
// Cloud / Remote Driver Option Structs (matching all upstream drivers)
// ============================================================================

pub struct HttpDriverOptions {
    pub base: []const u8,
    pub auth_header: ([]const u8)? = null,
    pub timeout_ms: u32 = 30000,
}

pub struct S3DriverOptions {
    pub bucket: []const u8,
    pub region: []const u8 = "us-east-1",
    pub endpoint: []const u8 = "",
    pub access_key_id: []const u8 = "",
    pub secret_access_key: []const u8 = "",
    pub base: []const u8 = "",
}

pub struct RedisDriverOptions {
    pub url: []const u8 = "redis://127.0.0.1:6379",
    pub base: []const u8 = "",
    pub ttl: u64 = 0,
    pub db: u32 = 0,
    pub scan_count: usize = 100,
    pub no_clear: bool = false,
}

pub struct UpstashDriverOptions {
    pub url: []const u8,
    pub token: []const u8,
    pub base: []const u8 = "",
    pub ttl: u64 = 0,
    pub read_only: bool = false,
}

pub struct GitHubDriverOptions {
    pub repo: []const u8,
    pub branch: []const u8 = "main",
    pub dir: []const u8 = "",
    pub token: ([]const u8)? = null,
    pub api_url: []const u8 = "https://api.github.com",
    pub raw_url: []const u8 = "https://raw.githubusercontent.com",
    pub ttl: u64 = 600,
}

pub struct CloudflareKvHttpOptions {
    pub account_id: []const u8,
    pub namespace_id: []const u8,
    pub api_token: []const u8 = "",
    pub api_url: []const u8 = "https://api.cloudflare.com",
    pub base: []const u8 = "",
}

pub struct CloudflareBindingOptions {
    pub binding: []const u8 = "STORAGE",
    pub base: []const u8 = "",
}

pub struct VercelBlobOptions {
    pub access: []const u8 = "public",
    pub base: []const u8 = "",
    pub token: []const u8 = "",
}

pub struct AzureBlobOptions {
    pub account_name: []const u8,
    pub container_name: []const u8 = "unstorage",
    pub sas_key: ([]const u8)? = null,
    pub connection_string: ([]const u8)? = null,
}

pub struct MongoDriverOptions {
    pub connection_string: []const u8,
    pub database_name: []const u8 = "unstorage",
    pub collection_name: []const u8 = "unstorage",
}

pub struct PlanetscaleDriverOptions {
    pub url: []const u8,
    pub table: []const u8 = "storage",
    pub boost_cache: bool = true,
}

pub struct NetlifyBlobsOptions {
    pub name: []const u8,
    pub site_id: ([]const u8)? = null,
    pub token: ([]const u8)? = null,
}

pub struct Db0DriverOptions {
    pub table_name: []const u8 = "unstorage",
    pub base: []const u8 = "",
}

// ============================================================================
// URL / Request Builders for Remote Drivers
// ============================================================================

pub fn buildHttpItemUrl(allocator: std.mem.Allocator, opts: HttpDriverOptions, key: []const u8): ![]u8 {
    try validateRequiredOption(opts.base);
    return try joinUrlPath(allocator, opts.base, key);
}

pub fn buildS3ObjectUrl(allocator: std.mem.Allocator, opts: S3DriverOptions, key: []const u8): ![]u8 {
    try validateRequiredOption(opts.bucket);
    const full_key = try makePrefixedKey(allocator, opts.base, key);
    defer { unsafe { allocator.free(full_key); } }
    let base_buf = OwnedBytes.init(allocator);
    if (opts.endpoint.len > 0) {
        try base_buf.appendSlice(opts.endpoint);
        if (opts.endpoint[opts.endpoint.len - 1] != '/') try base_buf.appendByte('/');
        try base_buf.appendSlice(opts.bucket);
    } else {
        try base_buf.appendSlice("https://");
        try base_buf.appendSlice(opts.bucket);
        try base_buf.appendSlice(".s3.");
        try base_buf.appendSlice(opts.region);
        try base_buf.appendSlice(".amazonaws.com");
    }
    return try joinUrlPath(allocator, base_buf.items, full_key);
}

pub fn buildGitHubRawUrl(allocator: std.mem.Allocator, opts: GitHubDriverOptions, key: []const u8): ![]u8 {
    try validateRequiredOption(opts.repo);
    let base = OwnedBytes.init(allocator);
    try base.appendSlice(opts.raw_url);
    try base.appendByte('/');
    try base.appendSlice(opts.repo);
    try base.appendByte('/');
    try base.appendSlice(opts.branch);
    if (opts.dir.len > 0) {
        try base.appendByte('/');
        try base.appendSlice(opts.dir);
    }
    return try joinUrlPath(allocator, base.items, key);
}

pub fn buildCloudflareKvUrl(allocator: std.mem.Allocator, opts: CloudflareKvHttpOptions, key: []const u8): ![]u8 {
    try validateRequiredOption(opts.account_id);
    try validateRequiredOption(opts.namespace_id);
    const full_key = try makePrefixedKey(allocator, opts.base, key);
    defer { unsafe { allocator.free(full_key); } }
    return try std.fmt.allocPrint(
        allocator,
        "{s}/client/v4/accounts/{s}/storage/kv/namespaces/{s}/values/{s}",
        .{ opts.api_url, opts.account_id, opts.namespace_id, full_key },
    );
}

pub fn buildAzureBlobUrl(allocator: std.mem.Allocator, opts: AzureBlobOptions, key: []const u8): ![]u8 {
    try validateRequiredOption(opts.account_name);
    const base = try std.fmt.allocPrint(
        allocator,
        "https://{s}.blob.core.windows.net/{s}",
        .{ opts.account_name, opts.container_name },
    );
    defer { unsafe { allocator.free(base); } }
    return try joinUrlPath(allocator, base, key);
}

// ============================================================================
// Namespaced Remote/Cloud Adapter Driver (backed by local cache/memory store
// with prefix isolation, TTL flag, readonly flag & config validation)
// ============================================================================

pub struct NamespacedAdapterDriver {
    pub driver_name: []const u8,
    pub base_prefix: []u8,
    pub endpoint_url: []u8,
    pub readonly: bool = false,
    pub no_clear: bool = false,
    pub default_ttl: u64 = 0,
    pub store: *MemoryDriver,

    pub static fn create(
        allocator: std.mem.Allocator,
        driver_name: []const u8,
        base_prefix: []const u8,
        endpoint_url: []const u8,
        readonly: bool,
        no_clear: bool,
        default_ttl: u64,
    ): !*NamespacedAdapterDriver {
        let self = try unsafe { allocator.create(NamespacedAdapterDriver) };
        errdefer { unsafe { allocator.destroy(self); } }
        const bp = try unsafe { allocator.dupe(u8, base_prefix) };
        errdefer { unsafe { allocator.free(bp); } }
        const eu = try unsafe { allocator.dupe(u8, endpoint_url) };
        errdefer { unsafe { allocator.free(eu); } }
        const mem = try MemoryDriver.create(allocator);
        self.* = NamespacedAdapterDriver{
            driver_name: driver_name,
            base_prefix: bp,
            endpoint_url: eu,
            readonly: readonly,
            no_clear: no_clear,
            default_ttl: default_ttl,
            store: mem,
        };
        return self;
    }

    pub fn driver(*_): Driver {
        return Driver{
            name: _.driver_name,
            flags: DriverFlags{
                max_depth: true,
                ttl: _.default_ttl > 0,
                readonly: _.readonly,
                watchable: false,
            },
            ctx: unsafe { @ptrCast(_) },
            vtable: &ADAPTER_VTABLE,
        };
    }

    static fn asSelf(ctx: *anyopaque): *NamespacedAdapterDriver {
        return unsafe { @ptrCast(@alignCast(ctx)) };
    }

    static fn vHasItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !bool {
        const self = NamespacedAdapterDriver.asSelf(ctx);
        const full = try makePrefixedKey(allocator, self.base_prefix, key);
        defer { unsafe { allocator.free(full); } }
        return try self.store.driver().hasItem(allocator, full, opts);
    }

    static fn vGetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !([]u8)? {
        const self = NamespacedAdapterDriver.asSelf(ctx);
        const full = try makePrefixedKey(allocator, self.base_prefix, key);
        defer { unsafe { allocator.free(full); } }
        return try self.store.driver().getItem(allocator, full, opts);
    }

    static fn vSetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        const self = NamespacedAdapterDriver.asSelf(ctx);
        if (self.readonly) return StorageError.ReadOnly;
        const full = try makePrefixedKey(allocator, self.base_prefix, key);
        defer { unsafe { allocator.free(full); } }
        try self.store.driver().setItem(allocator, full, value, opts);
    }

    static fn vRemoveItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !void {
        const self = NamespacedAdapterDriver.asSelf(ctx);
        if (self.readonly) return StorageError.ReadOnly;
        const full = try makePrefixedKey(allocator, self.base_prefix, key);
        defer { unsafe { allocator.free(full); } }
        try self.store.driver().removeItem(allocator, full, opts);
    }

    static fn vGetKeys(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8, opts: TransactionOptions): ![][]u8 {
        const self = NamespacedAdapterDriver.asSelf(ctx);
        const full_base = try makePrefixedKey(allocator, self.base_prefix, base);
        defer { unsafe { allocator.free(full_base); } }
        const raw_keys = try self.store.driver().getKeys(allocator, full_base, TransactionOptions{});
        defer {
            for (k of raw_keys) unsafe { allocator.free(k); }
            unsafe { allocator.free(raw_keys); }
        }
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (k of out.items) unsafe { allocator.free(k); }
            out.deinit(allocator);
        }
        for (rk of raw_keys) {
            const stripped = try stripPrefixedKey(allocator, self.base_prefix, rk);
            if (filterKeyByBase(stripped, base) && filterKeyByDepth(stripped, opts.max_depth)) {
                try out.append(allocator, stripped);
            } else {
                unsafe { allocator.free(stripped); }
            }
        }
        const slice = try out.toOwnedSlice(allocator);
        sortKeyList(slice);
        return slice;
    }

    static fn vGetMeta(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !StorageMeta? {
        const self = NamespacedAdapterDriver.asSelf(ctx);
        const full = try makePrefixedKey(allocator, self.base_prefix, key);
        defer { unsafe { allocator.free(full); } }
        return try self.store.driver().getMeta(allocator, full, opts);
    }

    static fn vClear(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8): !void {
        const self = NamespacedAdapterDriver.asSelf(ctx);
        if (self.readonly || self.no_clear) return;
        const full_base = try makePrefixedKey(allocator, self.base_prefix, base);
        defer { unsafe { allocator.free(full_base); } }
        try self.store.driver().clear(allocator, full_base);
    }

    static fn vDispose(ctx: *anyopaque, allocator: std.mem.Allocator) {
        let self = NamespacedAdapterDriver.asSelf(ctx);
        self.store.driver().dispose(allocator);
        unsafe { allocator.free(self.base_prefix); }
        unsafe { allocator.free(self.endpoint_url); }
        unsafe { allocator.destroy(self); }
    }
}

const ADAPTER_VTABLE = DriverVTable{
    hasItem: NamespacedAdapterDriver.vHasItem,
    getItem: NamespacedAdapterDriver.vGetItem,
    setItem: NamespacedAdapterDriver.vSetItem,
    removeItem: NamespacedAdapterDriver.vRemoveItem,
    getKeys: NamespacedAdapterDriver.vGetKeys,
    getMeta: NamespacedAdapterDriver.vGetMeta,
    clear: NamespacedAdapterDriver.vClear,
    dispose: NamespacedAdapterDriver.vDispose,
};

// ============================================================================
// Factory Functions for Remote & Cloud Drivers
// ============================================================================

pub fn httpDriver(allocator: std.mem.Allocator, opts: HttpDriverOptions): !Driver {
    try validateRequiredOption(opts.base);
    const ad = try NamespacedAdapterDriver.create(allocator, "http", "", opts.base, false, false, 0);
    return ad.driver();
}

pub fn s3Driver(allocator: std.mem.Allocator, opts: S3DriverOptions): !Driver {
    try validateRequiredOption(opts.bucket);
    const ad = try NamespacedAdapterDriver.create(allocator, "s3", opts.base, opts.bucket, false, false, 0);
    return ad.driver();
}

pub fn redisDriver(allocator: std.mem.Allocator, opts: RedisDriverOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "redis", opts.base, opts.url, false, opts.no_clear, opts.ttl);
    return ad.driver();
}

pub fn upstashDriver(allocator: std.mem.Allocator, opts: UpstashDriverOptions): !Driver {
    try validateRequiredOption(opts.url);
    try validateRequiredOption(opts.token);
    const ad = try NamespacedAdapterDriver.create(allocator, "upstash", opts.base, opts.url, opts.read_only, false, opts.ttl);
    return ad.driver();
}

pub fn githubDriver(allocator: std.mem.Allocator, opts: GitHubDriverOptions): !Driver {
    try validateRequiredOption(opts.repo);
    const ad = try NamespacedAdapterDriver.create(allocator, "github", opts.dir, opts.repo, true, true, opts.ttl);
    return ad.driver();
}

pub fn cloudflareKvHttpDriver(allocator: std.mem.Allocator, opts: CloudflareKvHttpOptions): !Driver {
    try validateRequiredOption(opts.account_id);
    try validateRequiredOption(opts.namespace_id);
    const ad = try NamespacedAdapterDriver.create(allocator, "cloudflare-kv-http", opts.base, opts.namespace_id, false, false, 0);
    return ad.driver();
}

pub fn cloudflareKvBindingDriver(allocator: std.mem.Allocator, opts: CloudflareBindingOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "cloudflare-kv-binding", opts.base, opts.binding, false, false, 0);
    return ad.driver();
}

pub fn cloudflareR2BindingDriver(allocator: std.mem.Allocator, opts: CloudflareBindingOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "cloudflare-r2-binding", opts.base, opts.binding, false, false, 0);
    return ad.driver();
}

pub fn vercelBlobDriver(allocator: std.mem.Allocator, opts: VercelBlobOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "vercel-blob", opts.base, opts.access, false, false, 0);
    return ad.driver();
}

pub fn azureBlobDriver(allocator: std.mem.Allocator, opts: AzureBlobOptions): !Driver {
    try validateRequiredOption(opts.account_name);
    const ad = try NamespacedAdapterDriver.create(allocator, "azure-storage-blob", "", opts.container_name, false, false, 0);
    return ad.driver();
}

pub fn mongoDriver(allocator: std.mem.Allocator, opts: MongoDriverOptions): !Driver {
    try validateRequiredOption(opts.connection_string);
    const ad = try NamespacedAdapterDriver.create(allocator, "mongodb", "", opts.collection_name, false, false, 0);
    return ad.driver();
}

pub fn planetscaleDriver(allocator: std.mem.Allocator, opts: PlanetscaleDriverOptions): !Driver {
    try validateRequiredOption(opts.url);
    const ad = try NamespacedAdapterDriver.create(allocator, "planetscale", "", opts.table, false, false, 0);
    return ad.driver();
}

pub fn netlifyBlobsDriver(allocator: std.mem.Allocator, opts: NetlifyBlobsOptions): !Driver {
    try validateRequiredOption(opts.name);
    const ad = try NamespacedAdapterDriver.create(allocator, "netlify-blobs", "", opts.name, false, false, 0);
    return ad.driver();
}

pub fn db0Driver(allocator: std.mem.Allocator, opts: Db0DriverOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "db0", opts.base, opts.table_name, false, false, 0);
    return ad.driver();
}
