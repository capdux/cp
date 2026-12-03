// Origin: Pure-CP Deep Verification Suite (packages/html2md) | Created: 2026-12-03
// Deep verification aligning with moli-html2md production capabilities:
//   1. Complex table HTML fallback (colspan/rowspan, nested tables, multi-block cells, attribute/hidden stripping)
//   2. Relative URL & anchor normalization (//proto, /abs, ../parent, ./rel, ?query, #frag, noise stripping, link merge, newline folding, heading anchor cleanup)
//   3. Full MathML matrices (mtable, mfenced -> pmatrix/bmatrix/vmatrix, mmultiscripts, mstyle, mpadded, mspace, menclose) & KaTeX/MathJax/script[type="math/tex"]
//   4. Form controls (form, fieldset, legend, label, checkbox/radio [x]/[ ], hidden/password filtering, select/option, textarea, button, meter, progress)
//   5. Media & lazy-loading (data-src, data-lazy-src, placeholder skip, highest-res srcset, picture/source, figure/figcaption, video poster+source, audio, iframe)

const std = @import("std");
import { test, expect_true } from "cap:test";
import {
    Html2MdOptions,
    htmlToMarkdown,
    htmlToMarkdownDefault,
    resolveUrlNormalized,
    selectBestSrcsetUrl,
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
// Test 1: Complex table HTML fallback (colspan/rowspan, nested table, multi-block cell)
// ============================================================================
test("html2md deep: complex tables fall back to sanitized clean HTML", () => {
    const alloc = std.testing.allocator;

    // 1a. colspan / rowspan with noisy attributes & hidden nodes
    const span_html = "<table class=\"styled\" style=\"border:1px solid red\" onclick=\"evil()\">"
        ++ "<thead><tr><th colspan=\"2\" class=\"hdr\" data-id=\"1\">Quarterly Summary</th></tr></thead>"
        ++ "<tbody>"
        ++ "<tr><td rowspan=\"2\" style=\"color:blue\">Q1</td><td>Revenue: 100<span style=\"display:none\">SECRET</span></td></tr>"
        ++ "<tr><td>Profit: 40<script>alert(1)</script></td></tr>"
        ++ "</tbody></table>";

    const md1 = htmlToMarkdownDefault(alloc, span_html)?;
    defer alloc.free(md1);

    expect_true(containsSubstr(md1, "<table>"));
    expect_true(containsSubstr(md1, "<th colspan=\"2\">Quarterly Summary</th>"));
    expect_true(containsSubstr(md1, "<td rowspan=\"2\">Q1</td>"));
    expect_true(containsSubstr(md1, "<td>Revenue: 100</td>"));
    expect_true(containsSubstr(md1, "<td>Profit: 40</td>"));
    expect_true(containsSubstr(md1, "</table>"));
    // Noisy attributes and hidden nodes must be stripped
    expect_true(!containsSubstr(md1, "onclick"));
    expect_true(!containsSubstr(md1, "class=\"styled\""));
    expect_true(!containsSubstr(md1, "style="));
    expect_true(!containsSubstr(md1, "data-id"));
    expect_true(!containsSubstr(md1, "SECRET"));
    expect_true(!containsSubstr(md1, "alert"));

    // 1b. Nested table triggers HTML fallback
    const nested_html = "<table><tr><td>Outer</td><td><table><tr><td>Inner1</td><td>Inner2</td></tr></table></td></tr></table>";
    const md2 = htmlToMarkdownDefault(alloc, nested_html)?;
    defer alloc.free(md2);
    expect_true(containsSubstr(md2, "<table>"));
    expect_true(containsSubstr(md2, "<td>Inner1</td>"));
    expect_true(containsSubstr(md2, "<td>Inner2</td>"));

    // 1c. Cell containing block list / code block triggers HTML fallback
    const block_cell_html = "<table><tr><th>Item</th><th>Details</th></tr>"
        ++ "<tr><td>Build</td><td><ul><li>Step 1</li><li>Step 2</li></ul><pre><code class=\"language-zig\">const x = 1;</code></pre></td></tr></table>";
    const md3 = htmlToMarkdownDefault(alloc, block_cell_html)?;
    defer alloc.free(md3);
    expect_true(containsSubstr(md3, "<table>"));
    expect_true(containsSubstr(md3, "<ul><li>Step 1</li><li>Step 2</li></ul>"));
    expect_true(containsSubstr(md3, "<code class=\"language-zig\">const x = 1;</code>"));
});

// ============================================================================
// Test 2: Full relative URL resolution & anchor normalization
// ============================================================================
test("html2md deep: relative URL resolution, dot-segments, anchor noise, link merging, and heading anchor cleanup", () => {
    const alloc = std.testing.allocator;
    const base = "https://example.com/docs/v2/guide/index.html?old=1#intro";

    // Direct unit checks on resolveUrlNormalized
    const u_proto = resolveUrlNormalized(alloc, base, "//cdn.example.com/app.js")?;
    defer alloc.free(u_proto);
    expect_true(strEq(u_proto, "https://cdn.example.com/app.js"));

    const u_abs = resolveUrlNormalized(alloc, base, "/api/../ref/core.html")?;
    defer alloc.free(u_abs);
    expect_true(strEq(u_abs, "https://example.com/ref/core.html"));

    const u_parent = resolveUrlNormalized(alloc, base, "../overview/start.html")?;
    defer alloc.free(u_parent);
    expect_true(strEq(u_parent, "https://example.com/docs/v2/overview/start.html"));

    const u_parent2 = resolveUrlNormalized(alloc, base, "../../v1/legacy.html")?;
    defer alloc.free(u_parent2);
    expect_true(strEq(u_parent2, "https://example.com/docs/v1/legacy.html"));

    const u_rel = resolveUrlNormalized(alloc, base, "./install.html")?;
    defer alloc.free(u_rel);
    expect_true(strEq(u_rel, "https://example.com/docs/v2/guide/install.html"));

    const u_query = resolveUrlNormalized(alloc, base, "?page=2&lang=en")?;
    defer alloc.free(u_query);
    expect_true(strEq(u_query, "https://example.com/docs/v2/guide/index.html?page=2&lang=en"));

    const u_frag = resolveUrlNormalized(alloc, base, "#details")?;
    defer alloc.free(u_frag);
    expect_true(strEq(u_frag, "#details"));

    // End-to-end HTML test: heading anchor cleanup, newline folding in link label, duplicate link merging, same-page noise
    const html = "<h2><a class=\"headerlink\" href=\"#setup\">\xC2\xB6</a> Setup Guide <a href=\"#setup\">#</a></h2>"
        ++ "<p><a href=\"../overview/start.html\">Read\n   the\n   Overview</a></p>"
        ++ "<p><a href=\"/same\">Part 1</a> <a href=\"/same\">Part 2</a></p>"
        ++ "<p><a href=\"/dup\">Hello</a><a href=\"/dup\">World</a></p>"
        ++ "<p><a href=\"https://example.com/docs/v2/guide/index.html?old=1#\">SelfHash</a></p>";

    const opts = Html2MdOptions{ base_url: base, strip_empty_links: true };
    const md = htmlToMarkdown(alloc, html, opts)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "## Setup Guide"));
    expect_true(!containsSubstr(md, "\xC2\xB6"));
    expect_true(!containsSubstr(md, "[#](#setup)"));
    expect_true(containsSubstr(md, "[Read the Overview](https://example.com/docs/v2/overview/start.html)"));
    expect_true(containsSubstr(md, "[Part 1 Part 2](https://example.com/same)"));
    expect_true(containsSubstr(md, "[HelloWorld](https://example.com/dup)"));
    expect_true(containsSubstr(md, "SelfHash"));
    expect_true(!containsSubstr(md, "[SelfHash]("));
});

