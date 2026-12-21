// High-level `Tokenizer` pipeline combining Normalizer -> PreTokenizer -> Model -> PostProcessor -> Padding/Truncation -> Decoder
// Ported from crates.io/tokenizers@0.23.2 src/tokenizer/{mod,serialization}.rs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { TokErr, Offsets, Token, AddedToken } from "./types.cp";
import { NormalizedString } from "./normalized_string.cp";
import { Encoding } from "./encoding.cp";
import { SequenceNormalizer, NormalizerStep } from "./normalizers.cp";
import { PreTokenizedString, PreTokenizer } from "./pre_tokenizers.cp";
import { BPE } from "./bpe.cp";
import { WordPiece, WordLevel } from "./wordpiece.cp";
import { Unigram } from "./unigram.cp";
import { AddedVocabulary } from "./added_vocabulary.cp";
import { BertProcessing, RobertaProcessing, TemplateProcessing } from "./processors.cp";
import { Decoder } from "./decoders.cp";
import { PaddingParams, TruncationParams, padEncodings, truncateEncodings } from "./padding_truncation.cp";

pub enum ModelKind {
    Bpe,
    WordPiece,
    WordLevel,
    Unigram,
}

pub enum PostProcessorKind {
    None,
    Bert,
    Roberta,
    Template,
}

pub struct Tokenizer {
    pub alloc: std.mem.Allocator;
    pub model_kind: ModelKind;
    pub bpe: BPE? = null;
    pub wordpiece: WordPiece? = null;
    pub wordlevel: WordLevel? = null;
    pub unigram: Unigram? = null;
    pub normalizer: SequenceNormalizer;
    pub pre_tokenizer: PreTokenizer = PreTokenizer{};
    pub added_vocab: AddedVocabulary;
    pub post_processor_kind: PostProcessorKind = .None;
    pub bert_proc: BertProcessing? = null;
    pub roberta_proc: RobertaProcessing? = null;
    pub template_proc: TemplateProcessing? = null;
    pub decoder: Decoder = Decoder{};
    pub padding: PaddingParams? = null;
    pub truncation: TruncationParams? = null;

    pub static fn fromBpe(alloc: std.mem.Allocator, model: BPE): Tokenizer {
        return Tokenizer{
            alloc: alloc,
            model_kind: .Bpe,
            bpe: model,
            normalizer: SequenceNormalizer.init(alloc),
            added_vocab: AddedVocabulary.init(alloc),
        };
    }

    pub static fn fromWordPiece(alloc: std.mem.Allocator, model: WordPiece): Tokenizer {
        return Tokenizer{
            alloc: alloc,
            model_kind: .WordPiece,
            wordpiece: model,
            normalizer: SequenceNormalizer.init(alloc),
            added_vocab: AddedVocabulary.init(alloc),
        };
    }

    pub static fn fromWordLevel(alloc: std.mem.Allocator, model: WordLevel): Tokenizer {
        return Tokenizer{
            alloc: alloc,
            model_kind: .WordLevel,
            wordlevel: model,
            normalizer: SequenceNormalizer.init(alloc),
            added_vocab: AddedVocabulary.init(alloc),
        };
    }

    pub static fn fromUnigram(alloc: std.mem.Allocator, model: Unigram): Tokenizer {
        return Tokenizer{
            alloc: alloc,
            model_kind: .Unigram,
            unigram: model,
            normalizer: SequenceNormalizer.init(alloc),
            added_vocab: AddedVocabulary.init(alloc),
        };
    }

    pub fn deinit(*_) {
        if (m := _.bpe) {
            let mm = m;
            mm.deinit();
        }
        if (m := _.wordpiece) {
            let mm = m;
            mm.deinit();
        }
        if (m := _.wordlevel) {
            let mm = m;
            mm.deinit();
        }
        if (m := _.unigram) {
            let mm = m;
            mm.deinit();
        }
        _.normalizer.deinit();
        _.added_vocab.deinit();
        if (tp := _.template_proc) {
            let tpm = tp;
            tpm.deinit();
        }
    }

    pub fn addNormalizer(*_, step: NormalizerStep): !void {
        _.normalizer.add(step)?;
    }

    pub fn setPreTokenizer(*_, pt: PreTokenizer) {
        _.pre_tokenizer = pt;
    }

    pub fn setBertPostProcessor(*_, bp: BertProcessing) {
        _.post_processor_kind = .Bert;
        _.bert_proc = bp;
    }

