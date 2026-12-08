const std = @import("std");
import { strEq } from "cap:ascii";
import {
    StorageError,
    StorageMeta,
    TransactionOptions,
    KeyValueEntry,
    WatchEventKind,
    freeKeyList,
    freeOwnedKeyValues,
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
    memoryDriver,
    nullDriver,
    LruDriverOptions,
    lruCacheDriver,
    overlayDriver,
    WebStorageOptions,
    localStorageDriver,
    sessionStorageDriver,
    BUILTIN_DRIVERS,
    lookupBuiltinDriver,
    S3DriverOptions,
    buildS3ObjectUrl,
    GitHubDriverOptions,
    buildGitHubRawUrl,
    CloudflareKvHttpOptions,
    buildCloudflareKvUrl,
    AzureBlobOptions,
    buildAzureBlobUrl,
    RedisDriverOptions,
    redisDriver,
    AzureAppConfigOptions,
    buildAzureAppConfigUrl,
    AzureKeyVaultOptions,
    sanitizeAzureKeyVaultName,
    buildAzureKeyVaultUrl,
    AzureTableOptions,
    buildAzureTableUrl,
    CloudflareCacheOptions,
    buildCloudflareCacheUrl,
    DenoKvOptions,
    denoKvDriver,
    createDriverByName,
    CreateStorageOptions,
    createStorage,
    prefixStorage,
    snapshot,
    restoreSnapshot,
    HttpHeader,
    StorageRequest,
    AuthorizeContext,
    StorageServerOptions,
    createStorageHandler,
    withTracing,
} from "unstorage";

let watch_updates: usize = 0;
let watch_removes: usize = 0;

fn onWatchEvent(kind: WatchEventKind, key: []const u8) {
    * = key;
    if (kind == .update) {
        watch_updates += 1;
    } else {
        watch_removes += 1;
    }
}

fn denyWriteAuth(ctx: AuthorizeContext): !void {
    if (ctx.req_type == .write) return StorageError.Unauthorized;
}

fn testUtils(alloc: std.mem.Allocator): !void {
    const k1 = try normalizeKey(alloc, "/foo/bar//baz/");
    defer alloc.free(k1);
    std.debug.assert(strEq(k1, "foo:bar:baz"));

    const b1 = try normalizeBaseKey(alloc, "cache/v1");
    defer alloc.free(b1);
    std.debug.assert(strEq(b1, "cache:v1:"));

    const joined = try joinKeys(alloc, &.{ "app", "users/1", "profile" });
    defer alloc.free(joined);
    std.debug.assert(strEq(joined, "app:users:1:profile"));

    std.debug.assert(hasDotSegment("a:..:b"));
    std.debug.assert(!hasDotSegment("a:b:c"));
    std.debug.assert(filterKeyByBase("cache:a:b", "cache:"));
    std.debug.assert(!filterKeyByBase("other:a", "cache:"));
    std.debug.assert(filterKeyByDepth("a:b:c", 2));
    std.debug.assert(!filterKeyByDepth("a:b:c:d", 2));
    std.debug.assert(strEq(parentKey("a:b:c"), "a:b"));
    std.debug.assert(strEq(leafKey("a:b:c"), "c"));
    std.debug.assert(strEq(stripBasePrefix("cache:x:y", "cache:"), "x:y"));

    const mk = try makeMetaKey(alloc, "a:b");
    defer alloc.free(mk);
    std.debug.assert(isMetaKey(mk));
    std.debug.assert(strEq(mk, "a:b$"));
}

