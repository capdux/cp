// Batch Padding, Truncation (LongestFirst / OnlyFirst / OnlySecond), and Token LRU Cache
// Ported from crates.io/tokenizers@0.23.2 src/utils/{padding,truncation,cache}.rs
const std = @import("std");
import { TokErr, Offsets, Token, fnv1a64 } from "./types.cp";
import { Encoding, PaddingDirection, TruncationDirection } from "./encoding.cp";

pub enum PaddingStrategyKind {
    BatchLongest,
    Fixed,
}

pub struct PaddingParams {
    pub strategy: PaddingStrategyKind = .BatchLongest,
    pub fixed_length: usize = 0;
    pub direction: PaddingDirection = .Right;
    pub pad_to_multiple_of: usize? = null;
    pub pad_id: u32 = 0;
    pub pad_type_id: u32 = 0;
    pub pad_token: string = "[PAD]";

    pub static fn default(): PaddingParams {
        return PaddingParams{};
    }

    pub static fn fixed(len: usize, pad_id: u32, pad_token: string): PaddingParams {
        return PaddingParams{
            strategy: .Fixed,
            fixed_length: len,
            pad_id: pad_id,
            pad_token: pad_token,
        };
    }
}

pub fn padEncodings(encodings: []Encoding, params: PaddingParams): !void {
    if (encodings.len == 0) { return; }
    let target_len: usize = 0;
    switch (params.strategy) {
        .BatchLongest => {
            let i: usize = 0;
            while (i < encodings.len) {
                if (encodings[i].len() > target_len) {
                    target_len = encodings[i].len();
                }
                i += 1;
            }
        },
        .Fixed => {
            target_len = params.fixed_length;
        },
    }
    if (mult := params.pad_to_multiple_of) {
        if (mult > 0 && target_len > 0) {
            const rem = target_len % mult;
            if (rem != 0) {
                target_len += mult - rem;
            }
        }
    }
    let i: usize = 0;
    while (i < encodings.len) {
        encodings[i].pad(target_len, params.pad_id, params.pad_type_id, params.pad_token, params.direction)?;
        i += 1;
    }
}

pub enum TruncationStrategy {
    LongestFirst,
    OnlyFirst,
    OnlySecond,
}

pub struct TruncationParams {
    pub max_length: usize = 512;
    pub strategy: TruncationStrategy = .LongestFirst;
    pub stride: usize = 0;
    pub direction: TruncationDirection = .Right;

    pub static fn init(max_length: usize): TruncationParams {
        return TruncationParams{ max_length: max_length };
    }
}

pub fn truncateEncodings(
    encoding: *Encoding,
    pair_encoding: *(Encoding?),
    params: TruncationParams,
): !void {
    if (params.max_length == 0) {
        encoding.truncate(0, 0, params.direction)?;
        if (p := pair_encoding.*) {
            let p_mut = p;
            p_mut.truncate(0, 0, params.direction)?;
            pair_encoding.* = p_mut;
        }
        return;
    }

    if (pair_encoding.* == null) {
        encoding.truncate(params.max_length, params.stride, params.direction)?;
        return;
    }

    if (pair_val := pair_encoding.*) {
        let pair = pair_val;
        const total = encoding.len() + pair.len();
        if (total <= params.max_length) {
            return;
        }
        const to_remove = total - params.max_length;
        switch (params.strategy) {
            .OnlyFirst => {
                const new_len = if (encoding.len() > to_remove) encoding.len() - to_remove else 0;
                encoding.truncate(new_len, params.stride, params.direction)?;
            },
            .OnlySecond => {
                const new_len = if (pair.len() > to_remove) pair.len() - to_remove else 0;
                pair.truncate(new_len, params.stride, params.direction)?;
                pair_encoding.* = pair;
            },
            .LongestFirst => {
                let len_a = encoding.len();
                let len_b = pair.len();
                let rem = to_remove;
                while (rem > 0) {
                    if (len_a >= len_b && len_a > 0) {
                        len_a -= 1;
                    } else if (len_b > 0) {
                        len_b -= 1;
                    } else {
                        break;
                    }
                    rem -= 1;
                }
                encoding.truncate(len_a, params.stride, params.direction)?;
                pair.truncate(len_b, params.stride, params.direction)?;
                pair_encoding.* = pair;
            },
        }
    }
}
