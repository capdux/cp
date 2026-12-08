const std = @import("std");
import { ValuePool, PluginRegistry } from "../../packages/seroval/src/index.cp";
import {
    ALL_WEB_PLUGINS,
    TAG_URL,
    TAG_HEADERS,
    TAG_REQUEST,
    TAG_FORM_DATA_FACTORY,
    WebPluginKind,
    findWebPluginByTag,
    registerWebPlugin,
    registerAllWebPlugins,
    WebURL,
    WebURLSearchParams,
    WebHeaders,
    WebDOMException,
    WebEvent,
    WebCustomEvent,
    WebAbortSignal,
    WebBlob,
    WebFile,
    WebFormData,
    WebImageData,
    WebReadableStream,
    WebRequest,
    WebResponse,
    encodeURL, decodeURL, serializeURL,
    encodeURLSearchParams, decodeURLSearchParams, serializeURLSearchParams,
    encodeHeaders, decodeHeaders, serializeHeaders,
    encodeDOMException, decodeDOMException, serializeDOMException,
    encodeEvent, decodeEvent, serializeEvent,
    encodeCustomEvent, decodeCustomEvent, serializeCustomEvent,
    encodeAbortSignal, decodeAbortSignal, serializeAbortSignal,
    encodeBlob, decodeBlob, serializeBlob,
    encodeFile, decodeFile, serializeFile,
    encodeFormData, decodeFormData, serializeFormData,
    encodeImageData, decodeImageData, serializeImageData,
    encodeReadableStream, decodeReadableStream,
    encodeRequest, decodeRequest, serializeRequest,
    encodeResponse, decodeResponse, serializeResponse,
} from "../../packages/seroval-plugins/src/index.cp";

fn testRegistryAndCorePlugins(alloc: std.mem.Allocator): !void {
    try std.testing.expectEqual(@as(usize, 14), ALL_WEB_PLUGINS.len);
    try std.testing.expect(findWebPluginByTag(TAG_URL) != null);

    let reg = PluginRegistry{};
    defer reg.deinit(alloc);
    try registerWebPlugin(alloc, &reg, WebPluginKind.Request);
    try std.testing.expect(reg.has(TAG_REQUEST));
    try std.testing.expect(reg.has(TAG_HEADERS));

    try registerAllWebPlugins(alloc, &reg);
    try std.testing.expect(reg.has(TAG_FORM_DATA_FACTORY));
    try std.testing.expectEqual(@as(usize, 17), reg.plugins.items.len);

    let pool = ValuePool{};
    defer pool.deinit(alloc);

    // URL + URLSearchParams
    const u_id = try encodeURL(alloc, &pool, WebURL{ href: "https://cap.dev/docs?a=1" });
    let u_dec = try decodeURL(alloc, &pool, u_id);
    defer u_dec.deinit(alloc);
    try std.testing.expectEqualStrings("https://cap.dev/docs?a=1", u_dec.href);
    const u_js = try serializeURL(alloc, u_dec);
    defer alloc.free(u_js);
    try std.testing.expectEqualStrings("new URL(\"https://cap.dev/docs?a=1\")", u_js);

    const sp_id = try encodeURLSearchParams(alloc, &pool, WebURLSearchParams{ query: "k=v&x=2" });
    let sp_dec = try decodeURLSearchParams(alloc, &pool, sp_id);
    defer sp_dec.deinit(alloc);
    try std.testing.expectEqualStrings("k=v&x=2", sp_dec.query);
    const sp_js = try serializeURLSearchParams(alloc, sp_dec);
    defer alloc.free(sp_js);
    try std.testing.expectEqualStrings("new URLSearchParams(\"k=v&x=2\")", sp_js);

    // Headers
    let hdrs = WebHeaders{};
    defer hdrs.deinit(alloc);
    try hdrs.append(alloc, "content-type", "application/json");
    try hdrs.append(alloc, "x-trace", "abc");
    const h_id = try encodeHeaders(alloc, &pool, hdrs);
    let h_dec = try decodeHeaders(alloc, &pool, h_id);
    defer h_dec.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 2), h_dec.entries.items.len);
    try std.testing.expectEqualStrings("application/json", h_dec.entries.items[0].value);
    const h_js = try serializeHeaders(alloc, h_dec);
    defer alloc.free(h_js);
    try std.testing.expect(std.mem.startsWith(u8, h_js, "new Headers(["));

    // DOMException, Event, CustomEvent, AbortSignal
    const de_id = try encodeDOMException(alloc, &pool, WebDOMException{ name: "AbortError", message: "timed out" });
    let de_dec = try decodeDOMException(alloc, &pool, de_id);
    defer de_dec.deinit(alloc);
    try std.testing.expectEqualStrings("AbortError", de_dec.name);
    const de_js = try serializeDOMException(alloc, de_dec);
    defer alloc.free(de_js);
    try std.testing.expectEqualStrings("new DOMException(\"timed out\",\"AbortError\")", de_js);

    const ev_id = try encodeEvent(alloc, &pool, WebEvent{ event_type: "click", bubbles: true });
    let ev_dec = try decodeEvent(alloc, &pool, ev_id);
    defer ev_dec.deinit(alloc);
    try std.testing.expect(ev_dec.bubbles);
    const ev_js = try serializeEvent(alloc, ev_dec);
    defer alloc.free(ev_js);
    try std.testing.expect(std.mem.indexOf(u8, ev_js, "new Event(\"click\"") != null);

    const cev_id = try encodeCustomEvent(alloc, &pool, WebCustomEvent{ event_type: "ping", detail: "ok", has_detail: true });
    let cev_dec = try decodeCustomEvent(alloc, &pool, cev_id);
    defer cev_dec.deinit(alloc);
    try std.testing.expectEqualStrings("ok", cev_dec.detail);
    const cev_js = try serializeCustomEvent(alloc, cev_dec);
    defer alloc.free(cev_js);
    try std.testing.expect(std.mem.indexOf(u8, cev_js, "detail:\"ok\"") != null);

    const ab_id = try encodeAbortSignal(alloc, &pool, WebAbortSignal{ aborted: true, reason: "cancel", has_reason: true });
    let ab_dec = try decodeAbortSignal(alloc, &pool, ab_id);
    defer ab_dec.deinit(alloc);
    try std.testing.expect(ab_dec.aborted);
    const ab_js = try serializeAbortSignal(alloc, ab_dec);
    defer alloc.free(ab_js);
    try std.testing.expectEqualStrings("AbortSignal.abort(\"cancel\")", ab_js);
}