// ============================================================================
// Test 3: Full MathML matrices, mmultiscripts, mstyle/menclose/mspace & KaTeX/MathJax
// ============================================================================
test("html2md deep: MathML matrices, mmultiscripts, mstyle, menclose, KaTeX and MathJax extraction", () => {
    const alloc = std.testing.allocator;

    const html = "<p>Matrix: "
        ++ "<math><mfenced open=\"(\" close=\")\"><mtable>"
        ++ "<mtr><mtd><mn>1</mn></mtd><mtd><mn>2</mn></mtd></mtr>"
        ++ "<mtr><mtd><mn>3</mn></mtd><mtd><mn>4</mn></mtd></mtr>"
        ++ "</mtable></mfenced></p>"
        ++ "<p>BracketMatrix: "
        ++ "<math><mfenced open=\"[\" close=\"]\"><mtable>"
        ++ "<mtr><mtd><mi>a</mi></mtd><mtd><mi>b</mi></mtd></mtr>"
        ++ "</mtable></mfenced></p>"
        ++ "<p>Det: "
        ++ "<math><mfenced open=\"|\" close=\"|\"><mtable>"
        ++ "<mtr><mtd><mi>x</mi></mtd><mtd><mi>y</mi></mtd></mtr>"
        ++ "</mtable></mfenced></p>"
        ++ "<p>Multi: "
        ++ "<math><mmultiscripts><mi>F</mi><mn>1</mn><none/><mprescripts/><mn>2</mn><none/></mmultiscripts></math></p>"
        ++ "<p>Styled: "
        ++ "<math><mstyle mathvariant=\"bold\"><mi>v</mi></mstyle><mspace width=\"1em\"/><mpadded><menclose notation=\"box\"><mi>x</mi></menclose></mpadded></math></p>"
        ++ "<p>KaTeX: "
        ++ "<span class=\"katex\"><span class=\"katex-mathml\"><math><semantics><mrow><mi>a</mi></mrow>"
        ++ "<annotation encoding=\"application/x-tex\">\\alpha + \\beta</annotation></semantics></math></span>"
        ++ "<span class=\"katex-html\" aria-hidden=\"true\">alpha + beta visual dup</span></span></p>"
        ++ "<div class=\"MathJax_Display\" data-tex=\"\\sum_{i=1}^n i = \\frac{n(n+1)}{2}\">rendered svg</div>"
        ++ "<p>Inline script tex: <script type=\"math/tex\">a^2 + b^2 = c^2</script></p>"
        ++ "<script type=\"math/tex; mode=display\">\\int_0^1 x\\,dx = \\frac{1}{2}</script>";

    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "$\\begin{pmatrix}1 & 2 \\\\ 3 & 4\\end{pmatrix}$"));
    expect_true(containsSubstr(md, "$\\begin{bmatrix}a & b\\end{bmatrix}$"));
    expect_true(containsSubstr(md, "$\\begin{vmatrix}x & y\\end{vmatrix}$"));
    expect_true(containsSubstr(md, "${}_{2}F_{1}$"));
    expect_true(containsSubstr(md, "$\\mathbf{v}\\quad\\boxed{x}$"));
    expect_true(containsSubstr(md, "$\\alpha + \\beta$"));
    expect_true(!containsSubstr(md, "visual dup"));
    expect_true(containsSubstr(md, "$$\\sum_{i=1}^n i = \\frac{n(n+1)}{2}$$"));
    expect_true(containsSubstr(md, "$a^2 + b^2 = c^2$"));
    expect_true(containsSubstr(md, "$$\\int_0^1 x\\,dx = \\frac{1}{2}$$"));
});

