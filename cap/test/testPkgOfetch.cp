import {
    OFetch,
    createFetch,
    FetchOptions,
    FetchResponse,
    FetchContext,
    HeadersMap,
    HeaderEntry,
    QueryEntry,
    TransportResult,
    ResponseType,
    isPayloadMethod,
    isRetryStatusCode,
    isNullBodyStatus,
    detectResponseType,
    withBaseUrl,
    withQueryParams,
} from "../../packages/ofetch/src/index.cp";
const std = @import("std");

let g_attempts: usize = 0;
let g_on_request_called: usize = 0;
let g_on_response_called: usize = 0;
let g_on_response_error_called: usize = 0;

fn hookOnRequest(ctx: *FetchContext) {
    * = ctx;
    g_on_request_called += 1;
}

fn hookOnResponse(ctx: *FetchContext) {
    * = ctx;
    g_on_response_called += 1;
}

fn hookOnResponseError(ctx: *FetchContext) {
    * = ctx;
    g_on_response_error_called += 1;
}

fn mockTransport(allocator: std.mem.Allocator, url: []const u8, method: []const u8, headers: *HeadersMap, body: ([]const u8)?): TransportResult {
    g_attempts += 1;
    let resp_headers = HeadersMap.init();

    if (std.mem.indexOf(u8, url, "/flaky") != null && g_attempts < 2) {
        return TransportResult{
            response: FetchResponse{
                status: 503,
                status_text: "Service Unavailable",
                headers: resp_headers,
                raw_body: "{\"error\":\"retry\"}",
            },
        };
    }

    if (std.mem.indexOf(u8, url, "/not-found") != null) {
        return TransportResult{
            response: FetchResponse{
                status: 404,
                status_text: "Not Found",
                headers: resp_headers,
                raw_body: "{\"message\":\"missing\"}",
            },
        };
    }

    resp_headers.set(allocator, "Content-Type", "application/json; charset=utf-8") catch {};
    if (std.mem.eql(u8, method, "POST")) {
        const has_ct = headers.has("content-type");
        const has_accept = headers.has("accept");
        if (has_ct && has_accept && body != null) {
            return TransportResult{
                response: FetchResponse{
                    status: 201,
                    status_text: "Created",
                    headers: resp_headers,
                    raw_body: body,
                },
            };
        }
    }

    return TransportResult{
        response: FetchResponse{
            status: 200,
            status_text: "OK",
            headers: resp_headers,
            raw_body: "{\"ok\":true}",
        },
    };
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Utility helpers: payload methods, retry status codes, response type detection, URL/query
    {
        try std.testing.expect(isPayloadMethod("post"));
        try std.testing.expect(isPayloadMethod("PATCH"));
        try std.testing.expect(!isPayloadMethod("GET"));
        try std.testing.expect(isRetryStatusCode(429, null));
        try std.testing.expect(isRetryStatusCode(503, null));
        try std.testing.expect(!isRetryStatusCode(404, null));
        try std.testing.expect(isNullBodyStatus(204));
        try std.testing.expect(!isNullBodyStatus(200));

        try std.testing.expectEqual(ResponseType.json, detectResponseType("application/vnd.api+json; charset=utf-8"));
        try std.testing.expectEqual(ResponseType.stream, detectResponseType("text/event-stream"));
        try std.testing.expectEqual(ResponseType.text, detectResponseType("text/plain"));
        try std.testing.expectEqual(ResponseType.text, detectResponseType("application/xml"));
        try std.testing.expectEqual(ResponseType.blob, detectResponseType("application/octet-stream"));

        const joined = try withBaseUrl(alloc, "/users", "https://api.example.com/v1");
        defer alloc.free(joined);
        try std.testing.expectEqualStrings("https://api.example.com/v1/users", joined);

        const q: [2]QueryEntry = [
            QueryEntry{ key: "page", value: "2" },
            QueryEntry{ key: "q", value: "hello world" },
        ];
        const with_q = try withQueryParams(alloc, joined, &q);
        defer alloc.free(with_q);
        try std.testing.expectEqualStrings("https://api.example.com/v1/users?page=2&q=hello%20world", with_q);
    }

    // 2. createFetch + create() defaults + auto JSON headers on POST
    {
        g_attempts = 0;
        g_on_request_called = 0;
        g_on_response_called = 0;
        const def_headers: [1]HeaderEntry = [HeaderEntry{ key: "X-Client", value: "cp-ofetch" }];
        const base_client = createFetch(mockTransport, FetchOptions{
            base_url: "https://api.example.com",
            headers: &def_headers,
            on_request: hookOnRequest,
            on_response: hookOnResponse,
        });
        const api = base_client.create(FetchOptions{});

        let out = try api.raw(alloc, "/items", FetchOptions{
            method: "post",
            body: "{\"id\":42}",
            body_is_json: true,
        });
        defer out.deinit(alloc);

        try std.testing.expect(out.isOk());
        try std.testing.expectEqual(@as(u16, 201), out.response.?.status);
        try std.testing.expectEqual(ResponseType.json, out.response.?.response_type);
        try std.testing.expect(out.response.?.parsed != null);
        try std.testing.expectEqual(@as(usize, 1), g_on_request_called);
        try std.testing.expectEqual(@as(usize, 1), g_on_response_called);
    }

    // 3. Automatic retry on 503 for GET
    {
        g_attempts = 0;
        const client = createFetch(mockTransport, FetchOptions{ base_url: "https://api.example.com" });
        let out = try client.raw(alloc, "/flaky", FetchOptions{});
        defer out.deinit(alloc);

        try std.testing.expect(out.isOk());
        try std.testing.expectEqual(@as(usize, 2), g_attempts);
        try std.testing.expectEqual(@as(u16, 200), out.response.?.status);
    }

    // 4. 404 FetchError formatting & onResponseError hook
    {
        g_attempts = 0;
        g_on_response_error_called = 0;
        const client = createFetch(mockTransport, FetchOptions{
            base_url: "https://api.example.com",
            on_response_error: hookOnResponseError,
        });
        let out = try client.raw(alloc, "/not-found", FetchOptions{});
        defer out.deinit(alloc);

        try std.testing.expect(!out.isOk());
        try std.testing.expectEqual(@as(usize, 1), g_on_response_error_called);
        try std.testing.expectEqual(@as(u16, 404), out.fetch_error.?.status.?);
        try std.testing.expect(std.mem.indexOf(u8, out.fetch_error.?.message, "[GET] \"https://api.example.com/not-found\": 404 Not Found") != null);
    }

    std.debug.print("testPkgOfetch: ALL PASSED\n", .{});
}
