// Type definitions for CP

import { P, S } from "./consts.cp";
export enum ByteOrder {
    BigEndian,
    LittleEndian
}

export fn nextU32Wrap(buf: &[]u8, offset: &mut usize): u32;
export fn readU32Pair(block: [8]u8, order: ByteOrder): [2]u32;
export fn writeU32Pair(words: [2]u32, order: ByteOrder): [8]u8;
export class Blowfish {
    s: [4][256]u32,
    p: [18]u32,
    order: ByteOrder,
    fn initState(): Blowfish;
    fn initStateWithOrder(order: ByteOrder): Blowfish;
    fn new(key: [56]u8): Blowfish;
    fn newFromSlice(key: &[]u8): !Blowfish;
    fn newFromSliceWithOrder(key: &[]u8, order: ByteOrder): !Blowfish;
    fn keySize(): usize;
    fn blockSize(): usize;
    fn parBlocksSize(): usize;
    fn clone(): Blowfish;
    fn roundFunction(x: u32): u32;
    fn encryptWords(lr: [2]u32): [2]u32;
    fn decryptWords(lr: [2]u32): [2]u32;
    fn expandKey(_: auto, key: &[]u8);
    fn encryptBlock(block: [8]u8): [8]u8;
    fn decryptBlock(block: [8]u8): [8]u8;
    fn encryptBlockInPlace(block: &mut [8]u8);
    fn decryptBlockInPlace(block: &mut [8]u8);
    fn encryptBlocks(blocks: [][8]u8);
    fn decryptBlocks(blocks: [][8]u8);
    fn algorithmName(): &[]u8;
    fn debugString(): &[]u8;
    fn zeroize(_: auto);
    fn deinit(_: auto);
    fn saltedExpandKey(_: auto, salt: &[]u8, key: &[]u8);
    fn bcInitState(): Blowfish;
    fn bcEncrypt(lr: [2]u32): [2]u32;
    fn bcExpandKey(_: auto, key: &[]u8);
}

export class BlowfishLE {
    inner: Blowfish,
    fn new(key: [56]u8): BlowfishLE;
    fn newFromSlice(key: &[]u8): !BlowfishLE;
    fn encryptBlock(block: [8]u8): [8]u8;
    fn decryptBlock(block: [8]u8): [8]u8;
    fn encryptBlockInPlace(block: &mut [8]u8);
    fn decryptBlockInPlace(block: &mut [8]u8);
    fn algorithmName(): &[]u8;
    fn debugString(): &[]u8;
    fn clone(): BlowfishLE;
    fn zeroize(_: auto);
    fn deinit(_: auto);
}

