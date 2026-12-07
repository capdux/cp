// Type definitions for CP

import { Ed25519KeyPair, fillRandom, aeadSecureZero } from "cap:crypto";
import { NKeyError } from "./error.cp";
import { ENCODED_SEED_LENGTH, ENCODED_PUBKEY_LENGTH, SIGNATURE_LENGTH, PREFIX_BYTE_CURVE, KeyPairType, validPublicKeyPrefix, encodePublicKeyBuf, encodeSeedBuf, fromPublicKey as decodePublicKey, decodeSeed } from "./codec.cp";
export fn isWeakEd25519PublicKey(pk_bytes: [32]u8): bool;
export class KeyPair {
    kp_type: KeyPairType,
    sk: [32]u8?,
    ed_kp: Ed25519KeyPair?,
    pk: [32]u8,
    fn init(kp_type: KeyPairType): KeyPair ! NKeyError;
    fn newFromRaw(kp_type: KeyPairType, random_bytes: [32]u8): KeyPair ! NKeyError;
    fn ed25519FromRaw(kp_type: KeyPairType, random_bytes: [32]u8): KeyPair;
    fn newUser(): KeyPair;
    fn newAccount(): KeyPair;
    fn newOperator(): KeyPair;
    fn newCluster(): KeyPair;
    fn newServer(): KeyPair;
    fn newModule(): KeyPair;
    fn newService(): KeyPair;
    fn fromPublicKey(source: &[]u8): KeyPair ! NKeyError;
    fn fromSeed(source: &[]u8): KeyPair ! NKeyError;
    fn publicKeyBuf(): [ENCODED_PUBKEY_LENGTH]u8;
    fn publicKey(alloc: std.mem.Allocator): []u8 ! NKeyError;
    fn seedBuf(): [ENCODED_SEED_LENGTH]u8 ! NKeyError;
    fn seed(alloc: std.mem.Allocator): []u8 ! NKeyError;
    fn sign(input: &[]u8): [SIGNATURE_LENGTH]u8 ! NKeyError;
    fn signAlloc(alloc: std.mem.Allocator, input: &[]u8): []u8 ! NKeyError;
    fn verify(input: &[]u8, sig: &[]u8): void ! NKeyError;
    fn keyPairType(): KeyPairType;
    fn hasSeed(): bool;
    fn rawPublicKey(): [32]u8;
    fn zeroize(_: auto);
}