// ============================================================================
// Test 4: Form control extraction
// ============================================================================
test("html2md deep: form controls, checkbox/radio states, select/option, textarea, button, meter, progress", () => {
    const alloc = std.testing.allocator;

    const html = "<form>"
        ++ "<fieldset>"
        ++ "<legend>Account Settings</legend>"
        ++ "<p><label>Username: <input type=\"text\" value=\"alice\"></label></p>"
        ++ "<p><label>Email: <input type=\"email\" placeholder=\"Enter email\"></label></p>"
        ++ "<input type=\"password\" value=\"super_secret_pw\">"
        ++ "<input type=\"hidden\" name=\"csrf\" value=\"hidden_token_123\">"
        ++ "<p><label><input type=\"checkbox\" checked> Subscribe</label></p>"
        ++ "<p><label><input type=\"checkbox\"> SMS Alerts</label></p>"
        ++ "<p><label><input type=\"radio\" checked> Plan Pro</label> <label><input type=\"radio\"> Plan Free</label></p>"
        ++ "<p>Role: <select><optgroup label=\"Staff\"><option>Viewer</option><option selected>Maintainer</option></optgroup></select></p>"
        ++ "<p>Bio: <textarea>Systems engineer</textarea></p>"
        ++ "<p>Quota: <meter value=\"75\" max=\"100\">75%</meter> Upload: <progress value=\"40\" max=\"100\">40%</progress></p>"
        ++ "<p><button type=\"submit\">Save Changes</button> <input type=\"submit\" value=\"Apply\"></p>"
        ++ "</fieldset>"
        ++ "</form>";

    const md = htmlToMarkdownDefault(alloc, html)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "**Account Settings**"));
    expect_true(containsSubstr(md, "Username: alice"));
    expect_true(containsSubstr(md, "Email: [Enter email]"));
    // Password and hidden inputs must be excluded
    expect_true(!containsSubstr(md, "super_secret_pw"));
    expect_true(!containsSubstr(md, "hidden_token_123"));
    // Checkbox & radio states
    expect_true(containsSubstr(md, "[x] Subscribe"));
    expect_true(containsSubstr(md, "[ ] SMS Alerts"));
    expect_true(containsSubstr(md, "[x] Plan Pro"));
    expect_true(containsSubstr(md, "[ ] Plan Free"));
    // Select, textarea, meter, progress, buttons
    expect_true(containsSubstr(md, "Role: Maintainer"));
    expect_true(containsSubstr(md, "Bio: Systems engineer"));
    expect_true(containsSubstr(md, "Quota: 75/100"));
    expect_true(containsSubstr(md, "Upload: 40/100"));
    expect_true(containsSubstr(md, "[Save Changes]"));
    expect_true(containsSubstr(md, "[Apply]"));
});

