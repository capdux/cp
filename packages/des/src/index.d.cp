// Type definitions for CP

export fn readBeU64(bytes: &[]u8): u64;
export fn writeBeU64(val: u64, out: []u8);
export fn fp(message_in: u64): u64;
export fn ip(message_in: u64): u64;
export fn genKeys(key_in: u64): [16]u64;
export fn round(input: u64, key: u64): u64;
export class Des {
    keys: [16]u64,
    fn new(key: [8]u8): Des;
    fn newFromSlice(key: &[]u8): Des?;
    fn fromU64(key: u64): Des;
    fn encryptU64(data_in: u64): u64;
    fn decryptU64(data_in: u64): u64;
    fn encryptBlock(block: &mut [8]u8);
    fn decryptBlock(block: &mut [8]u8);
    fn encryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn decryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn zeroize(_: auto);
    fn algName(): &[]u8;
}

export class TdesEde3 {
    d1: Des,
    d2: Des,
    d3: Des,
    fn new(key: [24]u8): TdesEde3;
    fn newFromSlice(key: &[]u8): TdesEde3?;
    fn encryptU64(data_in: u64): u64;
    fn decryptU64(data_in: u64): u64;
    fn encryptBlock(block: &mut [8]u8);
    fn decryptBlock(block: &mut [8]u8);
    fn encryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn decryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn zeroize(_: auto);
    fn algName(): &[]u8;
}

export class TdesEee3 {
    d1: Des,
    d2: Des,
    d3: Des,
    fn new(key: [24]u8): TdesEee3;
    fn newFromSlice(key: &[]u8): TdesEee3?;
    fn encryptU64(data_in: u64): u64;
    fn decryptU64(data_in: u64): u64;
    fn encryptBlock(block: &mut [8]u8);
    fn decryptBlock(block: &mut [8]u8);
    fn encryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn decryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn zeroize(_: auto);
    fn algName(): &[]u8;
}

export class TdesEde2 {
    d1: Des,
    d2: Des,
    fn new(key: [16]u8): TdesEde2;
    fn newFromSlice(key: &[]u8): TdesEde2?;
    fn encryptU64(data_in: u64): u64;
    fn decryptU64(data_in: u64): u64;
    fn encryptBlock(block: &mut [8]u8);
    fn decryptBlock(block: &mut [8]u8);
    fn encryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn decryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn zeroize(_: auto);
    fn algName(): &[]u8;
}

export class TdesEee2 {
    d1: Des,
    d2: Des,
    fn new(key: [16]u8): TdesEee2;
    fn newFromSlice(key: &[]u8): TdesEee2?;
    fn encryptU64(data_in: u64): u64;
    fn decryptU64(data_in: u64): u64;
    fn encryptBlock(block: &mut [8]u8);
    fn decryptBlock(block: &mut [8]u8);
    fn encryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn decryptBlockCopy(input: &[]u8, output: []u8): bool;
    fn zeroize(_: auto);
    fn algName(): &[]u8;
}

export enum WeakKeyError {
    None,
    WeakKey,
    InvalidKeyLength
}

export fn weakKeyTest(key: &[]u8): WeakKeyError;
