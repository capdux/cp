// Type definitions for CP

export class FetchResponse {
    ok: bool,
    status: u16,
    statusText: &[]u8,
    body: &[]u8,
    contentType: &[]u8,
}

export class BlobData {
    bytes: &[]u8,
    mimeType: &[]u8,
}

export class ParsedDocument {
    mimeType: &[]u8,
    source: &[]u8,
}

export class DsvTable {
    columns: []&[]u8,
    rows: [][]&[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn responseBlob(response: &FetchResponse): !BlobData;
export fn responseArrayBuffer(response: &FetchResponse): !&[]u8;
export fn responseText(response: &FetchResponse): !&[]u8;
export fn responseJson(allocator: std.mem.Allocator, response: &FetchResponse): !std.json.Parsed(std.json.Value)?;
export fn parseDsv(allocator: std.mem.Allocator, delimiter: u8, input: &[]u8): !DsvTable;
export fn splitLine(allocator: std.mem.Allocator, delimiter: u8, line: &[]u8): ![]&[]u8;
export fn responseCsv(allocator: std.mem.Allocator, response: &FetchResponse): !DsvTable;
export fn responseTsv(allocator: std.mem.Allocator, response: &FetchResponse): !DsvTable;
export fn responseXml(response: &FetchResponse): !ParsedDocument;
export fn responseHtml(response: &FetchResponse): !ParsedDocument;
export fn responseSvg(response: &FetchResponse): !ParsedDocument;
