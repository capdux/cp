[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# d3-fetch

> 版本：`3.0.2` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convenient parsing on top of Fetch for text, JSON, CSV, TSV, DSV, XML, HTML, SVG, Blob, and ArrayBuffer (npm/d3-fetch@3.0.2)

## 安装与导入

```bash
cap add d3-fetch
```

```cp
import { responseBlob } from "d3-fetch";
```

## 核心导出 API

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