fn testStorageAndMounts(alloc: std.mem.Allocator): !void {
    let storage = try createStorage(alloc, CreateStorageOptions{});
    defer storage.dispose(alloc);

    const lru = try lruCacheDriver(alloc, LruDriverOptions{ max: 2 });
    try storage.mount(alloc, "cache", lru);
    const null_drv = try nullDriver(alloc);
    try storage.mount(alloc, "discard", null_drv);
    std.debug.assert(storage.getMountCount() == 3);

    * = try storage.watch(alloc, onWatchEvent);

    try storage.set(alloc, "app/name", "unstorage-cp");
    try storage.set(alloc, "app/version", "2.0.0");
    try storage.set(alloc, "cache/k1", "v1");
    try storage.set(alloc, "cache/k2", "v2");
    try storage.set(alloc, "cache/k3", "v3"); // evicts k1 in LRU(max=2)
    try storage.set(alloc, "discard/x", "ignored");

    std.debug.assert(watch_updates == 6);

    const name = (try storage.get(alloc, "app:name")).?;
    defer alloc.free(name);
    std.debug.assert(strEq(name, "unstorage-cp"));

    std.debug.assert(!(try storage.has(alloc, "cache:k1")));
    std.debug.assert(try storage.has(alloc, "cache:k2"));
    std.debug.assert(try storage.has(alloc, "cache:k3"));
    std.debug.assert(!(try storage.has(alloc, "discard:x")));

    // Batch setItems / getItems
    try storage.setItems(alloc, &.{
        KeyValueEntry{ key: "batch:a", value: "1" },
        KeyValueEntry{ key: "batch:b", value: "2" },
    }, TransactionOptions{});
    const batch = try storage.getItems(alloc, &.{ "batch:a", "batch:b", "batch:missing" }, TransactionOptions{});
    defer freeOwnedKeyValues(alloc, batch);
    std.debug.assert(batch.len == 2);

    // Metadata
    try storage.setMeta(alloc, "app:name", StorageMeta{ ttl: 120, etag: "\"v1\"" });
    const meta = try storage.getMeta(alloc, "app:name", TransactionOptions{});
    std.debug.assert(meta.ttl.? == 120);
    std.debug.assert(strEq(meta.etag.?, "\"v1\""));

    // PrefixedStorage
    let app_store = try prefixStorage(alloc, &storage, "app");
    defer app_store.deinit(alloc);
    const ver = (try app_store.getItem(alloc, "version")).?;
    defer alloc.free(ver);
    std.debug.assert(strEq(ver, "2.0.0"));

    // Snapshot & restoreSnapshot
    const snap = try snapshot(alloc, &storage, "batch");
    defer freeOwnedKeyValues(alloc, snap);
    std.debug.assert(snap.len == 2);

    let storage2 = try createStorage(alloc, CreateStorageOptions{});
    defer storage2.dispose(alloc);
    const restored = try restoreSnapshot(alloc, &storage2, snap, "restored");
    std.debug.assert(restored == 2);
    const ra = (try storage2.get(alloc, "restored:batch:a")).?;
    defer alloc.free(ra);
    std.debug.assert(strEq(ra, "1"));

    // Delete & watch remove
    try storage.del(alloc, "app:version");
    std.debug.assert(watch_removes == 1);
    std.debug.assert(!(try storage.has(alloc, "app:version")));

    // Unmount
    std.debug.assert(try storage.unmount(alloc, "discard", true));
    std.debug.assert(storage.getMountCount() == 2);
}

