// Source: npm/clone-response@2.0.0 (https://github.com/sindresorhus/clone-response, MIT) | Upstream LOC: 14 -> CP LOC: 15 (107.1%)
// Clone a ResponseLike HTTP response stream preserving status, headers, url, and body.

const std = @import("std");
import { Response, HeaderInput, ResponseOptions } from "../../responselike/src/index.cp";

pub fn cloneResponse(allocator: std.mem.Allocator, response: *const Response): !Response {
    if (response.status_code == 0) return error.InvalidResponseStream;
    let hdrs = try unsafe { allocator.alloc(HeaderInput, response.headers.items.len) };
    defer { unsafe { allocator.free(hdrs); } }
    for (i of 0..response.headers.items.len) {
        hdrs[i] = HeaderInput{ name: response.headers.items[i].name, value: response.headers.items[i].value };
    }
    return Response.init(allocator, ResponseOptions{ status_code: response.status_code, headers: hdrs, body: response.body, url: response.url });
}
