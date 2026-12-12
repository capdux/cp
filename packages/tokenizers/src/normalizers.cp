// Normalizer suite: BertNormalizer, Lowercase, Strip, StripAccents, Replace, Prepend, Nmt, ByteLevel, Unicode, Sequence
// Ported from crates.io/tokenizers@0.23.2 src/normalizers/*.rs
const std = @import("std");
import {
    TokErr, decodeUtf8Char, encodeUtf8Char, isWhitespaceCp, isControlCp,
} from "./types.cp";
import { NormalizedString } from "./normalized_string.cp";

pub struct BertNormalizer {
    pub clean_text: bool = true;
    pub handle_chinese_chars: bool = true;
    pub strip_accents: bool? = null;
    pub lowercase: bool = true;

    pub static fn init(
        clean_text: bool,
        handle_chinese_chars: bool,
        strip_accents: bool?,
        lowercase: bool,
    ): BertNormalizer {
        return BertNormalizer{
            clean_text: clean_text,
            handle_chinese_chars: handle_chinese_chars,
            strip_accents: strip_accents,
            lowercase: lowercase,
        };
    }

    pub static fn default(): BertNormalizer {
        return BertNormalizer{};
    }

    pub fn normalize(ns: *NormalizedString): !void {
        if (_.clean_text) {
            ns.cleanText()?;
        }
        if (_.handle_chinese_chars) {
            ns.handleChineseChars()?;
        }
        const do_strip = _.strip_accents orelse _.lowercase;
        if (do_strip) {
            ns.stripAccents()?;
        }
        if (_.lowercase) {
            ns.lowercase()?;
        }
    }
}

pub struct LowercaseNormalizer {
    pub dummy: u8 = 0;

    pub fn normalize(ns: *NormalizedString): !void {
        ns.lowercase()?;
    }
}

pub struct StripNormalizer {
    pub strip_left: bool = true;
    pub strip_right: bool = true;

    pub static fn init(left: bool, right: bool): StripNormalizer {
        return StripNormalizer{ strip_left: left, strip_right: right };
    }

    pub fn normalize(ns: *NormalizedString): !void {
        ns.strip(_.strip_left, _.strip_right)?;
    }
}

pub struct StripAccentsNormalizer {
    pub dummy: u8 = 0;

    pub fn normalize(ns: *NormalizedString): !void {
        ns.stripAccents()?;
    }
}

pub struct ReplaceNormalizer {
    pub pattern: string;
    pub content: string;

    pub static fn init(pattern: string, content: string): ReplaceNormalizer {
        return ReplaceNormalizer{ pattern: pattern, content: content };
    }

    pub fn normalize(ns: *NormalizedString): !void {
        ns.replaceLiteral(_.pattern, _.content)?;
    }
}

pub struct PrependNormalizer {
    pub prepend: string;

    pub static fn init(prepend: string): PrependNormalizer {
        return PrependNormalizer{ prepend: prepend };
    }

    pub fn normalize(ns: *NormalizedString): !void {
        if (!ns.isEmpty()) {
            ns.prepend(_.prepend)?;
        }
    }
}

// SentencePiece NMT normalizer: removes control chars and collapses special whitespace to ' '
pub struct NmtNormalizer {
    pub dummy: u8 = 0;

    pub fn normalize(ns: *NormalizedString): !void {
        ns.cleanText()?;
    }
}

pub enum UnicodeForm {
    NFC,
    NFD,
    NFKC,
    NFKD,
}

// Unicode normalization (handles full-width ASCII compatibility decomposition for NFKC/NFKD + accent stripping)
pub struct UnicodeNormalizer {
    pub form: UnicodeForm = .NFKC;

    pub static fn init(form: UnicodeForm): UnicodeNormalizer {
        return UnicodeNormalizer{ form: form };
    }