    pub fn setRobertaPostProcessor(*_, rp: RobertaProcessing) {
        _.post_processor_kind = .Roberta;
        _.roberta_proc = rp;
    }

    pub fn setTemplatePostProcessor(*_, tp: TemplateProcessing) {
        _.post_processor_kind = .Template;
        _.template_proc = tp;
    }

    pub fn setDecoder(*_, dec_cfg: Decoder) {
        _.decoder = dec_cfg;
    }

    pub fn withPadding(*_, params: PaddingParams?) {
        _.padding = params;
    }

    pub fn withTruncation(*_, params: TruncationParams?) {
        _.truncation = params;
    }

    pub fn getBaseVocabSize(): usize {
        return switch (_.model_kind) {
            .Bpe => if (m := _.bpe) m.getVocabSize() else 0,
            .WordPiece => if (m := _.wordpiece) m.getVocabSize() else 0,
            .WordLevel => if (m := _.wordlevel) m.getVocabSize() else 0,
            .Unigram => if (m := _.unigram) m.getVocabSize() else 0,
        };
    }

    pub fn getVocabSize(with_added_tokens: bool): usize {
        const base = _.getBaseVocabSize();
        return if (with_added_tokens) base + _.added_vocab.len() else base;
    }

    pub fn tokenToId(token: string): u32? {
        if (aid := _.added_vocab.tokenToId(token)) {
            return aid;
        }
        return switch (_.model_kind) {
            .Bpe => if (m := _.bpe) m.tokenToId(token) else null,
            .WordPiece => if (m := _.wordpiece) m.tokenToId(token) else null,
            .WordLevel => if (m := _.wordlevel) m.tokenToId(token) else null,
            .Unigram => if (m := _.unigram) m.tokenToId(token) else null,
        };
    }

    pub fn idToToken(id: u32): string? {
        if (atok := _.added_vocab.idToToken(id)) {
            return atok;
        }
        return switch (_.model_kind) {
            .Bpe => if (m := _.bpe) m.idToToken(id) else null,
            .WordPiece => if (m := _.wordpiece) m.idToToken(id) else null,
            .WordLevel => if (m := _.wordlevel) m.idToToken(id) else null,
            .Unigram => if (m := _.unigram) m.idToToken(id) else null,
        };
    }

