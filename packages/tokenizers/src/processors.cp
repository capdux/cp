// Post-Processors: BertProcessing, RobertaProcessing, ByteLevelProcessor, TemplateProcessing
// Ported from crates.io/tokenizers@0.23.2 src/processors/{bert,roberta,template,sequence,mod}.rs
const std = @import("std");
import { TokErr, Offsets } from "./types.cp";
import { Encoding, SequenceRange } from "./encoding.cp";

pub struct SpecialTokenRef {
    pub token: string;
    pub id: u32;
}

pub struct BertProcessing {
    pub sep: SpecialTokenRef;
    pub cls: SpecialTokenRef;

    pub static fn init(sep: SpecialTokenRef, cls: SpecialTokenRef): BertProcessing {
        return BertProcessing{ sep: sep, cls: cls };
    }

    pub fn addedTokens(is_pair: bool): usize {
        return if (is_pair) 3 else 2;
    }

    pub fn process(
        alloc: std.mem.Allocator,
        encoding: *const Encoding,
        pair_encoding: *const (Encoding?),
        add_special_tokens: bool,
    ): !Encoding {
        let out = Encoding.init(alloc);
        errdefer out.deinit();

        if (!add_special_tokens) {
            out.mergeWith(encoding, false)?;
            out.setSequenceId(0)?;
            if (p := pair_encoding.*) {
                const start_b = out.len();
                out.mergeWith(&p, false)?;
                out.sequence_ranges.append(alloc, SequenceRange{ seq_id: 1, start: start_b, end: out.len() })?;
            }
            return out;
        }

        // [CLS] A [SEP] (B [SEP])
        out.push(_.cls.id, _.cls.token, Offsets.init(0, 0), 0, null, true, 1)?;
        const start_a = out.len();
        let i: usize = 0;
        while (i < encoding.len()) {
            out.push(
                encoding.ids.items[i],
                encoding.tokens.items[i],
                encoding.offsets.items[i],
                0,
                encoding.words.items[i],
                encoding.special_tokens_mask.items[i] != 0,
                1,
            )?;
            i += 1;
        }
        out.sequence_ranges.append(alloc, SequenceRange{ seq_id: 0, start: start_a, end: out.len() })?;
        out.push(_.sep.id, _.sep.token, Offsets.init(0, 0), 0, null, true, 1)?;

        if (p := pair_encoding.*) {
            const start_b = out.len();
            let j: usize = 0;
            while (j < p.len()) {
                out.push(
                    p.ids.items[j],
                    p.tokens.items[j],
                    p.offsets.items[j],
                    1,
                    p.words.items[j],
                    p.special_tokens_mask.items[j] != 0,
                    1,
                )?;
                j += 1;
            }
            out.sequence_ranges.append(alloc, SequenceRange{ seq_id: 1, start: start_b, end: out.len() })?;
            out.push(_.sep.id, _.sep.token, Offsets.init(0, 0), 1, null, true, 1)?;
        }
        return out;
    }
}

pub struct RobertaProcessing {
    pub sep: SpecialTokenRef;
    pub cls: SpecialTokenRef;
    pub trim_offsets: bool = true;
    pub add_prefix_space: bool = true;

    pub static fn init(sep: SpecialTokenRef, cls: SpecialTokenRef): RobertaProcessing {
        return RobertaProcessing{ sep: sep, cls: cls };
    }

    pub fn addedTokens(is_pair: bool): usize {
        return if (is_pair) 4 else 2;
    }

    pub fn process(
        alloc: std.mem.Allocator,
        encoding: *const Encoding,
        pair_encoding: *const (Encoding?),
        add_special_tokens: bool,
    ): !Encoding {
        let out = Encoding.init(alloc);
        errdefer out.deinit();

        if (!add_special_tokens) {
            out.mergeWith(encoding, false)?;
            out.setSequenceId(0)?;
            if (p := pair_encoding.*) {
                const start_b = out.len();
                out.mergeWith(&p, false)?;
                out.sequence_ranges.append(alloc, SequenceRange{ seq_id: 1, start: start_b, end: out.len() })?;
            }
            return out;
        }

        // <s> A </s> (</s> B </s>) with all type_ids = 0
        out.push(_.cls.id, _.cls.token, Offsets.init(0, 0), 0, null, true, 1)?;
        const start_a = out.len();
        let i: usize = 0;
        while (i < encoding.len()) {
            out.push(
                encoding.ids.items[i],
                encoding.tokens.items[i],
                encoding.offsets.items[i],
                0,
                encoding.words.items[i],
                encoding.special_tokens_mask.items[i] != 0,
                1,
            )?;
            i += 1;
        }
        out.sequence_ranges.append(alloc, SequenceRange{ seq_id: 0, start: start_a, end: out.len() })?;
        out.push(_.sep.id, _.sep.token, Offsets.init(0, 0), 0, null, true, 1)?;

        if (p := pair_encoding.*) {
            out.push(_.sep.id, _.sep.token, Offsets.init(0, 0), 0, null, true, 1)?;
            const start_b = out.len();
            let j: usize = 0;
            while (j < p.len()) {
                out.push(
                    p.ids.items[j],
                    p.tokens.items[j],
                    p.offsets.items[j],
                    0,
                    p.words.items[j],
                    p.special_tokens_mask.items[j] != 0,
                    1,
                )?;
                j += 1;
            }
            out.sequence_ranges.append(alloc, SequenceRange{ seq_id: 1, start: start_b, end: out.len() })?;
            out.push(_.sep.id, _.sep.token, Offsets.init(0, 0), 0, null, true, 1)?;
        }
        return out;
    }
}

