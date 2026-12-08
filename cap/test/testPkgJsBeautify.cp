import {
    beautify,
    js,
    css,
    html,
    js_beautify,
    css_beautify,
    html_beautify,
    defaultJsOptions,
    defaultCssOptions,
    defaultHtmlOptions,
    JsOptions,
    CssOptions,
    HtmlOptions,
    BraceStyle,
    WrapAttributes,
    IndentScripts,
    UrlencodedUnpacker,
    JavascriptObfuscatorUnpacker,
    PackerUnpacker,
    MyObfuscateUnpacker,
    unpackAll,
} from "../../packages/js-beautify/src/index.cp";
const std = @import("std");

fn testJsBeautify(alloc: std.mem.Allocator): !void {
    // 1. Default collapse brace style and 4-space indentation
    {
        const opts = defaultJsOptions();
        const out = try beautify(alloc, "if(a){b();c();}else{d();}", opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("if (a) {\n    b();\n    c();\n} else {\n    d();\n}", out);
    }

    // 2. Expand brace style and 2-space indentation
    {
        let opts = defaultJsOptions();
        opts.base.indent_size = 2;
        opts.brace_style = .Expand;
        const out = try js(alloc, "if(a){b();}else{c();}", opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("if (a)\n{\n  b();\n}\nelse\n{\n  c();\n}", out);
    }

    // 3. End-expand brace style
    {
        let opts = defaultJsOptions();
        opts.base.indent_size = 2;
        opts.brace_style = .EndExpand;
        const out = try js_beautify(alloc, "if(a){b();}else{c();}", opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("if (a) {\n  b();\n}\nelse {\n  c();\n}", out);
    }

    // 4. Preserve-inline brace style
    {
        let opts = defaultJsOptions();
        opts.setBraceStyleString("collapse,preserve-inline");
        const out = try js(alloc, "function f(){return {a:1,b:2};}", opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "{ a: 1, b: 2 }") != null);
    }

    // 5. Tab indentation and end_with_newline
    {
        let opts = defaultJsOptions();
        opts.base.indent_with_tabs = true;
        opts.base.end_with_newline = true;
        const out = try js(alloc, "function hi(){return 42;}", opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("function hi() {\n\treturn 42;\n}\n", out);
    }

    // 6. Line comments and javadoc block comments
    {
        const opts = defaultJsOptions();
        const src = "/**\n * Adds two numbers\n * @param a\n */\nfunction add(a,b){// sum\nreturn a+b;}";
        const out = try js(alloc, src, opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "/**\n * Adds two numbers\n * @param a\n */") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "// sum\n    return a + b;") != null);
    }

    // 7. Template strings and arrow functions
    {
        let opts = defaultJsOptions();
        opts.base.indent_size = 2;
        const src = "const greet=(name)=>{return `Hello, ${name}!`;};";
        const out = try js(alloc, src, opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("const greet = (name) => {\n  return `Hello, ${name}!`;\n};", out);
    }

    // 8. Directives: beautify ignore:start / ignore:end and preserve:start / preserve:end
    {
        const opts = defaultJsOptions();
        const src = "var a=1;\n/* beautify ignore:start */\nvar   b   =   2;\n/* beautify ignore:end */\nvar c=3;";
        const out = try js(alloc, src, opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "var a = 1;") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "var   b   =   2;") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "var c = 3;") != null);
    }

    // 9. Directives: beautify preserve:start / preserve:end
    {
        const opts = defaultJsOptions();
        const src = "var a=1;\n/* beautify preserve:start */\nvar  x  =  [1,2,3];\n/* beautify preserve:end */\nvar d=4;";
        const out = try js(alloc, src, opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "var  x  =  [1,2,3];") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "var d = 4;") != null);
    }

    // 10. Unescape strings and space_in_paren
    {
        let opts = defaultJsOptions();
        opts.unescape_strings = true;
        opts.space_in_paren = true;
        const out = try js(alloc, "fn(\"\\x41\\x42\");", opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("fn( \"AB\" );", out);
    }
}

fn testCssBeautify(alloc: std.mem.Allocator): !void {
    // 1. Selectors and rules with newline_between_rules
    {
        let opts = defaultCssOptions();
        opts.base.indent_size = 2;
        const out = try css(alloc, "h1,h2{color:red;margin:0;}p{font-size:14px;}", opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("h1,\nh2 {\n  color: red;\n  margin: 0;\n}\n\np {\n  font-size: 14px;\n}", out);
    }

    // 2. Media queries and nested rules
    {
        let opts = defaultCssOptions();
        opts.base.indent_size = 2;
        const out = try css_beautify(alloc, "@media screen and (max-width:600px){.box{display:block;}}", opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "@media screen and (max-width:600px) {") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "  .box {\n    display: block;\n  }") != null);
    }

    // 3. Space around combinator and expand brace style
    {
        let opts = defaultCssOptions();
        opts.base.indent_size = 2;
        opts.space_around_combinator = true;
        opts.brace_style = .Expand;
        const out = try css(alloc, "div>p+span{color:blue;}", opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("div > p + span\n{\n  color: blue;\n}", out);
    }

    // 4. Pseudo-elements, url(), and comments
    {
        let opts = defaultCssOptions();
        opts.base.indent_size = 2;
        const out = try css(alloc, "/* header */a:hover::after{background:url(img/bg.png);}", opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "/* header */") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "a:hover::after {") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "background: url(img/bg.png);") != null);
    }
}

