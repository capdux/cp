// Type definitions for CP

import {  } from "./compress.cp";
import {  } from "./ubc_check.cp";
export class Builder {
    detect_collision: bool,
    safe_hash: bool,
    ubc_check: bool,
    reduced_round_collision: bool,
    fn default(): Builder;
    fn detectCollision(detect: bool): Builder;
    fn safeHash(enable: bool): Builder;
    fn useUbc(enable: bool): Builder;
    fn reducedRoundCollision(enable: bool): Builder;
    fn intoDetectionState(): DetectionState?;
    fn build(): Sha1;
}

export class Sha1 {
    h: [STATE_LEN]u32,
    block_len: u64,
    detection: DetectionState?,
    buf: [BLOCK_SIZE]u8,
    buf_pos: usize,
    fn new(): Sha1;
    fn builder(): Builder;
    fn tryDigest(data: &[]u8): CollisionResult;
    fn digest(data: &[]u8): Output;
    fn reset(_: auto);
    fn zeroize(_: auto);
    fn update(_: auto, input: &[]u8);
    fn compressSingleBlock(_: auto, block: &[BLOCK_SIZE]u8);
    fn finalizeInner(_: auto, out: &mut Output);
    fn tryFinalize(_: auto): CollisionResult;
    fn finalizeInto(_: auto, out: &mut Output);
    fn finalizeIntoReset(_: auto, out: &mut Output);
    fn finalizeReset(_: auto): Output;
    fn toHex(digest_bytes: Output): [40]u8;
}

