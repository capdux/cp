// Type definitions for CP

import { Pkcs5Error, pkcs5ErrorMessage, checkLen } from "./error.cp";
import { ObjectIdentifier, DerTlv, DerReader, TAG_INTEGER, TAG_OCTET_STRING, TAG_NULL, TAG_OID, TAG_SEQUENCE, encodeTlv, encodeOid, encodeOctetString, encodeUint, encodeNull, decodeOidValue } from "./der_codec.cp";
import { PBKDF2_OID, HMAC_WITH_SHA1_OID, HMAC_WITH_SHA224_OID, HMAC_WITH_SHA256_OID, HMAC_WITH_SHA384_OID, HMAC_WITH_SHA512_OID, SCRYPT_OID, Salt, Pbkdf2Prf, Pbkdf2Params, ScryptParams, KdfKind, Kdf } from "./pbes2_kdf.cp";
import { MAX_KEY_LEN, AES_BLOCK_SIZE, GCM_NONCE_SIZE, GCM_TAG_SIZE, DES_BLOCK_SIZE, EncryptionKey, pkcs7PadInPlace, pkcs7UnpadLen, aes128CbcEncryptInPlace, aes128CbcDecryptInPlace, aes256CbcEncryptInPlace, aes256CbcDecryptInPlace, aes128GcmEncryptInPlace, aes128GcmDecryptInPlace, aes256GcmEncryptInPlace, aes256GcmDecryptInPlace } from "./pbes2_encryption.cp";
import { PBES2_OID, AES_128_CBC_OID, AES_192_CBC_OID, AES_256_CBC_OID, AES_128_GCM_OID, AES_256_GCM_OID, DES_CBC_OID, DES_EDE3_CBC_OID, Pbes2EncryptionKind, Pbes2EncryptionScheme, Pbes2Parameters } from "./pbes2.cp";
import { PBE_WITH_MD2_AND_DES_CBC_OID, PBE_WITH_MD2_AND_RC2_CBC_OID, PBE_WITH_MD5_AND_DES_CBC_OID, PBE_WITH_MD5_AND_RC2_CBC_OID, PBE_WITH_SHA1_AND_DES_CBC_OID, PBE_WITH_SHA1_AND_RC2_CBC_OID, PBES1_SALT_LENGTH, DigestAlgorithm, SymmetricCipher, Pbes1EncryptionScheme, Pbes1Parameters, Pbes1Algorithm, pbkdf1 } from "./pbes1.cp";
export enum EncryptionSchemeKind {
    Pbes2,
    Pbes1
}

export class EncryptionScheme {
    kind: EncryptionSchemeKind,
    pbes2: Pbes2Parameters,
    pbes1: Pbes1Algorithm,
    fn fromPbes2(params: Pbes2Parameters): EncryptionScheme;
    fn fromPbes1(alg: Pbes1Algorithm): EncryptionScheme;
    fn oid(): ObjectIdentifier;
    fn isPbes2(): bool;
    fn isPbes1(): bool;
    fn encryptInPlace(_: auto, password: &[]u8, buf: []u8, pos: usize): &[]u8 ! Pkcs5Error;
    fn decryptInPlace(_: auto, password: &[]u8, buf: []u8): &[]u8 ! Pkcs5Error;
    fn encrypt(_: auto, allocator: std.mem.Allocator, password: &[]u8, plaintext: &[]u8): []u8 ! Pkcs5Error;
    fn decrypt(_: auto, allocator: std.mem.Allocator, password: &[]u8, ciphertext: &[]u8): []u8 ! Pkcs5Error;
    fn encodeDer(_: auto, out: []u8, pos: usize): usize ! Pkcs5Error;
    fn decodeDer(der_bytes: &[]u8): EncryptionScheme ! Pkcs5Error;
}

