// Type definitions for CP

import { Strobe128, keccakF1600, STROBE_R } from "./strobe.cp";
export fn encodeU64(x: u64): [8]u8;
export fn encodeUsizeAsU32(x: usize): [4]u8;
export class Transcript {
    strobe: Strobe128,
    fn new(label: &[]u8): Transcript;
    fn clone(): Transcript;
    fn zeroize(_: auto);
    fn appendMessage(_: auto, label: &[]u8, message: &[]u8);
    fn commitBytes(_: auto, label: &[]u8, message: &[]u8);
    fn appendU64(_: auto, label: &[]u8, x: u64);
    fn commitU64(_: auto, label: &[]u8, x: u64);
    fn challengeBytes(_: auto, label: &[]u8, dest: []u8);
    fn buildRng(): TranscriptRngBuilder;
}

export class TranscriptRngBuilder {
    strobe: Strobe128,
    fn rekeyWithWitnessBytes(_: auto, label: &[]u8, witness: &[]u8): TranscriptRngBuilder;
    fn commitWitnessBytes(_: auto, label: &[]u8, witness: &[]u8): TranscriptRngBuilder;
    fn finalizeWithBytes(_: auto, random_bytes: [32]u8): TranscriptRng;
    fn finalize(_: auto, rng: std.Random): TranscriptRng;
    fn finalizeWithOsRng(_: auto): TranscriptRng;
    fn rekeyWithWitnessU64(_: auto, label: &[]u8, x: u64): TranscriptRngBuilder;
    fn clone(): TranscriptRngBuilder;
    fn zeroize(_: auto);
}

export class TranscriptRng {
    strobe: Strobe128,
    fn fillBytes(_: auto, dest: []u8);
    fn tryFillBytes(_: auto, dest: []u8): !void;
    fn nextBytes32(_: auto): [32]u8;
    fn clone(): TranscriptRng;
    fn nextU32(_: auto): u32;
    fn nextU64(_: auto): u64;
    fn random(_: auto): std.Random;
    fn fillRandomCallback(ptr: &mut TranscriptRng, buf: []u8);
    fn zeroize(_: auto);
}