fn testOverlayAndDrivers(alloc: std.mem.Allocator): !void {
    const top = try memoryDriver(alloc);
    const base = try memoryDriver(alloc);
    try base.setItem(alloc, "k1", "base1", TransactionOptions{});
    try base.setItem(alloc, "k2", "base2", TransactionOptions{});
    try top.setItem(alloc, "k1", "top1", TransactionOptions{});

    const ov = try overlayDriver(alloc, &.{ top, base });
    defer ov.dispose(alloc);

    const v1 = (try ov.getItem(alloc, "k1", TransactionOptions{})).?;
    defer alloc.free(v1);
    std.debug.assert(strEq(v1, "top1"));

    const v2 = (try ov.getItem(alloc, "k2", TransactionOptions{})).?;
    defer alloc.free(v2);
    std.debug.assert(strEq(v2, "base2"));

    // Tombstone removal masks lower layer
    try ov.removeItem(alloc, "k2", TransactionOptions{});
    std.debug.assert(!(try ov.hasItem(alloc, "k2", TransactionOptions{})));

    // Builtin drivers metadata & URL builders
    std.debug.assert(BUILTIN_DRIVERS.len == 33);
    const meta = lookupBuiltinDriver("redis").?;
    std.debug.assert(strEq(meta.subpath, "unstorage/drivers/redis"));

    const s3_url = try buildS3ObjectUrl(alloc, S3DriverOptions{ bucket: "my-bucket", region: "us-west-2", base: "assets" }, "img:logo.png");
    defer alloc.free(s3_url);
    std.debug.assert(strEq(s3_url, "https://my-bucket.s3.us-west-2.amazonaws.com/assets/img/logo.png"));

    const gh_url = try buildGitHubRawUrl(alloc, GitHubDriverOptions{ repo: "unjs/unstorage", branch: "main", dir: "src" }, "index.ts");
    defer alloc.free(gh_url);
    std.debug.assert(strEq(gh_url, "https://raw.githubusercontent.com/unjs/unstorage/main/src/index.ts"));

    const cf_url = try buildCloudflareKvUrl(alloc, CloudflareKvHttpOptions{ account_id: "acc1", namespace_id: "ns1" }, "foo:bar");
    defer alloc.free(cf_url);
    std.debug.assert(strEq(cf_url, "https://api.cloudflare.com/client/v4/accounts/acc1/storage/kv/namespaces/ns1/values/foo:bar"));

    const az_blob = try buildAzureBlobUrl(alloc, AzureBlobOptions{ account_name: "acct", container_name: "c1" }, "a:b");
    defer alloc.free(az_blob);
    std.debug.assert(strEq(az_blob, "https://acct.blob.core.windows.net/c1/a/b"));

    const kv_name = try sanitizeAzureKeyVaultName(alloc, "db:prod_secret/1");
    defer alloc.free(kv_name);
    std.debug.assert(strEq(kv_name, "db-prod-secret-1"));

    const kv_url = try buildAzureKeyVaultUrl(alloc, AzureKeyVaultOptions{ vault_name: "myvault" }, "api:token");
    defer alloc.free(kv_url);
    std.debug.assert(strEq(kv_url, "https://myvault.vault.azure.net/secrets/api-token"));

    const appcfg_url = try buildAzureAppConfigUrl(alloc, AzureAppConfigOptions{ app_config_name: "mycfg", prefix: "prod" }, "db:host");
    defer alloc.free(appcfg_url);
    std.debug.assert(strEq(appcfg_url, "https://mycfg.azconfig.io/kv/prod/db/host"));

    const tbl_url = try buildAzureTableUrl(alloc, AzureTableOptions{ account_name: "myacct" }, "row1");
    defer alloc.free(tbl_url);
    std.debug.assert(strEq(tbl_url, "https://myacct.table.core.windows.net/unstorage(PartitionKey='unstorage',RowKey='row1')"));

    const cache_url = try buildCloudflareCacheUrl(alloc, CloudflareCacheOptions{ cache_name: "edge", base: "v1" }, "item:1");
    defer alloc.free(cache_url);
    std.debug.assert(strEq(cache_url, "https://unstorage.internal/edge/v1/item/1"));

    // Driver factories
    const r_drv = try redisDriver(alloc, RedisDriverOptions{ base: "ns" });
    defer r_drv.dispose(alloc);
    try r_drv.setItem(alloc, "hello", "world", TransactionOptions{});
    const rv = (try r_drv.getItem(alloc, "hello", TransactionOptions{})).?;
    defer alloc.free(rv);
    std.debug.assert(strEq(rv, "world"));

    const d_drv = try denoKvDriver(alloc, DenoKvOptions{ base: "dkv" });
    defer d_drv.dispose(alloc);
    try d_drv.setItem(alloc, "x", "42", TransactionOptions{});
    std.debug.assert(try d_drv.hasItem(alloc, "x", TransactionOptions{}));

    const ls_drv = try localStorageDriver(alloc, WebStorageOptions{ base: "ls" });
    defer ls_drv.dispose(alloc);
    const ss_drv = try sessionStorageDriver(alloc, WebStorageOptions{ base: "ss" });
    defer ss_drv.dispose(alloc);
    const by_name = try createDriverByName(alloc, "vercelRuntimeCache", "vrc");
    defer by_name.dispose(alloc);
    try by_name.setItem(alloc, "k", "v", TransactionOptions{});
    std.debug.assert(try by_name.hasItem(alloc, "k", TransactionOptions{}));
}