    pub fn addSpecialTokens(*_, tokens: []const string): !usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < tokens.len) {
            if (_.tokenToId(tokens[i]) == null) {
                const next_id = _.getVocabSize(true) as u32;
                let at = AddedToken.init(_.alloc, tokens[i], true)?;
                defer at.deinit(_.alloc);
                if (_.added_vocab.addToken(at, next_id)?) {
                    added += 1;
                }
            }
            i += 1;
        }
        return added;
    }

    fn tokenizePiece(alloc: std.mem.Allocator, piece: string): ![]Token {
        return switch (_.model_kind) {
            .Bpe => if (m := _.bpe) m.tokenize(alloc, piece) else TokErr.InvalidVocab,
            .WordPiece => if (m := _.wordpiece) m.tokenize(alloc, piece) else TokErr.InvalidVocab,
            .WordLevel => if (m := _.wordlevel) m.tokenize(alloc, piece) else TokErr.InvalidVocab,
            .Unigram => if (m := _.unigram) m.tokenize(alloc, piece) else TokErr.InvalidVocab,
        };
    }

    fn encodeSingleRaw(alloc: std.mem.Allocator, text: string, type_id: u32): !Encoding {
        let pts = _.added_vocab.extractAndSplit(alloc, text)?;
        defer pts.deinit();

        // Normalize non-special splits
        let si: usize = 0;
        while (si < pts.splits.items.len) {
            if (!pts.splits.items[si].is_special) {
                _.normalizer.normalize(&pts.splits.items[si].normalized)?;
            }
            si += 1;
        }

        // Pre-tokenize
        _.pre_tokenizer.preTokenize(&pts)?;

        let enc = Encoding.init(alloc);
        errdefer enc.deinit();

        let word_idx: u32 = 0;
        si = 0;
        while (si < pts.splits.items.len) {
            const sp = &pts.splits.items[si];
            const piece_text = sp.normalized.get();
            if (piece_text.len == 0) {
                si += 1;
                continue;
            }
            if (sp.is_special) {
                if (sid := _.added_vocab.tokenToId(piece_text)) {
                    const orig_off = sp.normalized.originalOffsets();
                    enc.push(sid, piece_text, orig_off, type_id, null, true, 1)?;
                }
                si += 1;
                continue;
            }
            const toks = _.tokenizePiece(alloc, piece_text)?;
            defer {
                let ti: usize = 0;
                while (ti < toks.len) {
                    let t = toks[ti];
                    t.deinit(alloc);
                    ti += 1;
                }
                unsafe { alloc.free(toks); }
            }
            let ti: usize = 0;
            while (ti < toks.len) {
                const tok = toks[ti];
                const orig_off = sp.normalized.convertOffsets(tok.offsets);
                enc.push(tok.id, tok.value, orig_off, type_id, word_idx, false, 1)?;
                ti += 1;
            }
            word_idx += 1;
            si += 1;
        }
        return enc;
    }

    pub fn encode(alloc: std.mem.Allocator, text: string, add_special_tokens: bool): !Encoding {
        return _.encodePair(alloc, text, null, add_special_tokens);
    }

    pub fn encodePair(
        alloc: std.mem.Allocator,
        text_a: string,
        text_b: string?,
        add_special_tokens: bool,
    ): !Encoding {
        let enc_a = _.encodeSingleRaw(alloc, text_a, 0)?;
        errdefer enc_a.deinit();
        let enc_b: Encoding? = null;
        if (tb := text_b) {
            enc_b = _.encodeSingleRaw(alloc, tb, 1)?;
        }
        errdefer {
            if (eb := enc_b) {
                let ebm = eb;
                ebm.deinit();
            }
        }

        // Apply truncation before post-processing (accounting for added special tokens)
        if (trunc := _.truncation) {
            let eff_trunc = trunc;
            let added_n: usize = 0;
            if (add_special_tokens) {
                switch (_.post_processor_kind) {
                    .Bert => {
                        if (bp := _.bert_proc) { added_n = bp.addedTokens(enc_b != null); }
                    },
                    .Roberta => {
                        if (rp := _.roberta_proc) { added_n = rp.addedTokens(enc_b != null); }
                    },
                    else => {},
                }
            }
            eff_trunc.max_length = if (trunc.max_length > added_n) trunc.max_length - added_n else 0;
            truncateEncodings(&enc_a, &enc_b, eff_trunc)?;
        }

        // Post-process
        let final_enc = Encoding.init(alloc);
        switch (_.post_processor_kind) {
            .None => {
                final_enc.mergeWith(&enc_a, false)?;
                final_enc.setSequenceId(0)?;
                if (eb := enc_b) {
                    final_enc.mergeWith(&eb, false)?;
                }
            },
            .Bert => {
                if (bp := _.bert_proc) {
                    final_enc = bp.process(alloc, &enc_a, &enc_b, add_special_tokens)?;
                }
            },
            .Roberta => {
                if (rp := _.roberta_proc) {
                    final_enc = rp.process(alloc, &enc_a, &enc_b, add_special_tokens)?;
                }
            },
            .Template => {
                if (tp := _.template_proc) {
                    final_enc = tp.process(alloc, &enc_a, &enc_b, add_special_tokens)?;
                }
            },
        }
        enc_a.deinit();
        if (eb := enc_b) {
            let ebm = eb;
            ebm.deinit();
        }

        if (pad_cfg := _.padding) {
            let arr: [1]Encoding = [final_enc];
            padEncodings(&arr, pad_cfg)?;
            final_enc = arr[0];
        }
        return final_enc;
    }

    pub fn encodeBatch(
        alloc: std.mem.Allocator,
        texts: []const string,
        add_special_tokens: bool,
    ): ![]Encoding {
        let out = unsafe { alloc.alloc(Encoding, texts.len) }?;
        let count: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < count) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }
        while (count < texts.len) {
            out[count] = _.encode(alloc, texts[count], add_special_tokens)?;
            count += 1;
        }
        if (pad_cfg := _.padding) {
            padEncodings(out, pad_cfg)?;
        }
        return out;
    }

    pub fn decode(alloc: std.mem.Allocator, ids: []const u32, skip_special_tokens: bool): ![]u8 {
        let tok_slices = ManagedVec<[]const u8>.init(alloc);
        let i: usize = 0;
        while (i < ids.len) {
            const id = ids[i];
            if (skip_special_tokens && _.added_vocab.isSpecialToken(id)) {
                i += 1;
                continue;
            }
            if (tok := _.idToToken(id)) {
                tok_slices.push(tok)?;
            }
            i += 1;
        }
        return _.decoder.decode(alloc, tok_slices.items);
    }
}
