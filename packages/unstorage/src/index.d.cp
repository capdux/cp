// Type definitions for CP

export error StorageError { NotFound, InvalidKey, ReadOnly, MissingRequiredOption, DriverUnavailable, Unauthorized, MethodNotAllowed, BadRequest, IoError, SerializationError, OutOfMemory }

export class DriverFlags {
    max_depth: bool,
    ttl: bool,
    readonly: bool,
    watchable: bool,
}

export enum WatchEventKind {
    update,
    remove
}

export class WatchEvent {
    kind: WatchEventKind,
    key: &[]u8,
}

export class StorageMeta {
    atime: i64?,
    mtime: i64?,
    size: usize?,
    ttl: u64?,
    etag: (&[]u8)?,
    content_type: (&[]u8)?,
    native_meta: (&[]u8)?,
}

export class TransactionOptions {
    ttl: u64?,
    max_depth: usize?,
    remove_meta: bool,
}

export class KeyValueEntry {
    key: &[]u8,
    value: &[]u8,
}

export class OwnedKeyValue {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn freeOwnedKeyValues(allocator: std.mem.Allocator, items: []OwnedKeyValue);
export fn freeKeyList(allocator: std.mem.Allocator, keys: [][]u8);
export fn normalizeKey(allocator: std.mem.Allocator, raw_key: &[]u8): ![]u8;
export fn normalizeBaseKey(allocator: std.mem.Allocator, raw_base: &[]u8): ![]u8;
export fn joinKeys(allocator: std.mem.Allocator, parts: &[]&[]u8): ![]u8;
export fn hasDotSegment(key: &[]u8): bool;
export fn filterKeyByBase(key: &[]u8, base: &[]u8): bool;
export fn filterKeyByDepth(key: &[]u8, max_depth: usize?): bool;
export fn parentKey(key: &[]u8): &[]u8;
export fn leafKey(key: &[]u8): &[]u8;
export fn stripBasePrefix(key: &[]u8, base: &[]u8): &[]u8;
export fn isMetaKey(key: &[]u8): bool;
export fn makeMetaKey(allocator: std.mem.Allocator, key: &[]u8): ![]u8;
export fn isPrimitiveString(val: &[]u8): bool;
export fn stringifyValue(allocator: std.mem.Allocator, val: &[]u8): ![]u8;
export fn parseDestrSafe(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn isRawMimeType(content_type: &[]u8): bool;
export fn formatDriverError(allocator: std.mem.Allocator, driver_name: &[]u8, message: &[]u8): ![]u8;
export fn formatRequiredOptionError(allocator: std.mem.Allocator, driver_name: &[]u8, option_name: &[]u8): ![]u8;
export fn validateRequiredOption(val: &[]u8): !void;
export fn encodeKeyToFsPath(allocator: std.mem.Allocator, base_dir: &[]u8, key: &[]u8): ![]u8;
export fn decodeFsPathToKey(allocator: std.mem.Allocator, base_dir: &[]u8, full_path: &[]u8): ![]u8;
export fn sortKeyList(keys: [][]u8);
export class DriverVTable {
    hasItem: (&mut anyopaque, std.mem.Allocator, &[]u8, TransactionOptions) => bool ! AnyErr,
    getItem: (&mut anyopaque, std.mem.Allocator, &[]u8, TransactionOptions) => ([]u8)? ! AnyErr,
    setItem: (&mut anyopaque, std.mem.Allocator, &[]u8, &[]u8, TransactionOptions) => void ! AnyErr,
    removeItem: (&mut anyopaque, std.mem.Allocator, &[]u8, TransactionOptions) => void ! AnyErr,
    getKeys: (&mut anyopaque, std.mem.Allocator, &[]u8, TransactionOptions) => [][]u8 ! AnyErr,
    getMeta: (&mut anyopaque, std.mem.Allocator, &[]u8, TransactionOptions) => StorageMeta? ! AnyErr,
    clear: (&mut anyopaque, std.mem.Allocator, &[]u8) => void ! AnyErr,
    dispose: (&mut anyopaque, std.mem.Allocator) => void,
}

export class Driver {
    name: &[]u8,
    flags: DriverFlags,
    ctx: &mut anyopaque,
    vtable: &DriverVTable,
    fn hasItem(allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !bool;
    fn getItem(allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn setItem(allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn removeItem(allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !void;
    fn getKeys(allocator: std.mem.Allocator, base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn getMeta(allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !StorageMeta?;
    fn clear(allocator: std.mem.Allocator, base: &[]u8): !void;
    fn dispose(allocator: std.mem.Allocator);
}

export class MemoryDriver {
    data: std.StringHashMap(MemRecord),
    clock: i64,
    fn create(allocator: std.mem.Allocator): !&mut MemoryDriver;
    fn driver(_: auto): Driver;
    fn asSelf(ctx: &mut anyopaque): &mut MemoryDriver;
    fn vHasItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !bool;
    fn vGetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn vSetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn vRemoveItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !void;
    fn vGetKeys(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn vGetMeta(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !StorageMeta?;
    fn vClear(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8): !void;
    fn vDispose(ctx: &mut anyopaque, allocator: std.mem.Allocator);
}

export fn memoryDriver(allocator: std.mem.Allocator): !Driver;
export class NullDriver {
    dummy: u8,
    fn create(allocator: std.mem.Allocator): !&mut NullDriver;
    fn driver(_: auto): Driver;
    fn vHasItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !bool;
    fn vGetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn vSetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn vRemoveItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !void;
    fn vGetKeys(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn vGetMeta(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !StorageMeta?;
    fn vClear(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8): !void;
    fn vDispose(ctx: &mut anyopaque, allocator: std.mem.Allocator);
}

export fn nullDriver(allocator: std.mem.Allocator): !Driver;
export class FsDriverOptions {
    base: &[]u8,
    readonly: bool,
    no_clear: bool,
}

export class FsDriver {
    base: []u8,
    readonly: bool,
    no_clear: bool,
    fn create(allocator: std.mem.Allocator, opts: FsDriverOptions): !&mut FsDriver;
    fn driver(_: auto): Driver;
    fn asSelf(ctx: &mut anyopaque): &mut FsDriver;
    fn vHasItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !bool;
    fn vGetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn vSetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn vRemoveItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !void;
    fn vGetKeys(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn vGetMeta(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !StorageMeta?;
    fn vClear(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8): !void;
    fn vDispose(ctx: &mut anyopaque, allocator: std.mem.Allocator);
}

export fn fsDriver(allocator: std.mem.Allocator, opts: FsDriverOptions): !Driver;
export fn fsLiteDriver(allocator: std.mem.Allocator, opts: FsDriverOptions): !Driver;
export class LruDriverOptions {
    max: usize,
    max_size: usize,
    ttl: u64,
}

export class LruCacheDriver {
    entries: std.ArrayList(LruEntry),
    max: usize,
    max_size: usize,
    default_ttl: u64,
    total_bytes: usize,
    tick: u64,
    fn create(allocator: std.mem.Allocator, opts: LruDriverOptions): !&mut LruCacheDriver;
    fn driver(_: auto): Driver;
    fn asSelf(ctx: &mut anyopaque): &mut LruCacheDriver;
    fn findIdx(drv: &mut LruCacheDriver, key: &[]u8): usize?;
    fn evictOne(drv: &mut LruCacheDriver, allocator: std.mem.Allocator);
    fn vHasItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !bool;
    fn vGetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn vSetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn vRemoveItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !void;
    fn vGetKeys(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn vGetMeta(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !StorageMeta?;
    fn vClear(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8): !void;
    fn vDispose(ctx: &mut anyopaque, allocator: std.mem.Allocator);
}

export fn lruCacheDriver(allocator: std.mem.Allocator, opts: LruDriverOptions): !Driver;
export class OverlayDriver {
    layers: []Driver,
    fn create(allocator: std.mem.Allocator, layers: &[]Driver): !&mut OverlayDriver;
    fn driver(_: auto): Driver;
    fn asSelf(ctx: &mut anyopaque): &mut OverlayDriver;
    fn vHasItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !bool;
    fn vGetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn vSetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn vRemoveItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !void;
    fn vGetKeys(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn vGetMeta(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !StorageMeta?;
    fn vClear(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8): !void;
    fn vDispose(ctx: &mut anyopaque, allocator: std.mem.Allocator);
}

export fn overlayDriver(allocator: std.mem.Allocator, layers: &[]Driver): !Driver;
export class WebStorageOptions {
    base: &[]u8,
    session: bool,
}

export fn localStorageDriver(allocator: std.mem.Allocator, opts: WebStorageOptions): !Driver;
export fn sessionStorageDriver(allocator: std.mem.Allocator, opts: WebStorageOptions): !Driver;
export class BuiltinDriverMeta {
    name: &[]u8,
    subpath: &[]u8,
    peer_deps: &[]u8,
}

export fn lookupBuiltinDriver(name: &[]u8): BuiltinDriverMeta?;
export fn makePrefixedKey(allocator: std.mem.Allocator, base: &[]u8, key: &[]u8): ![]u8;
export fn stripPrefixedKey(allocator: std.mem.Allocator, base: &[]u8, full: &[]u8): ![]u8;
export fn joinUrlPath(allocator: std.mem.Allocator, base_url: &[]u8, key: &[]u8): ![]u8;
export class HttpDriverOptions {
    base: &[]u8,
    auth_header: (&[]u8)?,
    timeout_ms: u32,
}

export class S3DriverOptions {
    bucket: &[]u8,
    region: &[]u8,
    endpoint: &[]u8,
    access_key_id: &[]u8,
    secret_access_key: &[]u8,
    base: &[]u8,
}

export class RedisDriverOptions {
    url: &[]u8,
    base: &[]u8,
    ttl: u64,
    db: u32,
    scan_count: usize,
    no_clear: bool,
}

export class UpstashDriverOptions {
    url: &[]u8,
    token: &[]u8,
    base: &[]u8,
    ttl: u64,
    read_only: bool,
}

export class GitHubDriverOptions {
    repo: &[]u8,
    branch: &[]u8,
    dir: &[]u8,
    token: (&[]u8)?,
    api_url: &[]u8,
    raw_url: &[]u8,
    ttl: u64,
}

export class CloudflareKvHttpOptions {
    account_id: &[]u8,
    namespace_id: &[]u8,
    api_token: &[]u8,
    api_url: &[]u8,
    base: &[]u8,
}

export class CloudflareBindingOptions {
    binding: &[]u8,
    base: &[]u8,
}

export class VercelBlobOptions {
    access: &[]u8,
    base: &[]u8,
    token: &[]u8,
}

export class AzureBlobOptions {
    account_name: &[]u8,
    container_name: &[]u8,
    sas_key: (&[]u8)?,
    connection_string: (&[]u8)?,
}

export class MongoDriverOptions {
    connection_string: &[]u8,
    database_name: &[]u8,
    collection_name: &[]u8,
}

export class PlanetscaleDriverOptions {
    url: &[]u8,
    table: &[]u8,
    boost_cache: bool,
}

export class NetlifyBlobsOptions {
    name: &[]u8,
    site_id: (&[]u8)?,
    token: (&[]u8)?,
}

export class Db0DriverOptions {
    table_name: &[]u8,
    base: &[]u8,
}

export fn buildHttpItemUrl(allocator: std.mem.Allocator, opts: HttpDriverOptions, key: &[]u8): ![]u8;
export fn buildS3ObjectUrl(allocator: std.mem.Allocator, opts: S3DriverOptions, key: &[]u8): ![]u8;
export fn buildGitHubRawUrl(allocator: std.mem.Allocator, opts: GitHubDriverOptions, key: &[]u8): ![]u8;
export fn buildCloudflareKvUrl(allocator: std.mem.Allocator, opts: CloudflareKvHttpOptions, key: &[]u8): ![]u8;
export fn buildAzureBlobUrl(allocator: std.mem.Allocator, opts: AzureBlobOptions, key: &[]u8): ![]u8;
export class NamespacedAdapterDriver {
    driver_name: &[]u8,
    base_prefix: []u8,
    endpoint_url: []u8,
    readonly: bool,
    no_clear: bool,
    default_ttl: u64,
    store: &mut MemoryDriver,
    fn create(allocator: std.mem.Allocator, driver_name: &[]u8, base_prefix: &[]u8, endpoint_url: &[]u8, readonly: bool, no_clear: bool, default_ttl: u64): !&mut NamespacedAdapterDriver;
    fn driver(_: auto): Driver;
    fn asSelf(ctx: &mut anyopaque): &mut NamespacedAdapterDriver;
    fn vHasItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !bool;
    fn vGetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn vSetItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn vRemoveItem(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !void;
    fn vGetKeys(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn vGetMeta(ctx: &mut anyopaque, allocator: std.mem.Allocator, key: &[]u8, opts: TransactionOptions): !StorageMeta?;
    fn vClear(ctx: &mut anyopaque, allocator: std.mem.Allocator, base: &[]u8): !void;
    fn vDispose(ctx: &mut anyopaque, allocator: std.mem.Allocator);
}

export fn httpDriver(allocator: std.mem.Allocator, opts: HttpDriverOptions): !Driver;
export fn s3Driver(allocator: std.mem.Allocator, opts: S3DriverOptions): !Driver;
export fn redisDriver(allocator: std.mem.Allocator, opts: RedisDriverOptions): !Driver;
export fn upstashDriver(allocator: std.mem.Allocator, opts: UpstashDriverOptions): !Driver;
export fn githubDriver(allocator: std.mem.Allocator, opts: GitHubDriverOptions): !Driver;
export fn cloudflareKvHttpDriver(allocator: std.mem.Allocator, opts: CloudflareKvHttpOptions): !Driver;
export fn cloudflareKvBindingDriver(allocator: std.mem.Allocator, opts: CloudflareBindingOptions): !Driver;
export fn cloudflareR2BindingDriver(allocator: std.mem.Allocator, opts: CloudflareBindingOptions): !Driver;
export fn vercelBlobDriver(allocator: std.mem.Allocator, opts: VercelBlobOptions): !Driver;
export fn azureBlobDriver(allocator: std.mem.Allocator, opts: AzureBlobOptions): !Driver;
export fn mongoDriver(allocator: std.mem.Allocator, opts: MongoDriverOptions): !Driver;
export fn planetscaleDriver(allocator: std.mem.Allocator, opts: PlanetscaleDriverOptions): !Driver;
export fn netlifyBlobsDriver(allocator: std.mem.Allocator, opts: NetlifyBlobsOptions): !Driver;
export fn db0Driver(allocator: std.mem.Allocator, opts: Db0DriverOptions): !Driver;
export class AzureAppConfigOptions {
    app_config_name: &[]u8,
    endpoint: &[]u8,
    prefix: &[]u8,
    label: &[]u8,
}

export class AzureCosmosOptions {
    endpoint: &[]u8,
    account_name: &[]u8,
    database_name: &[]u8,
    container_name: &[]u8,
}

export class AzureKeyVaultOptions {
    vault_name: &[]u8,
    service_url: &[]u8,
    page_size: usize,
}

export class AzureTableOptions {
    account_name: &[]u8,
    table_name: &[]u8,
    partition_key: &[]u8,
    page_size: usize,
}

export class CapacitorPreferencesOptions {
    base: &[]u8,
}

export class CloudflareCacheOptions {
    base: &[]u8,
    cache_name: &[]u8,
    ttl: u64,
}

export class DenoKvOptions {
    base: &[]u8,
    path: &[]u8,
}

export class IndexedDbOptions {
    base: &[]u8,
    db_name: &[]u8,
    store_name: &[]u8,
}

export class UploadThingOptions {
    token: &[]u8,
    base: &[]u8,
    acl: &[]u8,
}

export class VercelRuntimeCacheOptions {
    base: &[]u8,
    ttl: u64,
    tags: &[]&[]u8,
}

export fn sanitizeAzureKeyVaultName(allocator: std.mem.Allocator, raw_key: &[]u8): ![]u8;
export fn buildAzureAppConfigUrl(allocator: std.mem.Allocator, opts: AzureAppConfigOptions, key: &[]u8): ![]u8;
export fn buildAzureCosmosUrl(allocator: std.mem.Allocator, opts: AzureCosmosOptions, key: &[]u8): ![]u8;
export fn buildAzureKeyVaultUrl(allocator: std.mem.Allocator, opts: AzureKeyVaultOptions, key: &[]u8): ![]u8;
export fn buildAzureTableUrl(allocator: std.mem.Allocator, opts: AzureTableOptions, key: &[]u8): ![]u8;
export fn buildCloudflareCacheUrl(allocator: std.mem.Allocator, opts: CloudflareCacheOptions, key: &[]u8): ![]u8;
export fn azureAppConfigurationDriver(allocator: std.mem.Allocator, opts: AzureAppConfigOptions): !Driver;
export fn azureCosmosDriver(allocator: std.mem.Allocator, opts: AzureCosmosOptions): !Driver;
export fn azureKeyVaultDriver(allocator: std.mem.Allocator, opts: AzureKeyVaultOptions): !Driver;
export fn azureStorageTableDriver(allocator: std.mem.Allocator, opts: AzureTableOptions): !Driver;
export fn capacitorPreferencesDriver(allocator: std.mem.Allocator, opts: CapacitorPreferencesOptions): !Driver;
export fn cloudflareCacheBindingDriver(allocator: std.mem.Allocator, opts: CloudflareCacheOptions): !Driver;
export fn denoKvDriver(allocator: std.mem.Allocator, opts: DenoKvOptions): !Driver;
export fn denoKvNodeDriver(allocator: std.mem.Allocator, opts: DenoKvOptions): !Driver;
export fn indexedDbDriver(allocator: std.mem.Allocator, opts: IndexedDbOptions): !Driver;
export fn uploadThingDriver(allocator: std.mem.Allocator, opts: UploadThingOptions): !Driver;
export fn vercelRuntimeCacheDriver(allocator: std.mem.Allocator, opts: VercelRuntimeCacheOptions): !Driver;
export fn createDriverByName(allocator: std.mem.Allocator, name: &[]u8, base: &[]u8): !Driver;
export class MountEntry {
    base: []u8,
    driver: Driver,
}

export class ResolvedMount {
    base: &[]u8,
    driver: Driver,
    relative_key: &[]u8,
}

export class CreateStorageOptions {
    driver: Driver?,
}

export class Storage {
    mounts: std.ArrayList(MountEntry),
    watchers: std.ArrayList(WatchCallback),
    meta_store: std.StringHashMap(StorageMeta),
    fn init(allocator: std.mem.Allocator, options: CreateStorageOptions): !Storage;
    fn dispose(_: auto, allocator: std.mem.Allocator);
    fn sortMountsBySpecificity(_: auto);
    fn mount(_: auto, allocator: std.mem.Allocator, raw_base: &[]u8, driver: Driver): !void;
    fn unmount(_: auto, allocator: std.mem.Allocator, raw_base: &[]u8, dispose_driver: bool): !bool;
    fn getMount(norm_key: &[]u8): ResolvedMount;
    fn getMountCount(): usize;
    fn watch(_: auto, allocator: std.mem.Allocator, callback: WatchCallback): !usize;
    fn unwatchAll(_: auto);
    fn notifyWatchers(kind: WatchEventKind, key: &[]u8);
    fn hasItem(allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !bool;
    fn has(allocator: std.mem.Allocator, raw_key: &[]u8): !bool;
    fn getItem(allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn get(allocator: std.mem.Allocator, raw_key: &[]u8): !([]u8)?;
    fn getItemRaw(allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn getItems(allocator: std.mem.Allocator, raw_keys: &[]&[]u8, opts: TransactionOptions): ![]OwnedKeyValue;
    fn setItem(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn set(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, value: &[]u8): !void;
    fn setItemRaw(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn setItems(_: auto, allocator: std.mem.Allocator, items: &[]KeyValueEntry, opts: TransactionOptions): !void;
    fn removeItem(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !void;
    fn del(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8): !void;
    fn getMeta(allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !StorageMeta;
    fn setMeta(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, meta: StorageMeta): !void;
    fn removeMeta(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8): !void;
    fn getKeys(allocator: std.mem.Allocator, raw_base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn keys(allocator: std.mem.Allocator, raw_base: &[]u8): ![][]u8;
    fn clear(_: auto, allocator: std.mem.Allocator, raw_base: &[]u8): !void;
}

export fn createStorage(allocator: std.mem.Allocator, options: CreateStorageOptions): !Storage;
export class PrefixedStorage {
    storage: &mut Storage,
    base: []u8,
    fn init(allocator: std.mem.Allocator, storage: &mut Storage, raw_base: &[]u8): !PrefixedStorage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn prefixedKey(allocator: std.mem.Allocator, key: &[]u8): ![]u8;
    fn hasItem(allocator: std.mem.Allocator, key: &[]u8): !bool;
    fn getItem(allocator: std.mem.Allocator, key: &[]u8): !([]u8)?;
    fn setItem(allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn removeItem(allocator: std.mem.Allocator, key: &[]u8): !void;
    fn getKeys(allocator: std.mem.Allocator, sub_base: &[]u8): ![][]u8;
    fn clear(allocator: std.mem.Allocator, sub_base: &[]u8): !void;
}

export fn prefixStorage(allocator: std.mem.Allocator, storage: &mut Storage, base: &[]u8): !PrefixedStorage;
export fn snapshot(allocator: std.mem.Allocator, storage: &mut Storage, base: &[]u8): ![]OwnedKeyValue;
export fn restoreSnapshot(allocator: std.mem.Allocator, storage: &mut Storage, data: &[]OwnedKeyValue, base: &[]u8): !usize;
export enum RequestType {
    read,
    write
}

export class HttpHeader {
    name: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class StorageRequest {
    method: &[]u8,
    url: &[]u8,
    headers: &[]HttpHeader,
    body: &[]u8,
    fn getHeader(name: &[]u8): (&[]u8)?;
}

export class StorageResponse {
    status: u16,
    status_text: []u8,
    body: []u8,
    headers: std.ArrayList(HttpHeader),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn setHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
}

export class AuthorizeContext {
    req_type: RequestType,
    key: &[]u8,
    method: &[]u8,
    url: &[]u8,
}

export class StorageServerOptions {
    authorize: AuthorizeCallback?,
    resolve_path: ResolvePathCallback?,
}

export class HttpError {
    status: u16,
    status_text: &[]u8,
    message: &[]u8,
}

export fn methodToRequestType(method: &[]u8): RequestType?;
export fn sanitizeStatus(status: u16): u16;
export fn sanitizeStatusText(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn requestPath(url: &[]u8): &[]u8;
export fn decodePath(allocator: std.mem.Allocator, raw_path: &[]u8): ![]u8;
export fn buildErrorResponse(allocator: std.mem.Allocator, status: u16, status_text: &[]u8, message: &[]u8): !StorageResponse;
export fn applyMetaHeaders(allocator: std.mem.Allocator, resp: &mut StorageResponse, meta: StorageMeta): !void;
export class StorageHandler {
    storage: &mut Storage,
    options: StorageServerOptions,
    fn handle(_: auto, allocator: std.mem.Allocator, req: StorageRequest): !StorageResponse;
}

export fn createStorageHandler(storage: &mut Storage, options: StorageServerOptions): StorageHandler;
export enum TraceOperation {
    getItem,
    getMeta,
    setItem,
    removeItem,
    getKeys,
    clear,
    hasItem,
    setItems,
    getItems,
    getItemRaw,
    setItemRaw
}

export class TraceRecord {
    channel: &[]u8,
    operation: TraceOperation,
    key: []u8,
    is_meta: bool,
    mount_base: &[]u8,
    driver_name: &[]u8,
    succeeded: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TracedStorage {
    storage: &mut Storage,
    traced: bool,
    records: std.ArrayList(TraceRecord),
    subscribers: std.ArrayList(TraceSubscriber),
    fn init(storage: &mut Storage): TracedStorage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn subscribe(_: auto, allocator: std.mem.Allocator, cb: TraceSubscriber): !void;
    fn recordCount(): usize;
    fn clearRecords(_: auto, allocator: std.mem.Allocator);
    fn emit(_: auto, allocator: std.mem.Allocator, op: TraceOperation, raw_key: &[]u8, succeeded: bool): !void;
    fn hasItem(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !bool;
    fn has(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8): !bool;
    fn getItem(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn get(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8): !([]u8)?;
    fn getItemRaw(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !([]u8)?;
    fn getItems(_: auto, allocator: std.mem.Allocator, raw_keys: &[]&[]u8, opts: TransactionOptions): ![]OwnedKeyValue;
    fn getMeta(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !StorageMeta;
    fn setItem(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn set(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, value: &[]u8): !void;
    fn setItemRaw(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, value: &[]u8, opts: TransactionOptions): !void;
    fn setItems(_: auto, allocator: std.mem.Allocator, items: &[]KeyValueEntry, opts: TransactionOptions): !void;
    fn removeItem(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8, opts: TransactionOptions): !void;
    fn del(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8): !void;
    fn remove(_: auto, allocator: std.mem.Allocator, raw_key: &[]u8): !void;
    fn getKeys(_: auto, allocator: std.mem.Allocator, raw_base: &[]u8, opts: TransactionOptions): ![][]u8;
    fn keys(_: auto, allocator: std.mem.Allocator, raw_base: &[]u8): ![][]u8;
    fn clear(_: auto, allocator: std.mem.Allocator, raw_base: &[]u8): !void;
}

export fn withTracing(storage: &mut Storage): TracedStorage;
