// Type definitions for CP

export enum CrcAlgorithm {
    Crc16Arc,
    Crc16Cdma2000,
    Crc16Cms,
    Crc16Dds110,
    Crc16DectR,
    Crc16DectX,
    Crc16Dnp,
    Crc16En13757,
    Crc16Genibus,
    Crc16Gsm,
    Crc16Ibm3740,
    Crc16IbmSdlc,
    Crc16IsoIec144433A,
    Crc16Kermit,
    Crc16Lj1200,
    Crc16M17,
    Crc16MaximDow,
    Crc16Mcrf4xx,
    Crc16Modbus,
    Crc16Nrsc5,
    Crc16OpensafetyA,
    Crc16OpensafetyB,
    Crc16Profibus,
    Crc16Riello,
    Crc16SpiFujitsu,
    Crc16T10Dif,
    Crc16Teledisk,
    Crc16Tms37157,
    Crc16Umts,
    Crc16Usb,
    Crc16Xmodem,
    Crc32Aixm,
    Crc32Autosar,
    Crc32Base91D,
    Crc32Bzip2,
    Crc32CdRomEdc,
    Crc32Cksum,
    Crc32Iscsi,
    Crc32IsoHdlc,
    Crc32Jamcrc,
    Crc32Mef,
    Crc32Mpeg2,
    Crc32Xfer,
    Crc64Ecma182,
    Crc64GoIso,
    Crc64Ms,
    Crc64Nvme,
    Crc64Redis,
    Crc64We,
    Crc64Xz,
    CrcCustom,
    Crc32Custom,
    Crc64Custom
}

export class CrcParams {
    algorithm: CrcAlgorithm,
    name: &[]u8,
    width: u8,
    poly: u64,
    init: u64,
    init_algorithm: u64,
    refin: bool,
    refout: bool,
    xorout: u64,
    check: u64,
    residue: u64,
    fn new(name: &[]u8, width: u8, poly: u64, init: u64, reflected: bool, xorout: u64, check: u64): CrcParams;
}

export fn paramsForAlgorithm(algo: CrcAlgorithm): CrcParams;
export fn combineChecksums(crc1_in: u64, crc2: u64, len2_in: u64, params: CrcParams): u64;
export fn generateTableU16(width: u8, poly_in: u16, reflect: bool): [16][256]u16;
export fn generateTableU32(width: u8, poly_in: u32, reflect: bool): [16][256]u32;
export fn generateTableU64(width: u8, poly_in: u64, reflect: bool): [16][256]u64;
export fn nativeUpdateU16(crc_in: u16, table: &[16][256]u16, reflect: bool, bytes: &[]u8): u16;
export fn nativeUpdateU32(crc_in: u32, table: &[16][256]u32, reflect: bool, bytes: &[]u8): u32;
export fn nativeUpdateU64Split(crc_in: u64, lo: &[8][256]u64, hi: &[8][256]u64, reflect: bool, bytes: &[]u8): u64;
export fn nativeUpdateU64(crc_in: u64, table: &[16][256]u64, reflect: bool, bytes: &[]u8): u64;
export fn updateState(state: u64, data: &[]u8, params: CrcParams): u64;
export class Digest {
    params: CrcParams,
    state: u64,
    amount: u64,
    fn new(algorithm: CrcAlgorithm): Digest;
    fn newWithParams(params: CrcParams): Digest;
    fn newWithInitState(algorithm: CrcAlgorithm, init_state: u64): Digest;
    fn update(_: auto, data: &[]u8);
    fn finalize(): u64;
    fn finalizeReset(_: auto): u64;
    fn reset(_: auto);
    fn combine(_: auto, other: Digest);
    fn getAmount(): u64;
    fn getParams(): CrcParams;
}

export fn checksum(algorithm: CrcAlgorithm, buf: &[]u8): u64;
export fn checksumWithParams(params: CrcParams, buf: &[]u8): u64;
export fn checksumCombine(algorithm: CrcAlgorithm, checksum1: u64, checksum2: u64, checksum2_len: u64): u64;
export fn checksumCombineWithParams(params: CrcParams, checksum1: u64, checksum2: u64, checksum2_len: u64): u64;
export fn checksumFile(algorithm: CrcAlgorithm, path: &[]u8): !u64;
export fn checksumFileWithParams(params: CrcParams, path: &[]u8): !u64;
export fn getCalculatorTarget(): &[]u8;