// TemplateProcessing: parses declarative templates like "[CLS]:0 $A:0 [SEP]:0 $B:1 [SEP]:1"
pub enum TemplatePieceKind {
    SequenceA,
    SequenceB,
    SpecialToken,
}

pub struct TemplatePiece {
    pub kind: TemplatePieceKind;
    pub token_name: string = "";
    pub type_id: u32 = 0;
}

pub struct TemplateProcessing {
    pub alloc: std.mem.Allocator;
    pub single: std.ArrayListUnmanaged(TemplatePiece);
    pub pair: std.ArrayListUnmanaged(TemplatePiece);
    pub special_ids: std.StringHashMapUnmanaged(u32);

    pub static fn init(alloc: std.mem.Allocator): TemplateProcessing {
        return TemplateProcessing{
            alloc: alloc,
            single: std.ArrayListUnmanaged(TemplatePiece).empty,
            pair: std.ArrayListUnmanaged(TemplatePiece).empty,
            special_ids: std.StringHashMapUnmanaged(u32).empty,
        };
    }

    pub fn deinit(*_) {
        _.single.deinit(_.alloc);
        _.pair.deinit(_.alloc);
        _.special_ids.deinit(_.alloc);
    }

    pub fn addSpecialToken(*_, name: string, id: u32): !void {
        _.special_ids.put(_.alloc, name, id)?;
    }

    pub static fn parseTemplate(alloc: std.mem.Allocator, tmpl: string, out: *std.ArrayListUnmanaged(TemplatePiece)): !void {
        out.clearRetainingCapacity();
        let i: usize = 0;
        while (i < tmpl.len) {
            while (i < tmpl.len && (tmpl[i] == ' ' || tmpl[i] == '\t')) { i += 1; }
            if (i >= tmpl.len) { break; }
            const start = i;
            while (i < tmpl.len && tmpl[i] != ' ' && tmpl[i] != '\t') { i += 1; }
            const part = tmpl[start..i];
            let name = part;
            let tid: u32 = 0;
            if (colon := std.mem.lastIndexOfScalar(u8, part, ':')) {
                name = part[0..colon];
                const num_s = part[(colon + 1)..];
                tid = std.fmt.parseInt(u32, num_s, 10) catch return TokErr.InvalidTemplate;
            }
            if (std.mem.eql(u8, name, "$A") || std.mem.eql(u8, name, "$0")) {
                out.append(alloc, TemplatePiece{ kind: .SequenceA, type_id: tid })?;
            } else if (std.mem.eql(u8, name, "$B") || std.mem.eql(u8, name, "$1")) {
                out.append(alloc, TemplatePiece{ kind: .SequenceB, type_id: tid })?;
            } else {
                out.append(alloc, TemplatePiece{ kind: .SpecialToken, token_name: name, type_id: tid })?;
            }
        }
    }

    pub fn setSingleTemplate(*_, tmpl: string): !void {
        TemplateProcessing.parseTemplate(_.alloc, tmpl, &_.single)?;
    }

    pub fn setPairTemplate(*_, tmpl: string): !void {
        TemplateProcessing.parseTemplate(_.alloc, tmpl, &_.pair)?;
    }

    pub fn process(
        alloc: std.mem.Allocator,
        encoding: *const Encoding,
        pair_encoding: *const (Encoding?),
        add_special_tokens: bool,
    ): !Encoding {
        let out = Encoding.init(alloc);
        errdefer out.deinit();
        const pieces = if (pair_encoding.* != null && _.pair.items.len > 0) _.pair.items else _.single.items;
        let pi: usize = 0;
        while (pi < pieces.len) {
            const p = pieces[pi];
            switch (p.kind) {
                .SequenceA => {
                    const start_a = out.len();
                    let i: usize = 0;
                    while (i < encoding.len()) {
                        out.push(
                            encoding.ids.items[i],
                            encoding.tokens.items[i],
                            encoding.offsets.items[i],
                            p.type_id,
                            encoding.words.items[i],
                            encoding.special_tokens_mask.items[i] != 0,
                            1,
                        )?;
                        i += 1;
                    }
                    out.sequence_ranges.append(alloc, SequenceRange{ seq_id: 0, start: start_a, end: out.len() })?;
                },
                .SequenceB => {
                    if (pe := pair_encoding.*) {
                        const start_b = out.len();
                        let j: usize = 0;
                        while (j < pe.len()) {
                            out.push(
                                pe.ids.items[j],
                                pe.tokens.items[j],
                                pe.offsets.items[j],
                                p.type_id,
                                pe.words.items[j],
                                pe.special_tokens_mask.items[j] != 0,
                                1,
                            )?;
                            j += 1;
                        }
                        out.sequence_ranges.append(alloc, SequenceRange{ seq_id: 1, start: start_b, end: out.len() })?;
                    }
                },
                .SpecialToken => {
                    if (add_special_tokens) {
                        const sid = _.special_ids.get(p.token_name) orelse return TokErr.TokenNotFound;
                        out.push(sid, p.token_name, Offsets.init(0, 0), p.type_id, null, true, 1)?;
                    }
                },
            }
            pi += 1;
        }
        return out;
    }
}
