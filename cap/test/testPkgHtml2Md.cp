// Origin: Pure-CP Package Test Suite (packages/html2md) | Created: 2026-12-03
// Comprehensive verification for `html2md` (@cap/html2md):
//   1. Visibility & noise filtering (<script>, <style>, <noscript>, <template>, hidden, aria-hidden, display:none, visibility:hidden)
//   2. Headings (h1-h6), paragraphs, line breaks, bold/italic/strikethrough/inline code, blockquotes, horizontal rules
//   3. Links (with relative URL resolution & noise stripping) and images
//   4. Ordered, unordered, and nested lists
//   5. GFM tables (thead/tbody/tr/th/td, column alignment, pipe escaping, synthetic header, presentational fallback)
//   6. Fenced code blocks (language detection, backtick fence length collision avoidance, default language)
//   7. MathML to LaTeX (<math>, <mfrac>, <msup>, <msub>, <msqrt>, <mi>, <mn>, <mo>, block display, TeX annotation)
//   8. Whitespace normalization & HTML entity decoding

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import {
    Html2MdOptions,
    htmlToMarkdown,
    htmlToMarkdownDefault,
} from "../../packages/html2md/src/index.cp";

fn strEq(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn containsSubstr(haystack: string, needle: string): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (strEq(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

// ============================================================================
// Test 1: Visibility & noise filtering
// ============================================================================
test("html2md: visibility and noise filtering skips non-visible subtrees", () => {
    const alloc = std.testing.allocator;
    const html = "<html><head><title>Ignored Title</title><style>body{color:red;}</style></head>"
        ++ "<body>"
        ++ "<p>Visible Start</p>"
        ++ "<script>alert('xss')</script>"
        ++ "<style>.x { display: block; }</style>"
        ++ "<noscript>Enable JS</noscript>"
        ++ "<template><p>Template Content</p></template>"
        ++ "<div hidden>Hidden Attr</div>"
        ++ "<span aria-hidden=\"true\">Aria Hidden</span>"
        ++ "<p style=\"color: red; display: none;\">Display None</p>"
        ++ "<p style=\"visibility: hidden\">Visibility Hidden</p>"
        ++ "<p style=\"display: none; display: block\">Restored Block</p>"
        ++ "<p style=\"display: none !important; display: block\">Important Hidden</p>"
        ++ "<p>Visible End</p>"
        ++ "</body></html>";

    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "Visible Start"));
    expect_true(containsSubstr(md, "Restored Block"));
    expect_true(containsSubstr(md, "Visible End"));

    expect_true(!containsSubstr(md, "Ignored Title"));
    expect_true(!containsSubstr(md, "alert"));
    expect_true(!containsSubstr(md, "Enable JS"));
    expect_true(!containsSubstr(md, "Template Content"));
    expect_true(!containsSubstr(md, "Hidden Attr"));
    expect_true(!containsSubstr(md, "Aria Hidden"));
    expect_true(!containsSubstr(md, "Display None"));
    expect_true(!containsSubstr(md, "Visibility Hidden"));
    expect_true(!containsSubstr(md, "Important Hidden"));
});

// ============================================================================
// Test 2: Headings, inline styles, inline code, blockquote, hr
// ============================================================================
test("html2md: headings, inline formatting, inline code, blockquote and hr", () => {
    const alloc = std.testing.allocator;
    const html = "<h1>Title</h1>"
        ++ "<h3>Subtitle</h3>"
        ++ "<p>Hello <strong>bold</strong>, <em>italic</em>, <del>gone</del>, and <code>x + 1</code>.</p>"
        ++ "<p>Tick code: <code>a `b` c</code></p>"
        ++ "<blockquote><p>Quoted line</p></blockquote>"
        ++ "<hr>"
        ++ "<p>Line one<br>Line two</p>";

    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "# Title"));
    expect_true(containsSubstr(md, "### Subtitle"));
    expect_true(containsSubstr(md, "Hello **bold**, *italic*, ~~gone~~, and `x + 1`."));
    expect_true(containsSubstr(md, "``a `b` c``"));
    expect_true(containsSubstr(md, "> Quoted line"));
    expect_true(containsSubstr(md, "---"));
    expect_true(containsSubstr(md, "Line one  \nLine two"));
});

// ============================================================================
// Test 3: Links (relative URL resolution + noise stripping) & images
// ============================================================================
test("html2md: links with relative URL resolution, noise stripping, and images", () => {
    const alloc = std.testing.allocator;
    const html = "<p>"
        ++ "<a href=\"/docs/start\">Docs</a> "
        ++ "<a href=\"guide/api.html\" title=\"API Ref\">API</a> "
        ++ "<a href=\"//cdn.example.com/lib.js\">CDN</a> "
        ++ "<a href=\"#\">Top</a> "
        ++ "<a href=\"javascript:void(0)\">Click</a> "
        ++ "<img src=\"/img/logo.png\" alt=\"Logo\">"
        ++ "</p>";

    const opts = Html2MdOptions{
        base_url: "https://example.com/v1/index.html",
        strip_empty_links: true,
    };
    const md = htmlToMarkdown(alloc, html, opts)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "[Docs](https://example.com/docs/start)"));
    expect_true(containsSubstr(md, "[API](https://example.com/v1/guide/api.html \"API Ref\")"));
    expect_true(containsSubstr(md, "[CDN](https://cdn.example.com/lib.js)"));
    // Noise links stripped to plain text
    expect_true(!containsSubstr(md, "[Top](#)"));
    expect_true(containsSubstr(md, "Top"));
    expect_true(!containsSubstr(md, "javascript:"));
    expect_true(containsSubstr(md, "Click"));
    // Image resolved against base_url
    expect_true(containsSubstr(md, "![Logo](https://example.com/img/logo.png)"));
});

