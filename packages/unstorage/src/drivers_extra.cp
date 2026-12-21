const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import {
    StorageError,
    validateRequiredOption,
    normalizeKey,
} from "./utils.cp";
import { Driver, memoryDriver, nullDriver } from "./drivers_core.cp";
import { NamespacedAdapterDriver, joinUrlPath } from "./drivers_cloud.cp";

// ============================================================================
// Extended Platform & Cloud Drivers (Azure, Cloudflare Cache, Deno KV,
// Capacitor, IndexedDB, UploadThing, Vercel Runtime Cache)
// ============================================================================

pub struct AzureAppConfigOptions {
    pub app_config_name: []const u8 = "",
    pub endpoint: []const u8 = "",
    pub prefix: []const u8 = "",
    pub label: []const u8 = "",
}

pub struct AzureCosmosOptions {
    pub endpoint: []const u8 = "",
    pub account_name: []const u8 = "",
    pub database_name: []const u8 = "unstorage",
    pub container_name: []const u8 = "unstorage",
}

pub struct AzureKeyVaultOptions {
    pub vault_name: []const u8 = "",
    pub service_url: []const u8 = "",
    pub page_size: usize = 25,
}

pub struct AzureTableOptions {
    pub account_name: []const u8 = "",
    pub table_name: []const u8 = "unstorage",
    pub partition_key: []const u8 = "unstorage",
    pub page_size: usize = 1000,
}

pub struct CapacitorPreferencesOptions {
    pub base: []const u8 = "",
}

pub struct CloudflareCacheOptions {
    pub base: []const u8 = "",
    pub cache_name: []const u8 = "unstorage",
    pub ttl: u64 = 0,
}

pub struct DenoKvOptions {
    pub base: []const u8 = "",
    pub path: []const u8 = "",
}

pub struct IndexedDbOptions {
    pub base: []const u8 = "",
    pub db_name: []const u8 = "unstorage",
    pub store_name: []const u8 = "unstorage",
}

pub struct UploadThingOptions {
    pub token: []const u8 = "",
    pub base: []const u8 = "",
    pub acl: []const u8 = "public-read",
}

pub struct VercelRuntimeCacheOptions {
    pub base: []const u8 = "",
    pub ttl: u64 = 0,
    pub tags: []const []const u8 = &.{},
}

// ----------------------------------------------------------------------------
// Key / URL Sanitizers & Endpoint Builders
// ----------------------------------------------------------------------------

pub fn sanitizeAzureKeyVaultName(allocator: std.mem.Allocator, raw_key: []const u8): ![]u8 {
    // Azure Key Vault secret names only allow [0-9a-zA-Z-]
    const norm = try normalizeKey(allocator, raw_key);
    defer { unsafe { allocator.free(norm); } }
    let out = OwnedBytes.init(allocator);
    for (ch of norm) {
        const is_alnum = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
        if (is_alnum || ch == '-') {
            try out.appendByte(ch);
        } else {
            try out.appendByte('-');
        }
    }
    return try out.toOwnedSlice();
}

pub fn buildAzureAppConfigUrl(allocator: std.mem.Allocator, opts: AzureAppConfigOptions, key: []const u8): ![]u8 {
    let base_buf = OwnedBytes.init(allocator);
    if (opts.endpoint.len > 0) {
        try base_buf.appendSlice(opts.endpoint);
    } else {
        try validateRequiredOption(opts.app_config_name);
        try base_buf.appendSlice("https://");
        try base_buf.appendSlice(opts.app_config_name);
        try base_buf.appendSlice(".azconfig.io");
    }
    try base_buf.appendSlice("/kv");
    if (opts.prefix.len > 0) {
        try base_buf.appendByte('/');
        try base_buf.appendSlice(opts.prefix);
    }
    return try joinUrlPath(allocator, base_buf.items, key);
}

pub fn buildAzureCosmosUrl(allocator: std.mem.Allocator, opts: AzureCosmosOptions, key: []const u8): ![]u8 {
    let base_buf = OwnedBytes.init(allocator);
    if (opts.endpoint.len > 0) {
        try base_buf.appendSlice(opts.endpoint);
    } else {
        try validateRequiredOption(opts.account_name);
        try base_buf.appendSlice("https://");
        try base_buf.appendSlice(opts.account_name);
        try base_buf.appendSlice(".documents.azure.com:443");
    }
    try base_buf.appendSlice("/dbs/");
    try base_buf.appendSlice(opts.database_name);
    try base_buf.appendSlice("/colls/");
    try base_buf.appendSlice(opts.container_name);
    try base_buf.appendSlice("/docs");
    return try joinUrlPath(allocator, base_buf.items, key);
}

pub fn buildAzureKeyVaultUrl(allocator: std.mem.Allocator, opts: AzureKeyVaultOptions, key: []const u8): ![]u8 {
    let base_buf = OwnedBytes.init(allocator);
    if (opts.service_url.len > 0) {
        try base_buf.appendSlice(opts.service_url);
    } else {
        try validateRequiredOption(opts.vault_name);
        try base_buf.appendSlice("https://");
        try base_buf.appendSlice(opts.vault_name);
        try base_buf.appendSlice(".vault.azure.net");
    }
    try base_buf.appendSlice("/secrets");
    const secret_name = try sanitizeAzureKeyVaultName(allocator, key);
    defer { unsafe { allocator.free(secret_name); } }
    return try joinUrlPath(allocator, base_buf.items, secret_name);
}

