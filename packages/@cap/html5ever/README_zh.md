# @cap/html5ever

基于原生 Rust Servo `html5ever` 与 `markup5ever_rcdom` 的 CP HTML5 解析、DOM 改写与序列化库（替代 `parse5`，零 Node.js 依赖）。

## 核心接口

- `version(): []const u8` — 返回底层 `html5ever` 版本号。
- `parseAndSerialize(alloc, html): ([]u8)!` — 符合 WHATWG HTML5 规范的解析与序列化往返处理。
- `rewriteIndexHtml(alloc, html, base_href, importmap_json, css_href, entry_script): ([]u8)!` — 将 `index.html` 解析为 `RcDom`，在 `<head>`/`<body>` 中注入或更新 `<base href>`、`<script type="importmap">`、`<link rel="stylesheet">` 与 `<script type="module" src="...">`，并重新序列化为标准 HTML5。
- `extractAssetLinks(alloc, html): ([]u8)!` — 解析 HTML5 DOM 并返回所有 `<script src>`、`<link href>` 与 `<img src>` 资产链接的 JSON 数组。

## 许可证

MIT OR Apache-2.0（上游项目：`servo/html5ever`）
