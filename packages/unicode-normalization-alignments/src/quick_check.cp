// packages/unicode-normalization-alignments/src/quick_check.cp — UAX #15 QuickCheck & authoritative checks
const std = @import("std");
import { Decompositions } from "./decompose.cp";
import { canonicalCombiningClass } from "./lookups.cp";
import { Recompositions } from "./recompose.cp";
import { MAX_NONSTARTERS, classifyNonstarters } from "./stream_safe.cp";
import { qcNfc, qcNfkc, qcNfd, qcNfkd } from "./tables_qc.cp";
import { IsNormalized } from "./tables_types.cp";

enum QcForm {
    Nfc,
    Nfkc,
    Nfd,
    Nfkd,
}

fn evalQc(form: QcForm, ch: u21): IsNormalized {
    return switch (form) {
        .Nfc => qcNfc(ch),
        .Nfkc => qcNfkc(ch),
        .Nfd => qcNfd(ch),
        .Nfkd => qcNfkd(ch),
    };
}

fn quickCheck(s: []const u8, form: QcForm, stream_safe: bool): IsNormalized {
    let last_cc: u8 = 0;
    let nonstarter_count: usize = 0;
    let result = IsNormalized.Yes;

    let pos: usize = 0;
    while (pos < s.len) {
        const b = s[pos];
        if (b <= 0x7F) {
            last_cc = 0;
            nonstarter_count = 0;
            pos += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch return IsNormalized.No;
        if (pos + seq_len > s.len) return IsNormalized.No;
        const ch = std.unicode.utf8Decode(s[pos .. pos + seq_len]) catch return IsNormalized.No;
        pos += seq_len;

        const cc = canonicalCombiningClass(ch);
        if (last_cc > cc && cc != 0) {
            return IsNormalized.No;
        }
        switch (evalQc(form, ch)) {
            .Yes => {},
            .No => return IsNormalized.No,
            .Maybe => {
                result = IsNormalized.Maybe;
            },
        }
        if (stream_safe) {
            const decomp = classifyNonstarters(ch);
            if (nonstarter_count + decomp.leading_nonstarters > MAX_NONSTARTERS) {
                return IsNormalized.No;
            }
            if (decomp.leading_nonstarters == decomp.decomposition_len) {
                nonstarter_count += decomp.decomposition_len;
            } else {
                nonstarter_count = decomp.trailing_nonstarters;
            }
        }
        last_cc = cc;
    }
    return result;
}

/// Quickly checks if `s` is in NFC (may return `Maybe`).
pub fn isNfcQuick(s: []const u8): IsNormalized {
    return quickCheck(s, QcForm.Nfc, false);
}

/// Quickly checks if `s` is in NFKC (may return `Maybe`).
pub fn isNfkcQuick(s: []const u8): IsNormalized {
    return quickCheck(s, QcForm.Nfkc, false);
}

/// Quickly checks if `s` is in NFD.
pub fn isNfdQuick(s: []const u8): IsNormalized {
    return quickCheck(s, QcForm.Nfd, false);
}

/// Quickly checks if `s` is in NFKD.
pub fn isNfkdQuick(s: []const u8): IsNormalized {
    return quickCheck(s, QcForm.Nfkd, false);
}

/// Quickly checks if `s` is Stream-Safe NFC.
pub fn isNfcStreamSafeQuick(s: []const u8): IsNormalized {
    return quickCheck(s, QcForm.Nfc, true);
}

/// Quickly checks if `s` is Stream-Safe NFD.
pub fn isNfdStreamSafeQuick(s: []const u8): IsNormalized {
    return quickCheck(s, QcForm.Nfd, true);
}

fn eqDecomp(allocator: std.mem.Allocator, s: []const u8, it: *Decompositions): !bool {
    let view = std.unicode.Utf8View.init(s) catch return false;
    let raw_it = view.iterator();
    while (true) {
        const a = raw_it.nextCodepoint();
        const b = try it.next();
        if (a == null && b == null) return true;
        if (a == null || b == null) return false;
        if (a.? != b.?.ch) return false;
    }
}

fn eqRecomp(allocator: std.mem.Allocator, s: []const u8, it: *Recompositions): !bool {
    let view = std.unicode.Utf8View.init(s) catch return false;
    let raw_it = view.iterator();
    while (true) {
        const a = raw_it.nextCodepoint();
        const b = try it.next();
        if (a == null && b == null) return true;
        if (a == null || b == null) return false;
        if (a.? != b.?.ch) return false;
    }
}

/// Authoritatively checks if `s` is in NFC.
pub fn isNfc(allocator: std.mem.Allocator, s: []const u8): !bool {
    return switch (isNfcQuick(s)) {
        .Yes => true,
        .No => false,
        .Maybe => blk: {
            let it = Recompositions.initCanonical(allocator, s);
            defer it.deinit();
            break :blk try eqRecomp(allocator, s, &it);
        },
    };
}

/// Authoritatively checks if `s` is in NFKC.
pub fn isNfkc(allocator: std.mem.Allocator, s: []const u8): !bool {
    return switch (isNfkcQuick(s)) {
        .Yes => true,
        .No => false,
        .Maybe => blk: {
            let it = Recompositions.initCompatible(allocator, s);
            defer it.deinit();
            break :blk try eqRecomp(allocator, s, &it);
        },
    };
}

/// Authoritatively checks if `s` is in NFD.
pub fn isNfd(allocator: std.mem.Allocator, s: []const u8): !bool {
    return switch (isNfdQuick(s)) {
        .Yes => true,
        .No => false,
        .Maybe => blk: {
            let it = Decompositions.initCanonical(allocator, s);
            defer it.deinit();
            break :blk try eqDecomp(allocator, s, &it);
        },
    };
}

/// Authoritatively checks if `s` is in NFKD.
pub fn isNfkd(allocator: std.mem.Allocator, s: []const u8): !bool {
    return switch (isNfkdQuick(s)) {
        .Yes => true,
        .No => false,
        .Maybe => blk: {
            let it = Decompositions.initCompatible(allocator, s);
            defer it.deinit();
            break :blk try eqDecomp(allocator, s, &it);
        },
    };
}

/// Authoritatively checks if `s` is Stream-Safe NFC.
pub fn isNfcStreamSafe(allocator: std.mem.Allocator, s: []const u8): !bool {
    return switch (isNfcStreamSafeQuick(s)) {
        .Yes => true,
        .No => false,
        .Maybe => blk: {
            let it = Recompositions.initStreamSafeCanonical(allocator, s);
            defer it.deinit();
            break :blk try eqRecomp(allocator, s, &it);
        },
    };
}

/// Authoritatively checks if `s` is Stream-Safe NFD.
pub fn isNfdStreamSafe(allocator: std.mem.Allocator, s: []const u8): !bool {
    return switch (isNfdStreamSafeQuick(s)) {
        .Yes => true,
        .No => false,
        .Maybe => blk: {
            let it = Decompositions.initStreamSafeCanonical(allocator, s);
            defer it.deinit();
            break :blk try eqDecomp(allocator, s, &it);
        },
    };
}
