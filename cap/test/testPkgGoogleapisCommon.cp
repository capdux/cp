import {
    isBrowser,
    HeaderEntry,
    ParamEntry,
    UserAgentDirective,
    GlobalOptions,
    APIRequestParams,
    MediaUploadInput,
    GaxiosResponse,
    GaxiosError,
    encodeWithSlashes,
    encodeWithoutSlashes,
    WildcardKind,
    extractWildcards,
    expandUrlTemplate,
    serializeQueryParams,
    headersToClassicHeaders,
    formatUserAgent,
    getMissingParams,
    buildMultipartRelatedBody,
    createAPIRequest,
    DiscoveryOptions,
    Discovery,
    Endpoint,
    ApiIndex,
    validateStatus,
    Http2SessionPool,
    buildHttp2Headers,
    AuthPlus,
} from "../../packages/googleapis-common/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    try std.testing.expect(!isBrowser());

    // 1. RFC 3986 transcoding: encodeWithSlashes vs encodeWithoutSlashes
    const enc1 = try encodeWithSlashes(allocator, "projects/my-proj/a!b(c)*");
    defer allocator.free(enc1);
    try std.testing.expectEqualStrings("projects%2Fmy-proj%2Fa%21b%28c%29%2A", enc1);

    const enc2 = try encodeWithoutSlashes(allocator, "projects/my-proj/docs/a b!");
    defer allocator.free(enc2);
    try std.testing.expectEqualStrings("projects/my-proj/docs/a%20b%21", enc2);

    // 2. Wildcard extraction & RFC 6570 URI template expansion
    const tmpl = "https://firestore.googleapis.com/v1/{+parent}/databases/{databaseId}/documents/{+documentPath}";
    const wildcards = try extractWildcards(allocator, tmpl);
    defer {
        let i: usize = 0;
        while (i < wildcards.len) {
            wildcards[i].deinit(allocator);
            i += 1;
        }
        allocator.free(wildcards);
    }
    try std.testing.expectEqual(@as(usize, 3), wildcards.len);
    try std.testing.expectEqual(WildcardKind.MultiSegment, wildcards[0].kind);
    try std.testing.expectEqual(WildcardKind.SingleSegment, wildcards[1].kind);
    try std.testing.expectEqualStrings("databaseId", wildcards[1].name);

    const p_parent = try allocator.dupe(u8, "parent");
    const v_parent = try allocator.dupe(u8, "projects/demo");
    const p_db = try allocator.dupe(u8, "databaseId");
    const v_db = try allocator.dupe(u8, "(default)");
    const p_doc = try allocator.dupe(u8, "documentPath");
    const v_doc = try allocator.dupe(u8, "users/alice");
    const p_mask = try allocator.dupe(u8, "mask");
    const v_mask = try allocator.dupe(u8, "name");
    const tparams: [4]ParamEntry = [
        ParamEntry{ key: p_parent, value: v_parent },
        ParamEntry{ key: p_db, value: v_db },
        ParamEntry{ key: p_doc, value: v_doc },
        ParamEntry{ key: p_mask, value: v_mask },
    ];
    const expanded = try expandUrlTemplate(allocator, tmpl, &tparams);
    defer allocator.free(expanded);
    try std.testing.expectEqualStrings(
        "https://firestore.googleapis.com/v1/projects/demo/databases/%28default%29/documents/users/alice",
        expanded,
    );

    // 3. createAPIRequest: required param check, JSON body, multipart upload, headers
    const req_keys: [1][]const u8 = ["missingKey"];
    const miss = (try getMissingParams(allocator, &tparams, &req_keys)).?;
    defer allocator.free(miss);
    try std.testing.expectEqualStrings("missingKey", miss[0]);

    let api_req = try createAPIRequest(allocator, APIRequestParams{
        url: tmpl,
        method: "PATCH",
        params: &tparams,
        request_body: "{\"fields\":{\"name\":\"Alice\"}}",
        global_options: GlobalOptions{
            access_token: "ya29.test-token",
            quota_project_id: "my-quota-proj",
            api_key: "AIzaTestKey",
        },
    });
    defer api_req.deinit(allocator);
    try std.testing.expect(std.mem.indexOf(u8, api_req.url, "mask=name") != null);
    try std.testing.expect(std.mem.indexOf(u8, api_req.url, "key=AIzaTestKey") != null);
    try std.testing.expectEqualStrings("Bearer ya29.test-token", api_req.getHeader("Authorization").?);
    try std.testing.expectEqualStrings("my-quota-proj", api_req.getHeader("x-goog-user-project").?);
    try std.testing.expectEqualStrings("application/json", api_req.getHeader("Content-Type").?);

    // Multipart upload (metadata + media)
    let mp_req = try createAPIRequest(allocator, APIRequestParams{
        url: "https://www.googleapis.com/drive/v3/files",
        media_url: "https://www.googleapis.com/upload/drive/v3/files",
        method: "POST",
        request_body: "{\"name\":\"hello.txt\"}",
        media: MediaUploadInput{ mime_type: "text/plain", body: "Hello CP!" },
    });
    defer mp_req.deinit(allocator);
    try std.testing.expect(std.mem.indexOf(u8, mp_req.url, "uploadType=multipart") != null);
    try std.testing.expect(std.mem.startsWith(u8, mp_req.getHeader("Content-Type").?, "multipart/related; boundary="));
    try std.testing.expect(std.mem.indexOf(u8, mp_req.body.?, "Hello CP!") != null);

    // 4. Discovery JSON parsing + Endpoint method resolution
    const disc_json = "{\"name\":\"drive\",\"version\":\"v3\",\"rootUrl\":\"https://www.googleapis.com/\",\"servicePath\":\"drive/v3/\",\"resources\":{\"files\":{\"methods\":{\"get\":{\"path\":\"files/{fileId}\",\"httpMethod\":\"GET\"}}}}}";
    const disc = Discovery.init(DiscoveryOptions{});
    let schema = try disc.parseSchemaJson(allocator, disc_json);
    defer schema.deinit(allocator);
    try std.testing.expectEqualStrings("drive", schema.name);

    const ep = Endpoint.init(GlobalOptions{ access_token: "tok-drive" });
    const method = ep.resolveMethod(&schema, "files.get").?;
    try std.testing.expectEqualStrings("files/{fileId}", method.path);

    const f_key = try allocator.dupe(u8, "fileId");
    const f_val = try allocator.dupe(u8, "file-123");
    const f_params: [1]ParamEntry = [ParamEntry{ key: f_key, value: f_val }];
    let ep_req = try ep.makeMethodRequest(allocator, &schema, method, &f_params, null, null, GlobalOptions{});
    defer ep_req.deinit(allocator);
    try std.testing.expectEqualStrings("https://www.googleapis.com/drive/v3/files/file-123", ep_req.url);

    // 5. ApiIndex, HTTP/2 session pool, buildHttp2Headers & AuthPlus
    let idx = ApiIndex{};
    defer idx.deinit(allocator);
    try idx.register(allocator, "drive", "v3", "https://www.googleapis.com/");
    const entry = try idx.getAPI("drive", "v3");
    try std.testing.expectEqualStrings("https://www.googleapis.com/", entry.root_url);

    try std.testing.expect(validateStatus(200));
    try std.testing.expect(!validateStatus(404));

    let pool = Http2SessionPool{ idle_timeout_ms: 5000 };
    defer pool.deinit(allocator);
    const s1 = try pool.getOrCreateSession(allocator, "www.googleapis.com", 1000);
    try std.testing.expectEqualStrings("www.googleapis.com", s1.host);
    try std.testing.expectEqual(@as(usize, 1), pool.activeSessionCount());
    try std.testing.expectEqual(@as(usize, 1), pool.evictIdle(7000));
    try std.testing.expectEqual(@as(usize, 0), pool.activeSessionCount());

    let h2_headers = try buildHttp2Headers(allocator, &ep_req, "json");
    defer {
        for (h of h2_headers.items) {
            allocator.free(h.name);
            allocator.free(h.value);
        }
        h2_headers.deinit(allocator);
    }
    try std.testing.expectEqualStrings(":method", h2_headers.items[0].name);
    try std.testing.expectEqualStrings("GET", h2_headers.items[0].value);
    try std.testing.expectEqualStrings(":path", h2_headers.items[1].name);

    const auth = AuthPlus.withOAuth2Token("oauth-tok", "proj-1");
    let auth_hdrs = try auth.getRequestHeaders(allocator);
    defer {
        for (h of auth_hdrs.items) {
            allocator.free(h.name);
            allocator.free(h.value);
        }
        auth_hdrs.deinit(allocator);
    }
    try std.testing.expectEqualStrings("Bearer oauth-tok", auth_hdrs.items[0].value);

    // Unused helpers sanity
    const ua_dirs: [1]UserAgentDirective = [UserAgentDirective{ product: "my-app", version: "1.0" }];
    const ua = try formatUserAgent(allocator, &ua_dirs);
    defer allocator.free(ua);
    try std.testing.expectEqualStrings("my-app/1.0", ua);
    const gresp = GaxiosResponse{ status: 200 };
    try std.testing.expect(gresp.isOk());
    const gerr = GaxiosError.init("Not Found", 404);
    try std.testing.expectEqual(@as(u16, 404), gerr.status);
    * = serializeQueryParams;
    * = headersToClassicHeaders;
    * = buildMultipartRelatedBody;

    std.debug.print("PASS testPkgGoogleapisCommon\n", .{});
}