pub fn buildAzureTableUrl(allocator: std.mem.Allocator, opts: AzureTableOptions, key: []const u8): ![]u8 {
    try validateRequiredOption(opts.account_name);
    const base = try std.fmt.allocPrint(
        allocator,
        "https://{s}.table.core.windows.net/{s}(PartitionKey='{s}',RowKey='{s}')",
        .{ opts.account_name, opts.table_name, opts.partition_key, key },
    );
    return base;
}

pub fn buildCloudflareCacheUrl(allocator: std.mem.Allocator, opts: CloudflareCacheOptions, key: []const u8): ![]u8 {
    let prefix = OwnedBytes.init(allocator);
    try prefix.appendSlice("https://unstorage.internal/");
    try prefix.appendSlice(opts.cache_name);
    if (opts.base.len > 0) {
        try prefix.appendByte('/');
        try prefix.appendSlice(opts.base);
    }
    return try joinUrlPath(allocator, prefix.items, key);
}

// ----------------------------------------------------------------------------
// Factory Functions for Remaining Builtin Drivers
// ----------------------------------------------------------------------------

pub fn azureAppConfigurationDriver(allocator: std.mem.Allocator, opts: AzureAppConfigOptions): !Driver {
    if (opts.endpoint.len == 0) try validateRequiredOption(opts.app_config_name);
    const target = if (opts.endpoint.len > 0) opts.endpoint else opts.app_config_name;
    const ad = try NamespacedAdapterDriver.create(allocator, "azure-app-configuration", opts.prefix, target, false, false, 0);
    return ad.driver();
}

pub fn azureCosmosDriver(allocator: std.mem.Allocator, opts: AzureCosmosOptions): !Driver {
    if (opts.endpoint.len == 0) try validateRequiredOption(opts.account_name);
    const target = if (opts.endpoint.len > 0) opts.endpoint else opts.account_name;
    const ad = try NamespacedAdapterDriver.create(allocator, "azure-cosmos", "", target, false, false, 0);
    return ad.driver();
}

pub fn azureKeyVaultDriver(allocator: std.mem.Allocator, opts: AzureKeyVaultOptions): !Driver {
    if (opts.service_url.len == 0) try validateRequiredOption(opts.vault_name);
    const target = if (opts.service_url.len > 0) opts.service_url else opts.vault_name;
    const ad = try NamespacedAdapterDriver.create(allocator, "azure-key-vault", "", target, false, false, 0);
    return ad.driver();
}

pub fn azureStorageTableDriver(allocator: std.mem.Allocator, opts: AzureTableOptions): !Driver {
    try validateRequiredOption(opts.account_name);
    const ad = try NamespacedAdapterDriver.create(allocator, "azure-storage-table", "", opts.table_name, false, false, 0);
    return ad.driver();
}

pub fn capacitorPreferencesDriver(allocator: std.mem.Allocator, opts: CapacitorPreferencesOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "capacitor-preferences", opts.base, "capacitor", false, false, 0);
    return ad.driver();
}

pub fn cloudflareCacheBindingDriver(allocator: std.mem.Allocator, opts: CloudflareCacheOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "cloudflare-cache-binding", opts.base, opts.cache_name, false, false, opts.ttl);
    return ad.driver();
}

pub fn denoKvDriver(allocator: std.mem.Allocator, opts: DenoKvOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "deno-kv", opts.base, opts.path, false, false, 0);
    return ad.driver();
}

pub fn denoKvNodeDriver(allocator: std.mem.Allocator, opts: DenoKvOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "deno-kv-node", opts.base, opts.path, false, false, 0);
    return ad.driver();
}

pub fn indexedDbDriver(allocator: std.mem.Allocator, opts: IndexedDbOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "indexedb", opts.base, opts.db_name, false, false, 0);
    return ad.driver();
}

pub fn uploadThingDriver(allocator: std.mem.Allocator, opts: UploadThingOptions): !Driver {
    try validateRequiredOption(opts.token);
    const ad = try NamespacedAdapterDriver.create(allocator, "uploadthing", opts.base, opts.acl, false, false, 0);
    return ad.driver();
}

pub fn vercelRuntimeCacheDriver(allocator: std.mem.Allocator, opts: VercelRuntimeCacheOptions): !Driver {
    const ad = try NamespacedAdapterDriver.create(allocator, "vercel-runtime-cache", opts.base, "vercel-runtime-cache", false, false, opts.ttl);
    return ad.driver();
}

pub fn createDriverByName(allocator: std.mem.Allocator, name: []const u8, base: []const u8): !Driver {
    if (strEq(name, "memory")) return try memoryDriver(allocator);
    if (strEq(name, "null")) return try nullDriver(allocator);
    if (strEq(name, "capacitorPreferences")) return try capacitorPreferencesDriver(allocator, CapacitorPreferencesOptions{ base: base });
    if (strEq(name, "cloudflareCacheBinding")) return try cloudflareCacheBindingDriver(allocator, CloudflareCacheOptions{ base: base });
    if (strEq(name, "denoKV")) return try denoKvDriver(allocator, DenoKvOptions{ base: base });
    if (strEq(name, "denoKVNode")) return try denoKvNodeDriver(allocator, DenoKvOptions{ base: base });
    if (strEq(name, "indexedb")) return try indexedDbDriver(allocator, IndexedDbOptions{ base: base });
    if (strEq(name, "vercelRuntimeCache")) return try vercelRuntimeCacheDriver(allocator, VercelRuntimeCacheOptions{ base: base });
    return StorageError.DriverUnavailable;
}
