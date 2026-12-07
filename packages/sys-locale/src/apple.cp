// Apple CoreFoundation & Web/WASM navigator.languages locale helpers.
// 1:1 port of `sys-locale/src/apple.rs` & `src/wasm.rs` data model & normalization.

import { Vec } from "cap:collections";
import { LocaleString, LocaleList } from "./unix.cp";

pub const kCFStringEncodingUTF8: u32 = 0x08000100;

/// Mirrors CoreFoundation `CFRange`.
pub struct CFRange {
    pub location: isize = 0;
    pub length: isize = 0;
}

/// Normalizes a slice of Apple `CFLocaleCopyPreferredLanguages` or Web `navigator.languages`
/// tags into a deduplicated `LocaleList`, stripping any trailing NUL bytes.
pub fn normalizeLanguageTags(tags: []const []const u8): LocaleList {
    let list = LocaleList.new();
    for (i of 0..tags.len) {
        let raw = tags[i];
        while (raw.len > 0 && raw[raw.len - 1] == 0) {
            raw = raw[0..raw.len - 1];
        }
        if (raw.len > 0) {
            list.pushUniqueSlice(raw);
        }
    }
    return list;
}

/// Parses an HTTP `Accept-Language` or comma-separated browser language list into a `LocaleList`,
/// stripping quality weights (`;q=...`) and surrounding ASCII whitespace.
pub fn parseBrowserLanguages(header: []const u8): LocaleList {
    let list = LocaleList.new();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= header.len) {
        if (i == header.len || header[i] == ',') {
            let seg = header[start..i];
            // Strip ;q=... parameter
            let semi: usize = 0;
            while (semi < seg.len && seg[semi] != ';') semi += 1;
            seg = seg[0..semi];
            // Trim ASCII whitespace
            while (seg.len > 0 && (seg[0] == ' ' || seg[0] == '\t')) seg = seg[1..seg.len];
            while (seg.len > 0 && (seg[seg.len - 1] == ' ' || seg[seg.len - 1] == '\t')) {
                seg = seg[0..seg.len - 1];
            }
            if (seg.len > 0 && !(seg.len == 1 && seg[0] == '*')) {
                list.pushUniqueSlice(seg);
            }
            start = i + 1;
        }
        i += 1;
    }
    return list;
}
