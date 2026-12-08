import {
    FetchResponse,
    responseBlob,
    responseArrayBuffer,
    responseText,
    responseJson,
    responseCsv,
    responseTsv,
    responseXml,
    responseHtml,
    responseSvg
} from "d3-fetch";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const okResp = FetchResponse { ok: true, status: 200, statusText: "OK", body: "hello", contentType: "text/plain" };
    const b = try responseBlob(&okResp);
    if (!std.mem.eql(u8, b.bytes, "hello")) return error.BadBlob;
    if (!std.mem.eql(u8, try responseArrayBuffer(&okResp), "hello")) return error.BadBuf;
    if (!std.mem.eql(u8, try responseText(&okResp), "hello")) return error.BadText;

    const noContent = FetchResponse { ok: true, status: 204, statusText: "No Content", body: "" };
    if ((try responseJson(allocator, &noContent)) != null) return error.ExpectedNullOn204;

    const jsonResp = FetchResponse { ok: true, status: 200, statusText: "OK", body: "{\"x\":42}" };
    const parsed = (try responseJson(allocator, &jsonResp)) orelse return error.ExpectedJson;
    defer parsed.deinit();
    if (parsed.value.object.get("x").?.integer != 42) return error.BadJsonValue;

    const csvResp = FetchResponse { ok: true, status: 200, statusText: "OK", body: "a,b\n1,2\n3,4\n" };
    let csv = try responseCsv(allocator, &csvResp);
    defer csv.deinit(allocator);
    if (csv.columns.len != 2 || csv.rows.len != 2 || !std.mem.eql(u8, csv.rows[1][1], "4")) return error.BadCsv;

    const tsvResp = FetchResponse { ok: true, status: 200, statusText: "OK", body: "k\tv\nfoo\tbar" };
    let tsv = try responseTsv(allocator, &tsvResp);
    defer tsv.deinit(allocator);
    if (tsv.rows.len != 1 || !std.mem.eql(u8, tsv.rows[0][1], "bar")) return error.BadTsv;

    const xmlDoc = try responseXml(&FetchResponse { ok: true, status: 200, statusText: "OK", body: "<a/>" });
    if (!std.mem.eql(u8, xmlDoc.mimeType, "application/xml")) return error.BadXml;
    const htmlDoc = try responseHtml(&FetchResponse { ok: true, status: 200, statusText: "OK", body: "<p>hi</p>" });
    if (!std.mem.eql(u8, htmlDoc.mimeType, "text/html")) return error.BadHtml;
    const svgDoc = try responseSvg(&FetchResponse { ok: true, status: 200, statusText: "OK", body: "<svg/>" });
    if (!std.mem.eql(u8, svgDoc.mimeType, "image/svg+xml")) return error.BadSvg;
}