fn testHtmlBeautify(alloc: std.mem.Allocator): !void {
    // 1. Nested tags, void tags, and attributes
    {
        let opts = defaultHtmlOptions();
        opts.base.indent_size = 2;
        const out = try html(alloc, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Hi</title></head><body><div class=\"main\"><p>Hello</p><br><img src=\"a.png\"></div></body></html>", opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "<!DOCTYPE html>") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "  <meta charset=\"utf-8\">") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "  <div class=\"main\">\n    <p>Hello</p><br><img src=\"a.png\">\n  </div>") != null);
    }

    // 2. Inline <script> and <style> beautification
    {
        let opts = defaultHtmlOptions();
        opts.base.indent_size = 2;
        const src = "<div><style>body{color:red;}</style><script>if(x){y();}</script></div>";
        const out = try html_beautify(alloc, src, opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "  <style>\n    body {\n      color: red;\n    }\n  </style>") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "  <script>\n    if (x) {\n      y();\n    }\n  </script>") != null);
    }

    // 3. Force attribute wrapping
    {
        let opts = defaultHtmlOptions();
        opts.base.indent_size = 2;
        opts.wrap_attributes = .Force;
        const out = try html(alloc, "<input type=\"text\" id=\"name\" value=\"ok\">", opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "<input type=\"text\"\n  id=\"name\"\n  value=\"ok\">") != null);
    }

    // 4. Preserve newlines and unformatted <pre>
    {
        let opts = defaultHtmlOptions();
        opts.base.indent_size = 2;
        opts.base.preserve_newlines = true;
        const out = try html(alloc, "<div>\n\n<pre>  raw   text\n    kept</pre></div>", opts);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "<pre>  raw   text\n    kept</pre>") != null);
    }

    // 5. Optional end tags (<li>)
    {
        let opts = defaultHtmlOptions();
        opts.base.indent_size = 2;
        const out = try html(alloc, "<ul><li>one<li>two</ul>", opts);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("<ul>\n  <li>one\n  <li>two\n</ul>", out);
    }
}

fn testUnpackers(alloc: std.mem.Allocator): !void {
    // 1. UrlencodedUnpacker
    try std.testing.expect(!UrlencodedUnpacker.detect(""));
    try std.testing.expect(!UrlencodedUnpacker.detect("var a = b"));
    try std.testing.expect(UrlencodedUnpacker.detect("var%20a=b"));
    {
        const unp1 = try UrlencodedUnpacker.unpack(alloc, "var%20a=b%2b1");
        defer alloc.free(unp1);
        try std.testing.expectEqualStrings("var a=b+1", unp1);

        const unp2 = try UrlencodedUnpacker.unpack(alloc, "var%20a+=+b%2B1");
        defer alloc.free(unp2);
        try std.testing.expectEqualStrings("var a = b+1", unp2);
    }

    // 2. JavascriptObfuscatorUnpacker
    try std.testing.expect(!JavascriptObfuscatorUnpacker.detect("var a = 1;"));
    try std.testing.expect(JavascriptObfuscatorUnpacker.detect("var _0x1234 = [\"a\", \"b\"];"));
    {
        const u = try JavascriptObfuscatorUnpacker.unpack(alloc, "var _0x1a2b = [\"\\x68\\x69\", \"world\"];alert(_0x1a2b[0]);");
        defer alloc.free(u);
        try std.testing.expectEqualStrings("alert('hi');", u);
    }

    // 3. PackerUnpacker
    {
        const pk = "eval(function(p,a,c,k,e,r){e=String;if(!''.replace(/^/,String)){while(c--)r[c]=k[c]||c;k=[function(e){return r[e]}];e=function(){return'\\\\w+'};c=1};while(c--)if(k[c])p=p.replace(new RegExp('\\\\b'+e(c)+'\\\\b','g'),k[c]);return p}('0 2=1',3,3,'var||a'.split('|'),0,{}))";
        try std.testing.expect(PackerUnpacker.detect(pk));
        const unpk = try PackerUnpacker.unpack(alloc, pk);
        defer alloc.free(unpk);
        try std.testing.expectEqualStrings("var a=1", unpk);

        const pk_broken = "eval(function(p,a,c,k,e,r){BORKBORK;return p}('0 2=1',3,3,'var||a'.split('|'),0,{}))";
        const unpk_broken = try PackerUnpacker.unpack(alloc, pk_broken);
        defer alloc.free(unpk_broken);
        try std.testing.expectEqualStrings(pk_broken, unpk_broken);
    }

    // 4. MyObfuscateUnpacker
    {
        const sample = "var _0O1='x';var _escape='alert%281%29';foo())));";
        try std.testing.expect(MyObfuscateUnpacker.detect(sample));
        const unpk = try MyObfuscateUnpacker.unpack(alloc, sample);
        defer alloc.free(unpk);
        try std.testing.expect(std.mem.indexOf(u8, unpk, "alert(1)") != null);
    }

    // 5. unpackAll
    {
        const u = try unpackAll(alloc, "var%20x=42");
        defer alloc.free(u);
        try std.testing.expectEqualStrings("var x=42", u);
    }
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testJsBeautify(alloc);
    try testCssBeautify(alloc);
    try testHtmlBeautify(alloc);
    try testUnpackers(alloc);
}