// ============================================================================
// Test 5: Media & lazy-loading extraction
// ============================================================================
test("html2md deep: lazy-loading img, highest-res srcset, picture, figure, video, audio, iframe", () => {
    const alloc = std.testing.allocator;

    // Direct unit check for srcset selection
    const best_w = selectBestSrcsetUrl("/img-400.jpg 400w, /img-1600.jpg 1600w, /img-800.jpg 800w");
    expect_true(best_w != null && strEq(best_w.?, "/img-1600.jpg"));

    const best_x = selectBestSrcsetUrl("/icon.png 1x, /icon@3x.png 3x, /icon@2x.png 2x");
    expect_true(best_x != null && strEq(best_x.?, "/icon@3x.png"));

    const html = "<p><img src=\"data:image/gif;base64,R0lGODlhAQABAAAAACw=\" data-src=\"/assets/real.jpg\" alt=\"Real Photo\"></p>"
        ++ "<p><img src=\"/static/spacer.gif\" data-lazy-src=\"/assets/lazy.webp\" alt=\"Lazy Img\"></p>"
        ++ "<p><img srcset=\"/hero-640.jpg 640w, /hero-1920.jpg 1920w\" src=\"/hero-640.jpg\" alt=\"Hero\"></p>"
        ++ "<figure>"
        ++ "<picture>"
        ++ "<source srcset=\"/scenic-1x.avif 1x, /scenic-2x.avif 2x\" type=\"image/avif\">"
        ++ "<img src=\"/scenic.jpg\" alt=\"Mountain\">"
        ++ "</picture>"
        ++ "<figcaption>Figure 1: Alpine Peak</figcaption>"
        ++ "</figure>"
        ++ "<video poster=\"/video/thumb.jpg\" src=\"/video/demo.mp4\" title=\"Product Demo\">"
        ++ "<source src=\"/video/demo.webm\" type=\"video/webm\">"
        ++ "</video>"
        ++ "<audio src=\"/audio/ep1.mp3\" aria-label=\"Episode 1\"></audio>"
        ++ "<iframe src=\"https://charts.example.com/embed/42\" title=\"Quarterly Chart\"></iframe>";

    const opts = Html2MdOptions{ base_url: "https://media.example.com/blog/post" };
    const md = htmlToMarkdown(alloc, html, opts)?;
    defer alloc.free(md);

    expect_true(containsSubstr(md, "![Real Photo](https://media.example.com/assets/real.jpg)"));
    expect_true(containsSubstr(md, "![Lazy Img](https://media.example.com/assets/lazy.webp)"));
    expect_true(containsSubstr(md, "![Hero](https://media.example.com/hero-1920.jpg)"));
    expect_true(containsSubstr(md, "![Mountain](https://media.example.com/scenic-2x.avif)"));
    expect_true(containsSubstr(md, "Figure 1: Alpine Peak"));
    expect_true(containsSubstr(md, "![Product Demo poster](https://media.example.com/video/thumb.jpg)"));
    expect_true(containsSubstr(md, "[Product Demo](https://media.example.com/video/demo.mp4)"));
    expect_true(containsSubstr(md, "[Product Demo](https://media.example.com/video/demo.webm)"));
    expect_true(containsSubstr(md, "[Episode 1](https://media.example.com/audio/ep1.mp3)"));
    expect_true(containsSubstr(md, "[Quarterly Chart](https://charts.example.com/embed/42)"));
});