// ============================================================================
// Test 4: Ordered, unordered, and nested lists
// ============================================================================
test("html2md: ordered, unordered, and nested lists", () => {
    const alloc = std.testing.allocator;
    const html = "<ul>"
        ++ "<li>Alpha<ul><li>Nested A</li><li>Nested B</li></ul></li>"
        ++ "<li>Beta</li>"
        ++ "</ul>"
        ++ "<ol start=\"3\"><li>Third</li><li>Fourth</li></ol>";

    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "- Alpha\n  - Nested A\n  - Nested B\n- Beta"));
    expect_true(containsSubstr(md, "3. Third\n4. Fourth"));
});

// ============================================================================
// Test 5: GFM tables (alignment, pipe escaping, synthetic header)
// ============================================================================
test("html2md: GFM tables with alignment, pipe escaping, and synthetic headers", () => {
    const alloc = std.testing.allocator;
    const html = "<table>"
        ++ "<thead><tr>"
        ++ "<th align=\"left\">Name</th>"
        ++ "<th align=\"center\">Role</th>"
        ++ "<th style=\"text-align: right\">Score</th>"
        ++ "</tr></thead>"
        ++ "<tbody>"
        ++ "<tr><td>Alice</td><td>Admin | Ops</td><td>99</td></tr>"
        ++ "<tr><td>Bob</td><td>Dev</td><td>85</td></tr>"
        ++ "</tbody></table>";

    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "| Name | Role | Score |"));
    expect_true(containsSubstr(md, "| :--- | :---: | ---: |"));
    expect_true(containsSubstr(md, "| Alice | Admin \\| Ops | 99 |"));
    expect_true(containsSubstr(md, "| Bob | Dev | 85 |"));

    // Table without header synthesizes empty header row
    const no_hdr = "<table><tr><td>A</td><td>B</td></tr></table>";
    const md2 = htmlToMarkdownDefault(alloc, no_hdr)?;
    defer alloc.free(md2);
    expect_true(containsSubstr(md2, "|  |  |\n| --- | --- |\n| A | B |"));
});

// ============================================================================
// Test 6: Fenced code blocks (language detection & fence length collision guard)
// ============================================================================
test("html2md: fenced code blocks with language detection and backtick collision guard", () => {
    const alloc = std.testing.allocator;
    const html = "<pre><code class=\"language-rust\">fn main() {\n    println!(\"hi\");\n}</code></pre>";
    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "```rust\nfn main() {\n    println!(\"hi\");\n}\n```"));

    // Content containing triple backticks must widen fence to 4 backticks
    const html_bt = "<pre><code class=\"language-md\">```js\nconsole.log(1);\n```</code></pre>";
    const md_bt = htmlToMarkdownDefault(alloc, html_bt)?;
    defer alloc.free(md_bt);
    expect_true(containsSubstr(md_bt, "````md\n```js\nconsole.log(1);\n```\n````"));

    // Default code language fallback
    const html_def = "<pre><code>echo hello</code></pre>";
    const opts = Html2MdOptions{ default_code_language: "sh" };
    const md_def = htmlToMarkdown(alloc, html_def, opts)?;
    defer alloc.free(md_def);
    expect_true(containsSubstr(md_def, "```sh\necho hello\n```"));
});

// ============================================================================
// Test 7: MathML to LaTeX conversion
// ============================================================================
test("html2md: MathML to LaTeX conversion for fractions, scripts, roots, and display blocks", () => {
    const alloc = std.testing.allocator;
    const html = "<p>Formula: "
        ++ "<math><mfrac><mrow><msup><mi>x</mi><mn>2</mn></msup><mo>+</mo><msub><mi>a</mi><mn>1</mn></msub></mrow><msqrt><mi>y</mi></msqrt></mfrac></math>"
        ++ "</p>"
        ++ "<math display=\"block\"><semantics><mrow><mi>E</mi><mo>=</mo><mi>m</mi><msup><mi>c</mi><mn>2</mn></msup></mrow>"
        ++ "<annotation encoding=\"application/x-tex\">E = mc^2</annotation></semantics></math>";

    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "$\\frac{x^{2}+a_{1}}{\\sqrt{y}}$"));
    expect_true(containsSubstr(md, "$$E = mc^2$$"));
});

// ============================================================================
// Test 8: Whitespace normalization & HTML entities
// ============================================================================
test("html2md: whitespace normalization and HTML entity decoding", () => {
    const alloc = std.testing.allocator;
    const html = "\n\n   <p>   Tom   &amp;   Jerry   &lt;2026&gt; &#x27;ok&#x27;  </p>\n\n\n\n<p>Second   paragraph.</p>   \n\n";
    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(strEq(md, "Tom & Jerry <2026> 'ok'\n\nSecond paragraph."));
});
