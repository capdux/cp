# @cap/html5ever

Native Rust Servo `html5ever` + `markup5ever_rcdom` HTML5 parser, DOM rewriter, and serializer for CP (replacing `parse5` with zero Node.js dependency).

## Features

- `version(): []const u8` — Returns the underlying `html5ever` version string.
- `parseAndSerialize(alloc, html): ([]u8)!` — WHATWG HTML5 spec-compliant parse and serialize round-trip.
- `rewriteIndexHtml(alloc, html, base_href, importmap_json, css_href, entry_script): ([]u8)!` — Parses `index.html` into an `RcDom`, injects or updates `<base href>`, `<script type="importmap">`, `<link rel="stylesheet">`, and `<script type="module" src="...">`, and serializes back to valid HTML5.
- `extractAssetLinks(alloc, html): ([]u8)!` — Walks the parsed HTML5 DOM and returns a JSON array of `<script src>`, `<link href>`, and `<img src>` references.

## License

MIT OR Apache-2.0 (Upstream: `servo/html5ever`)