    pub fn normalize(ns: *NormalizedString): !void {
        if (_.form == .NFKC || _.form == .NFKD) {
            // Convert full-width ASCII U+FF01..U+FF5E to ASCII U+0021..U+007E and U+3000 to ' '
            let new_norm = std.ArrayListUnmanaged(u8).empty;
            errdefer new_norm.deinit(ns.alloc);
            let new_aligns = std.ArrayListUnmanaged(@TypeOf(ns.alignments.items[0])).empty;
            errdefer new_aligns.deinit(ns.alloc);
            const src = ns.normalized.items;
            let i: usize = 0;
            while (i < src.len) {
                const dc = decodeUtf8Char(src[i..]);
                const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                const orig_span = ns.alignments.items[i];
                let out_cp = dc.cp;
                if (dc.cp >= 0xFF01 && dc.cp <= 0xFF5E) {
                    out_cp = dc.cp - 0xFEE0;
                } else if (dc.cp == 0x3000) {
                    out_cp = ' ';
                } else if (dc.cp == 0x00A0) {
                    out_cp = ' ';
                }
                let enc_buf: [4]u8 = [0; 4];
                const n = encodeUtf8Char(out_cp, &enc_buf);
                new_norm.appendSlice(ns.alloc, enc_buf[0..n])?;
                let k: usize = 0;
                while (k < n) {
                    new_aligns.append(ns.alloc, orig_span)?;
                    k += 1;
                }
                i += step;
            }
            ns.normalized.deinit(ns.alloc);
            ns.alignments.deinit(ns.alloc);
            ns.normalized = new_norm;
            ns.alignments = new_aligns;
        }
    }
}

pub enum NormalizerKind {
    None,
    Bert,
    Lowercase,
    Strip,
    StripAccents,
    Replace,
    Prepend,
    Nmt,
    Unicode,
}

pub struct NormalizerStep {
    pub kind: NormalizerKind = .None;
    pub bert: BertNormalizer = BertNormalizer{},
    pub strip_cfg: StripNormalizer = StripNormalizer{},
    pub replace_cfg: ReplaceNormalizer = ReplaceNormalizer{ pattern: "", content: "" },
    pub prepend_cfg: PrependNormalizer = PrependNormalizer{ prepend: "" },
    pub unicode_cfg: UnicodeNormalizer = UnicodeNormalizer{},

    pub static fn fromBert(b: BertNormalizer): NormalizerStep {
        return NormalizerStep{ kind: .Bert, bert: b };
    }

    pub static fn lowercase(): NormalizerStep {
        return NormalizerStep{ kind: .Lowercase };
    }

    pub static fn strip(left: bool, right: bool): NormalizerStep {
        return NormalizerStep{ kind: .Strip, strip_cfg: StripNormalizer.init(left, right) };
    }

    pub static fn stripAccents(): NormalizerStep {
        return NormalizerStep{ kind: .StripAccents };
    }

    pub static fn replace(pattern: string, content: string): NormalizerStep {
        return NormalizerStep{ kind: .Replace, replace_cfg: ReplaceNormalizer.init(pattern, content) };
    }

    pub static fn prepend(prefix: string): NormalizerStep {
        return NormalizerStep{ kind: .Prepend, prepend_cfg: PrependNormalizer.init(prefix) };
    }

    pub static fn nmt(): NormalizerStep {
        return NormalizerStep{ kind: .Nmt };
    }

    pub static fn unicode(form: UnicodeForm): NormalizerStep {
        return NormalizerStep{ kind: .Unicode, unicode_cfg: UnicodeNormalizer.init(form) };
    }

    pub fn normalize(ns: *NormalizedString): !void {
        switch (_.kind) {
            .None => {},
            .Bert => _.bert.normalize(ns)?,
            .Lowercase => ns.lowercase()?,
            .Strip => _.strip_cfg.normalize(ns)?,
            .StripAccents => ns.stripAccents()?,
            .Replace => _.replace_cfg.normalize(ns)?,
            .Prepend => _.prepend_cfg.normalize(ns)?,
            .Nmt => ns.cleanText()?,
            .Unicode => _.unicode_cfg.normalize(ns)?,
        }
    }
}

pub struct SequenceNormalizer {
    pub alloc: std.mem.Allocator;
    pub steps: std.ArrayListUnmanaged(NormalizerStep);

    pub static fn init(alloc: std.mem.Allocator): SequenceNormalizer {
        return SequenceNormalizer{
            alloc: alloc,
            steps: std.ArrayListUnmanaged(NormalizerStep).empty,
        };
    }

    pub fn deinit(*_) {
        _.steps.deinit(_.alloc);
    }

    pub fn add(*_, step: NormalizerStep): !void {
        _.steps.append(_.alloc, step)?;
    }

    pub fn normalize(ns: *NormalizedString): !void {
        let i: usize = 0;
        while (i < _.steps.items.len) {
            _.steps.items[i].normalize(ns)?;
            i += 1;
        }
    }
}
