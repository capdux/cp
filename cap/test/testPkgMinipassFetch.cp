import {
    FetchErrorKind,
    RedirectMode,
    HeaderPair,
    RequestInit,
    Response,
    ResponseInit,
    MockRoute,
    BlobOptions,
    createFetchError,
    formatFetchError,
    abortSignalNew,
    abortSignalTrigger,
    blobFromParts,
    blobDeinit,
    blobSlice,
    blobText,
    headersNew,
    headersDeinit,
    headersAppend,
    headersSet,
    headersGet,
    headersHas,
    headersDelete,
    isRedirect,
    acceptsEncoding,
    fetchSync,
    fetchWithRoutes,
    responseOk,
    responseRedirected,
    responseText,
    responseJson,
    responseClone,
    responseDeinit
} from "minipass-fetch";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Headers case-insensitive append/get/set/delete
    let h = headersNew();
    defer headersDeinit(&h, allocator);
    try headersAppend(&h, allocator, "X-Test", "one");
    try headersAppend(&h, allocator, "x-test", "two");
    const joined = (try headersGet(&h, allocator, "X-TEST")) orelse return error.MissingHeader;
    defer allocator.free(joined);
    if (!std.mem.eql(u8, joined, "one, two")) return error.BadHeaderJoin;
    try headersSet(&h, allocator, "x-test", "only");
    const replaced = (try headersGet(&h, allocator, "X-Test")) orelse return error.MissingReplaced;
    defer allocator.free(replaced);
    if (!std.mem.eql(u8, replaced, "only")) return error.BadHeaderSet;
    try headersDelete(&h, allocator, "X-Test");
    if (try headersHas(&h, "x-test")) return error.HeaderNotDeleted;

    // 2. Blob slicing & content-type normalization
    const parts: [2]string = ["hello ", "world"];
    let b = try blobFromParts(allocator, parts[0..], BlobOptions { contentType: "Text/Plain" });
    defer blobDeinit(&b, allocator);
    if (!std.mem.eql(u8, b.contentType, "text/plain")) return error.BadBlobType;
    let sliced = try blobSlice(allocator, &b, -5, null, "TEXT/HTML");
    defer blobDeinit(&sliced, allocator);
    const stxt = try blobText(allocator, &sliced);
    defer allocator.free(stxt);
    if (!std.mem.eql(u8, stxt, "world")) return error.BadBlobSlice;

    // 3. data: URI fetch (plain percent-encoded & base64)
    let rData = try fetchSync(allocator, "data:application/json;base64,eyJvayI6dHJ1ZX0=", RequestInit {});
    defer responseDeinit(&rData, allocator);
    if (!responseOk(&rData)) return error.DataRespNotOk;
    let parsed = try responseJson(allocator, &rData);
    defer parsed.deinit();
    if (!parsed.value.object.get("ok").?.bool) return error.BadDataJson;

    let rPct = try fetchSync(allocator, "data:text/plain,hello%20cp", RequestInit {});
    defer responseDeinit(&rPct, allocator);
    const pctTxt = try responseText(allocator, &rPct);
    defer allocator.free(pctTxt);
    if (!std.mem.eql(u8, pctTxt, "hello cp")) return error.BadDataPercent;

    // 4. Redirect handling (301/302/303, follow, manual, cross-origin auth stripping)
    const redirHeaders: [1]HeaderPair = [HeaderPair { name: "Location", value: "https://other.example/final" }];
    const routes: [2]MockRoute = [
        MockRoute { url: "https://api.example/start", status: 302, body: "", headers: redirHeaders[0..] },
        MockRoute { url: "https://other.example/final", status: 200, body: "landed", headers: &.{} },
    ];
    let rFollow = try fetchWithRoutes(allocator, "https://api.example/start", RequestInit { redirect: RedirectMode.follow }, routes[0..]);
    defer responseDeinit(&rFollow, allocator);
    if (!responseOk(&rFollow) || !responseRedirected(&rFollow)) return error.ExpectedRedirected;
    let rClone = try responseClone(allocator, &rFollow);
    defer responseDeinit(&rClone, allocator);
    const landed = try responseText(allocator, &rClone);
    defer allocator.free(landed);
    if (!std.mem.eql(u8, landed, "landed")) return error.BadRedirectBody;

    let rManual = try fetchWithRoutes(allocator, "https://api.example/start", RequestInit { redirect: RedirectMode.manual }, routes[0..]);
    defer responseDeinit(&rManual, allocator);
    if (rManual.status != 302 || responseRedirected(&rManual)) return error.BadManualRedirect;

    // 5. AbortSignal, acceptsEncoding, isRedirect, FetchError
    let sig = abortSignalNew();
    abortSignalTrigger(&sig, "cancelled");
    const maybeResp: Response? = fetchSync(allocator, "data:text/plain,hi", RequestInit { signal: &sig }) catch null;
    if (maybeResp != null) return error.ExpectedAbort;

    if (!isRedirect(307) || isRedirect(200)) return error.BadIsRedirect;
    if (!acceptsEncoding("gzip;q=0.8, br;q=1.0", "gzip")) return error.BadAcceptsGzip;
    if (acceptsEncoding("gzip;q=0, *;q=0.5", "gzip")) return error.BadRejectGzipZero;

    const ferr = createFetchError("boom", "system", FetchErrorKind.system, "ECONNREFUSED");
    const fstr = try formatFetchError(allocator, ferr);
    defer allocator.free(fstr);
    if (std.mem.indexOf(u8, fstr, "ECONNREFUSED") == null) return error.BadFetchErrorFmt;
}