fn testBinaryWebPlugins(alloc: std.mem.Allocator): !void {
    let pool = ValuePool{};
    defer pool.deinit(alloc);

    // Blob + File + FormData
    const b_id = try encodeBlob(alloc, &pool, WebBlob{ mime_type: "text/plain", bytes: "hello" });
    let b_dec = try decodeBlob(alloc, &pool, b_id);
    defer b_dec.deinit(alloc);
    try std.testing.expectEqualStrings("hello", b_dec.bytes);
    const b_js = try serializeBlob(alloc, b_dec);
    defer alloc.free(b_js);
    try std.testing.expect(std.mem.startsWith(u8, b_js, "new Blob(["));

    const f_in = WebFile{ name: "note.txt", mime_type: "text/plain", last_modified: 1700000000, bytes: "abc" };
    const f_id = try encodeFile(alloc, &pool, f_in);
    let f_dec = try decodeFile(alloc, &pool, f_id);
    defer f_dec.deinit(alloc);
    try std.testing.expectEqualStrings("note.txt", f_dec.name);
    try std.testing.expectEqual(@as(i64, 1700000000), f_dec.last_modified);
    const f_js = try serializeFile(alloc, f_dec);
    defer alloc.free(f_js);
    try std.testing.expect(std.mem.indexOf(u8, f_js, "new File([") != null);

    let fd = WebFormData{};
    defer fd.deinit(alloc);
    try fd.appendText(alloc, "user", "alice");
    try fd.appendFile(alloc, "upload", f_in);
    const fd_id = try encodeFormData(alloc, &pool, fd);
    let fd_dec = try decodeFormData(alloc, &pool, fd_id);
    defer fd_dec.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 2), fd_dec.entries.items.len);
    try std.testing.expectEqualStrings("alice", fd_dec.entries.items[0].text_value);
    try std.testing.expect(fd_dec.entries.items[1].is_file);
    const fd_js = try serializeFormData(alloc, fd_dec);
    defer alloc.free(fd_js);
    try std.testing.expect(std.mem.indexOf(u8, fd_js, "new FormData") != null);

    // ImageData + ReadableStream
    const rgba: [4]u8 = [ 255, 0, 128, 255 ];
    const im_id = try encodeImageData(alloc, &pool, WebImageData{ width: 1, height: 1, color_space: "srgb", data: &rgba });
    let im_dec = try decodeImageData(alloc, &pool, im_id);
    defer im_dec.deinit(alloc);
    try std.testing.expectEqual(@as(u32, 1), im_dec.width);
    try std.testing.expectEqual(@as(usize, 4), im_dec.data.len);
    const im_js = try serializeImageData(alloc, im_dec);
    defer alloc.free(im_js);
    try std.testing.expect(std.mem.startsWith(u8, im_js, "new ImageData("));

    let rs = WebReadableStream{};
    defer rs.deinit(alloc);
    try rs.pushChunk(alloc, "chunk1");
    try rs.pushChunk(alloc, "chunk2");
    const rs_id = try encodeReadableStream(alloc, &pool, rs);
    let rs_dec = try decodeReadableStream(alloc, &pool, rs_id);
    defer rs_dec.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 2), rs_dec.chunks.items.len);
    try std.testing.expectEqualStrings("chunk2", rs_dec.chunks.items[1]);

    // Request + Response
    let req_hdrs = WebHeaders{};
    try req_hdrs.append(alloc, "accept", "application/json");
    let req = WebRequest{ url: "https://api.example.com/v1", method: "POST", headers: req_hdrs, body: "{\"ok\":true}" };
    defer req.deinit(alloc);
    const req_id = try encodeRequest(alloc, &pool, req);
    let req_dec = try decodeRequest(alloc, &pool, req_id);
    defer req_dec.deinit(alloc);
    try std.testing.expectEqualStrings("POST", req_dec.method);
    try std.testing.expectEqualStrings("{\"ok\":true}", req_dec.body.?);
    const req_js = try serializeRequest(alloc, req_dec);
    defer alloc.free(req_js);
    try std.testing.expect(std.mem.startsWith(u8, req_js, "new Request("));

    let resp_hdrs = WebHeaders{};
    try resp_hdrs.append(alloc, "x-ok", "1");
    let resp = WebResponse{ status: 201, status_text: "Created", headers: resp_hdrs, body: "done" };
    defer resp.deinit(alloc);
    const resp_id = try encodeResponse(alloc, &pool, resp);
    let resp_dec = try decodeResponse(alloc, &pool, resp_id);
    defer resp_dec.deinit(alloc);
    try std.testing.expectEqual(@as(u16, 201), resp_dec.status);
    try std.testing.expectEqualStrings("done", resp_dec.body.?);
    const resp_js = try serializeResponse(alloc, resp_dec);
    defer alloc.free(resp_js);
    try std.testing.expect(std.mem.indexOf(u8, resp_js, "status:201") != null);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testRegistryAndCorePlugins(alloc);
    try testBinaryWebPlugins(alloc);
}
