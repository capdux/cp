// `AddedVocabulary`: special & added token management, longest-match splitting, lstrip/rstrip/single_word
// Ported from crates.io/tokenizers@0.23.2 src/tokenizer/added_vocabulary.rs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { TokErr, Offsets, AddedToken, isAlnumCp, isWhitespaceCp, decodeUtf8Char } from "./types.cp";
import { NormalizedString } from "./normalized_string.cp";
import { PreTokenizedString, SplitPiece } from "./pre_tokenizers.cp";

pub struct AddedTokenEntry {
    pub id: u32;
    pub token: AddedToken;
}

pub struct AddedVocabulary {
    pub alloc: std.mem.Allocator;
    pub entries: std.ArrayListUnmanaged(AddedTokenEntry);
    pub content_to_id: std.StringHashMapUnmanaged(u32);
    pub id_to_idx: std.AutoHashMapUnmanaged(u32, usize);
    pub special_ids: std.AutoHashMapUnmanaged(u32, bool);

    pub static fn init(alloc: std.mem.Allocator): AddedVocabulary {
        return AddedVocabulary{
            alloc: alloc,
            entries: std.ArrayListUnmanaged(AddedTokenEntry).empty,
            content_to_id: std.StringHashMapUnmanaged(u32).empty,
            id_to_idx: std.AutoHashMapUnmanaged(u32, usize).empty,
            special_ids: std.AutoHashMapUnmanaged(u32, bool).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].token.deinit(_.alloc);
            i += 1;
        }
        _.entries.deinit(_.alloc);
        _.content_to_id.deinit(_.alloc);
        _.id_to_idx.deinit(_.alloc);
        _.special_ids.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn addToken(*_, tok: AddedToken, assigned_id: u32): !bool {
        if (_.content_to_id.contains(tok.content)) {
            return false;
        }
        const cloned = tok.clone(_.alloc)?;
        errdefer {
            let c = cloned;
            c.deinit(_.alloc);
        }
        const idx = _.entries.items.len;
        _.entries.append(_.alloc, AddedTokenEntry{ id: assigned_id, token: cloned })?;
        _.content_to_id.put(_.alloc, cloned.content, assigned_id)?;
        _.id_to_idx.put(_.alloc, assigned_id, idx)?;
        if (cloned.special) {
            _.special_ids.put(_.alloc, assigned_id, true)?;
        }
        return true;
    }

    pub fn tokenToId(content: string): u32? {
        return _.content_to_id.get(content);
    }

    pub fn idToToken(id: u32): string? {
        if (idx := _.id_to_idx.get(id)) {
            return _.entries.items[idx].token.content;
        }
        return null;
    }

    pub fn isSpecialToken(id: u32): bool {
        return _.special_ids.contains(id);
    }

    // Extract and split added/special tokens out of input text into a PreTokenizedString
    // using greedy longest-match-first scanning
    pub fn extractAndSplit(alloc: std.mem.Allocator, text: string): !PreTokenizedString {
        if (_.entries.items.len == 0) {
            return PreTokenizedString.init(alloc, text);
        }
        const orig = unsafe { alloc.dupe(u8, text) }?;
        errdefer { unsafe { alloc.free(orig); } }
        let splits = ManagedVec<SplitPiece>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < splits.items.len) {
                splits.items[k].deinit(alloc);
                k += 1;
            }
            splits.deinit();
        }

        let pos: usize = 0;
        let plain_start: usize = 0;
        while (pos < text.len) {
            let best_len: usize = 0;
            let best_idx: usize? = null;
            let ei: usize = 0;
            while (ei < _.entries.items.len) {
                const tok = _.entries.items[ei].token;
                const c = tok.content;
                if (c.len > best_len && pos + c.len <= text.len && std.mem.eql(u8, text[pos..(pos + c.len)], c)) {
                    let ok = true;
                    if (tok.single_word) {
                        if (pos > 0) {
                            const prev_dc = decodeUtf8Char(text[(pos - 1)..pos]);
                            if (isAlnumCp(prev_dc.cp)) { ok = false; }
                        }
                        if (ok && pos + c.len < text.len) {
                            const next_dc = decodeUtf8Char(text[(pos + c.len)..]);
                            if (isAlnumCp(next_dc.cp)) { ok = false; }
                        }
                    }
                    if (ok) {
                        best_len = c.len;
                        best_idx = ei;
                    }
                }
                ei += 1;
            }

            if (bi := best_idx) {
                const tok = _.entries.items[bi].token;
                let match_start = pos;
                let match_end = pos + best_len;
                if (tok.lstrip) {
                    while (match_start > plain_start && text[match_start - 1] == ' ') {
                        match_start -= 1;
                    }
                }
                if (tok.rstrip) {
                    while (match_end < text.len && text[match_end] == ' ') {
                        match_end += 1;
                    }
                }
                if (match_start > plain_start) {
                    let ns_plain = NormalizedString.init(alloc, text[plain_start..match_start])?;
                    ns_plain.original_shift = plain_start;
                    splits.push(SplitPiece.init(ns_plain))?;
                }
                let ns_tok = NormalizedString.init(alloc, tok.content)?;
                ns_tok.original_shift = match_start;
                let sp = SplitPiece.init(ns_tok);
                sp.is_special = true;
                splits.push(sp)?;
                pos = match_end;
                plain_start = match_end;
            } else {
                pos += 1;
            }
        }

        if (plain_start < text.len) {
            let ns_tail = NormalizedString.init(alloc, text[plain_start..text.len])?;
            ns_tail.original_shift = plain_start;
            splits.push(SplitPiece.init(ns_tail))?;
        }

        return PreTokenizedString{
            alloc: alloc,
            original: orig,
            splits: splits,
        };
    }
}
