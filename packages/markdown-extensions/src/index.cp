// Source: npm/markdown-extensions@2.0.0 (https://github.com/sindresorhus/markdown-extensions, MIT) | Upstream LOC: 14 -> CP LOC: 14 (100.0%)
import { eqIgnoreCase, rfindByte } from "cap:ascii";

pub const markdownExtensions: [8]string = [
    "md", "markdown", "mdown", "mkdn", "mkd", "mdwn", "mkdown", "ron",
];

pub fn isMarkdownExtension(ext: string): bool {
    const clean = if (ext.len > 0 && ext[0] == '.') ext[1..ext.len] else ext;
    for (i of 0..markdownExtensions.len) { if (eqIgnoreCase(clean, markdownExtensions[i])) return true; }
    return false;
}

pub fn isMarkdownPath(path: string): bool { const dot = rfindByte(path, '.') ?? return false; return isMarkdownExtension(path[dot + 1 .. path.len]); }