fn testServerAndTracing(alloc: std.mem.Allocator): !void {
    let storage = try createStorage(alloc, CreateStorageOptions{});
    defer storage.dispose(alloc);

    let handler = createStorageHandler(&storage, StorageServerOptions{});

    // PUT item
    let put_resp = try handler.handle(alloc, StorageRequest{
        method: "PUT",
        url: "http://localhost/users/alice",
        body: "hello-alice",
    });
    defer put_resp.deinit(alloc);
    std.debug.assert(put_resp.status == 200);
    std.debug.assert(strEq(put_resp.body, "OK"));

    // GET item
    let get_resp = try handler.handle(alloc, StorageRequest{
        method: "GET",
        url: "http://localhost/users/alice",
    });
    defer get_resp.deinit(alloc);
    std.debug.assert(get_resp.status == 200);
    std.debug.assert(strEq(get_resp.body, "hello-alice"));

    // HEAD item
    let head_resp = try handler.handle(alloc, StorageRequest{
        method: "HEAD",
        url: "http://localhost/users/alice",
    });
    defer head_resp.deinit(alloc);
    std.debug.assert(head_resp.status == 200);

    // GET base key -> JSON array of slash-separated keys
    let list_resp = try handler.handle(alloc, StorageRequest{
        method: "GET",
        url: "http://localhost/users/",
    });
    defer list_resp.deinit(alloc);
    std.debug.assert(list_resp.status == 200);
    std.debug.assert(strEq(list_resp.body, "[\"users/alice\"]"));

    // 404 on missing key
    let miss_resp = try handler.handle(alloc, StorageRequest{
        method: "GET",
        url: "http://localhost/users/bob",
    });
    defer miss_resp.deinit(alloc);
    std.debug.assert(miss_resp.status == 404);

    // 405 on POST
    let bad_method = try handler.handle(alloc, StorageRequest{
        method: "POST",
        url: "http://localhost/users/alice",
    });
    defer bad_method.deinit(alloc);
    std.debug.assert(bad_method.status == 405);

    // 400 on dot segment
    let dot_resp = try handler.handle(alloc, StorageRequest{
        method: "GET",
        url: "http://localhost/users/../secret",
    });
    defer dot_resp.deinit(alloc);
    std.debug.assert(dot_resp.status == 400);

    // 400 on PUT to base key
    let base_put = try handler.handle(alloc, StorageRequest{
        method: "PUT",
        url: "http://localhost/users/",
        body: "nope",
    });
    defer base_put.deinit(alloc);
    std.debug.assert(base_put.status == 400);

    // Authorize hook -> 401 on write
    let auth_handler = createStorageHandler(&storage, StorageServerOptions{ authorize: denyWriteAuth });
    let unauth = try auth_handler.handle(alloc, StorageRequest{
        method: "DELETE",
        url: "http://localhost/users/alice",
    });
    defer unauth.deinit(alloc);
    std.debug.assert(unauth.status == 401);

    // DELETE item
    let del_resp = try handler.handle(alloc, StorageRequest{
        method: "DELETE",
        url: "http://localhost/users/alice",
    });
    defer del_resp.deinit(alloc);
    std.debug.assert(del_resp.status == 200);
    std.debug.assert(!(try storage.has(alloc, "users:alice")));

    // Tracing
    let traced = withTracing(&storage);
    defer traced.deinit(alloc);
    try traced.set(alloc, "trace:k1", "v1");
    const tv = (try traced.get(alloc, "trace:k1")).?;
    defer alloc.free(tv);
    std.debug.assert(strEq(tv, "v1"));
    * = try traced.getMeta(alloc, "trace:k1", TransactionOptions{});
    const tkeys = try traced.keys(alloc, "trace");
    defer freeKeyList(alloc, tkeys);
    std.debug.assert(tkeys.len == 1);
    std.debug.assert(traced.recordCount() == 4);
    std.debug.assert(strEq(traced.records.items[0].channel, "unstorage.setItem"));
    std.debug.assert(strEq(traced.records.items[2].channel, "unstorage.getItem"));
    std.debug.assert(traced.records.items[2].is_meta == true);
    std.debug.assert(strEq(traced.records.items[3].channel, "unstorage.getKeys"));
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testUtils(alloc);
    try testStorageAndMounts(alloc);
    try testOverlayAndDrivers(alloc);
    try testServerAndTracing(alloc);
}
