// Type definitions for CP

import { ScryptError, scryptErrorMessage, Params, PHC_OUTPUT_MIN_LEN, PHC_OUTPUT_MAX_LEN, RECOMMENDED_LOG_N, RECOMMENDED_R, RECOMMENDED_P, RECOMMENDED_LEN, salsa208Core, scryptBlockMix, scryptRoMix } from "./core.cp";
import { Sha256, HmacSha256, sha256, hmacSha256, pbkdf2HmacSha256, ctEqual } from "./pbkdf2.cp";
import { PHC_ALG_ID, PhcPasswordHash, encodeB64NoPad, decodeB64NoPad } from "./phc.cp";
import { MCF_ID, MCF_ENCODED_U32_LEN, MCF_PARAMS_LEN, ITOA64, encode64U32, decode64U32, encodeMcfParams, encodeCryptB64, decodeCryptB64, McfParamsAndSalt, decodeMcfParamsAndSalt, McfPasswordHash } from "./mcf.cp";
export fn scryptWithScratch(password: &[]u8, salt: &[]u8, params: Params, output: []u8, scratch: []u8): ScryptError;
export fn scryptWithAllocator(allocator: std.mem.Allocator, password: &[]u8, salt: &[]u8, params: Params, output: []u8): ScryptError;
export fn scrypt(password: &[]u8, salt: &[]u8, params: Params, output: []u8): ScryptError;
export class HashStringResult {
    text: string,
    err: ScryptError,
    fn isOk(): bool;
}

export class Scrypt {
    params: Params,
    fn new(): Scrypt;
    fn newWithParams(params: Params): Scrypt;
    fn deriveKey(password: &[]u8, salt: &[]u8, out: []u8): ScryptError;
    fn hashPasswordPhc(password: &[]u8, salt: &[]u8, out: []u8): HashStringResult;
    fn verifyPasswordPhc(password: &[]u8, phc_str: string): ScryptError;
    fn hashPasswordMcf(password: &[]u8, salt: &[]u8, out: []u8): HashStringResult;
    fn verifyPasswordMcf(password: &[]u8, mcf_str: string): ScryptError;
}

