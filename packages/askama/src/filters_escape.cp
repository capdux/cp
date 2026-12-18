// askama/src/filters_escape.cp — Escaper (Html/Text), Safe, Unsafe, MaybeSafe, HtmlSafeOutput, auto-escaping.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/filters/escape.rs`).

import { CpVec } from "cap:collections";
import { appendStr } from "./error.cp";
import { writeEscapedHtmlStr, writeEscapedHtmlNamedStr } from "./html.cp";

pub enum EscaperKind {
    Html,
    HtmlNamed,
    Text,
}

pub enum SafetyKind {
    Safe,
    NeedsEscaping,
}

pub struct MaybeSafe {
    kind: SafetyKind = SafetyKind.NeedsEscaping;
    text: []const u8 = "";

    pub static fn safe(s: []const u8): MaybeSafe {
        return MaybeSafe{ kind: SafetyKind.Safe, text: s };
    }

    pub static fn needsEscaping(s: []const u8): MaybeSafe {
        return MaybeSafe{ kind: SafetyKind.NeedsEscaping, text: s };
    }

    pub fn isSafe(): bool {
        return _.kind == SafetyKind.Safe;
    }

    pub fn asStr(): []const u8 {
        return _.text;
    }

    pub fn writeEscaped(out: *CpVec<u8>, escaper: EscaperKind) {
        if (_.kind == SafetyKind.Safe) {
            appendStr(out, _.text);
            return;
        }
        escapeInto(out, _.text, escaper);
    }
}

pub struct Safe {
    text: []const u8 = "";

    pub static fn new(s: []const u8): Safe {
        return Safe{ text: s };
    }

    pub fn asStr(): []const u8 {
        return _.text;
    }

    pub fn writeTo(out: *CpVec<u8>) {
        appendStr(out, _.text);
    }

    pub fn intoMaybeSafe(): MaybeSafe {
        return MaybeSafe.safe(_.text);
    }
}

pub struct Unsafe {
    text: []const u8 = "";

    pub static fn new(s: []const u8): Unsafe {
        return Unsafe{ text: s };
    }

    pub fn asStr(): []const u8 {
        return _.text;
    }

    pub fn intoMaybeSafe(): MaybeSafe {
        return MaybeSafe.needsEscaping(_.text);
    }
}

pub struct HtmlSafeOutput {
    text: []const u8 = "";

    pub static fn new(s: []const u8): HtmlSafeOutput {
        return HtmlSafeOutput{ text: s };
    }

    pub fn asStr(): []const u8 {
        return _.text;
    }

    pub fn writeTo(out: *CpVec<u8>) {
        appendStr(out, _.text);
    }
}

pub fn escapeInto(out: *CpVec<u8>, text: []const u8, escaper: EscaperKind) {
    match (escaper) {
        EscaperKind.Html => writeEscapedHtmlStr(out, text),
        EscaperKind.HtmlNamed => writeEscapedHtmlNamedStr(out, text),
        EscaperKind.Text => appendStr(out, text),
    }
}

pub fn escape(text: []const u8, escaper: EscaperKind): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(text.len);
    escapeInto(*out, text, escaper);
    return out;
}

pub fn escapeShort(text: []const u8, escaper: EscaperKind): CpVec<u8> {
    return escape(text, escaper);
}

pub fn safe(text: []const u8): Safe {
    return Safe.new(text);
}

pub fn autoEscapeInto(out: *CpVec<u8>, value: MaybeSafe, escaper: EscaperKind) {
    value.writeEscaped(out, escaper);
}
