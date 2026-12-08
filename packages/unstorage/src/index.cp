// Source: npm/unstorage@2.0.0-beta.0 (https://github.com/unjs/unstorage, MIT) | Upstream LOC: 3764 -> CP LOC: 3338 (88.7%)
const std = @import("std");

// ============================================================================
// Re-exports: Utilities & Core Types
// ============================================================================
export {
    StorageError,
    DriverFlags,
    WatchEventKind,
    WatchEvent,
    WatchCallback,
    StorageMeta,
    TransactionOptions,
    KeyValueEntry,
    OwnedKeyValue,
    freeOwnedKeyValues,
    freeKeyList,
    normalizeKey,
    normalizeBaseKey,
    joinKeys,
    hasDotSegment,
    filterKeyByBase,
    filterKeyByDepth,
    parentKey,
    leafKey,
    stripBasePrefix,
    isMetaKey,
    makeMetaKey,
    isPrimitiveString,
    stringifyValue,
    parseDestrSafe,
    isRawMimeType,
    formatDriverError,
    formatRequiredOptionError,
    validateRequiredOption,
    encodeKeyToFsPath,
    decodeFsPathToKey,
    sortKeyList,
} from "./utils.cp";

// ============================================================================
// Re-exports: Core Storage Drivers
// ============================================================================
export {
    DriverVTable,
    Driver,
    MemoryDriver,
    memoryDriver,
    NullDriver,
    nullDriver,
    FsDriverOptions,
    FsDriver,
    fsDriver,
    fsLiteDriver,
    LruDriverOptions,
    LruCacheDriver,
    lruCacheDriver,
    OVERLAY_REMOVED,
    OverlayDriver,
    overlayDriver,
    WebStorageOptions,
    localStorageDriver,
    sessionStorageDriver,
} from "./drivers_core.cp";

// ============================================================================
// Re-exports: Remote & Cloud Drivers
// ============================================================================
export {
    BuiltinDriverMeta,
    BUILTIN_DRIVERS,
    lookupBuiltinDriver,
    makePrefixedKey,
    stripPrefixedKey,
    joinUrlPath,
    HttpDriverOptions,
    S3DriverOptions,
    RedisDriverOptions,
    UpstashDriverOptions,
    GitHubDriverOptions,
    CloudflareKvHttpOptions,
    CloudflareBindingOptions,
    VercelBlobOptions,
    AzureBlobOptions,
    MongoDriverOptions,
    PlanetscaleDriverOptions,
    NetlifyBlobsOptions,
    Db0DriverOptions,
    buildHttpItemUrl,
    buildS3ObjectUrl,
    buildGitHubRawUrl,
    buildCloudflareKvUrl,
    buildAzureBlobUrl,
    NamespacedAdapterDriver,
    httpDriver,
    s3Driver,
    redisDriver,
    upstashDriver,
    githubDriver,
    cloudflareKvHttpDriver,
    cloudflareKvBindingDriver,
    cloudflareR2BindingDriver,
    vercelBlobDriver,
    azureBlobDriver,
    mongoDriver,
    planetscaleDriver,
    netlifyBlobsDriver,
    db0Driver,
} from "./drivers_cloud.cp";

// ============================================================================
// Re-exports: Extended Platform & Cloud Drivers
// ============================================================================
export {
    AzureAppConfigOptions,
    AzureCosmosOptions,
    AzureKeyVaultOptions,
    AzureTableOptions,
    CapacitorPreferencesOptions,
    CloudflareCacheOptions,
    DenoKvOptions,
    IndexedDbOptions,
    UploadThingOptions,
    VercelRuntimeCacheOptions,
    sanitizeAzureKeyVaultName,
    buildAzureAppConfigUrl,
    buildAzureCosmosUrl,
    buildAzureKeyVaultUrl,
    buildAzureTableUrl,
    buildCloudflareCacheUrl,
    azureAppConfigurationDriver,
    azureCosmosDriver,
    azureKeyVaultDriver,
    azureStorageTableDriver,
    capacitorPreferencesDriver,
    cloudflareCacheBindingDriver,
    denoKvDriver,
    denoKvNodeDriver,
    indexedDbDriver,
    uploadThingDriver,
    vercelRuntimeCacheDriver,
    createDriverByName,
} from "./drivers_extra.cp";

// ============================================================================
// Re-exports: Storage Engine, Prefixing & Snapshots
// ============================================================================
export {
    MountEntry,
    ResolvedMount,
    CreateStorageOptions,
    Storage,
    createStorage,
    PrefixedStorage,
    prefixStorage,
    snapshot,
    restoreSnapshot,
} from "./storage.cp";

// ============================================================================
// Re-exports: HTTP Storage Server Handler
// ============================================================================
export {
    RequestType,
    HttpHeader,
    StorageRequest,
    StorageResponse,
    AuthorizeContext,
    AuthorizeCallback,
    ResolvePathCallback,
    StorageServerOptions,
    HttpError,
    methodToRequestType,
    sanitizeStatus,
    sanitizeStatusText,
    requestPath,
    decodePath,
    buildErrorResponse,
    applyMetaHeaders,
    StorageHandler,
    createStorageHandler,
} from "./server.cp";

// ============================================================================
// Re-exports: Tracing & Instrumentation
// ============================================================================
export {
    TraceOperation,
    TraceRecord,
    TraceSubscriber,
    TracedStorage,
    withTracing,
} from "./tracing.cp";
