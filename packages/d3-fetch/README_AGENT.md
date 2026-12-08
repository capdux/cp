# d3-fetch@3.0.2 (Agent Quickref)

> Convenient parsing on top of Fetch for text, JSON, CSV, TSV, DSV, XML, HTML, SVG, Blob, and ArrayBuffer (npm/d3-fetch@3.0.2) | License: ISC
> Import: `import { ... } from "d3-fetch";` | Full types: `src/index.d.cp`

## Functions
- `export fn responseBlob(response: &FetchResponse): !BlobData;`
- `export fn responseArrayBuffer(response: &FetchResponse): !&[]u8;`
- `export fn responseText(response: &FetchResponse): !&[]u8;`
- `export fn responseJson(allocator: std.mem.Allocator, response: &FetchResponse): !std.json.Parsed(std.json.Value)?;`
- `export fn parseDsv(allocator: std.mem.Allocator, delimiter: u8, input: &[]u8): !DsvTable;`
- `export fn splitLine(allocator: std.mem.Allocator, delimiter: u8, line: &[]u8): ![]&[]u8;`
- `export fn responseCsv(allocator: std.mem.Allocator, response: &FetchResponse): !DsvTable;`
- `export fn responseTsv(allocator: std.mem.Allocator, response: &FetchResponse): !DsvTable;`
- `export fn responseXml(response: &FetchResponse): !ParsedDocument;`
- `export fn responseHtml(response: &FetchResponse): !ParsedDocument;`
- `export fn responseSvg(response: &FetchResponse): !ParsedDocument;`
