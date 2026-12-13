// packages/rav1e/src/av1_codec_tables_20.cp — AV1 Token CDF, RDO Lambda, Partition & Transform Table Set #20

const std = @import("std");

pub struct Av1Table20Profile {
    pub tx_size: []const u8;
    pub mode: []const u8;
    pub qindex_base: u8;
    pub rdo_lambda_q8: u32;
    pub cdf_prob_init: u16;
    pub scan_coeffs: u16;
}

pub fn av1Profile20_4x4DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "DC", qindex_base: 7, rdo_lambda_q8: 148, cdf_prob_init: 16481, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4DC(): bool {
    let p = av1Profile20_4x4DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "V", qindex_base: 10, rdo_lambda_q8: 184, cdf_prob_init: 16578, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4V(): bool {
    let p = av1Profile20_4x4V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "H", qindex_base: 13, rdo_lambda_q8: 220, cdf_prob_init: 16675, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4H(): bool {
    let p = av1Profile20_4x4H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "D45", qindex_base: 16, rdo_lambda_q8: 256, cdf_prob_init: 16772, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4D45(): bool {
    let p = av1Profile20_4x4D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "D135", qindex_base: 19, rdo_lambda_q8: 292, cdf_prob_init: 16869, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4D135(): bool {
    let p = av1Profile20_4x4D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "D113", qindex_base: 22, rdo_lambda_q8: 328, cdf_prob_init: 16966, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4D113(): bool {
    let p = av1Profile20_4x4D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "D157", qindex_base: 25, rdo_lambda_q8: 364, cdf_prob_init: 17063, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4D157(): bool {
    let p = av1Profile20_4x4D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "D203", qindex_base: 28, rdo_lambda_q8: 400, cdf_prob_init: 17160, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4D203(): bool {
    let p = av1Profile20_4x4D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "D67", qindex_base: 31, rdo_lambda_q8: 436, cdf_prob_init: 17257, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4D67(): bool {
    let p = av1Profile20_4x4D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "SMOOTH", qindex_base: 34, rdo_lambda_q8: 472, cdf_prob_init: 17354, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4SMOOTH(): bool {
    let p = av1Profile20_4x4SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "SMOOTH_V", qindex_base: 37, rdo_lambda_q8: 508, cdf_prob_init: 17451, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4SMOOTHV(): bool {
    let p = av1Profile20_4x4SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "SMOOTH_H", qindex_base: 40, rdo_lambda_q8: 544, cdf_prob_init: 17548, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4SMOOTHH(): bool {
    let p = av1Profile20_4x4SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "PAETH", qindex_base: 43, rdo_lambda_q8: 580, cdf_prob_init: 17645, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4PAETH(): bool {
    let p = av1Profile20_4x4PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "NEARESTMV", qindex_base: 46, rdo_lambda_q8: 616, cdf_prob_init: 17742, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4NEARESTMV(): bool {
    let p = av1Profile20_4x4NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "NEARMV", qindex_base: 49, rdo_lambda_q8: 652, cdf_prob_init: 17839, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4NEARMV(): bool {
    let p = av1Profile20_4x4NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "GLOBALMV", qindex_base: 52, rdo_lambda_q8: 688, cdf_prob_init: 17936, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4GLOBALMV(): bool {
    let p = av1Profile20_4x4GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x4NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x4", mode: "NEWMV", qindex_base: 55, rdo_lambda_q8: 724, cdf_prob_init: 18033, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x4NEWMV(): bool {
    let p = av1Profile20_4x4NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "DC", qindex_base: 58, rdo_lambda_q8: 760, cdf_prob_init: 18130, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8DC(): bool {
    let p = av1Profile20_8x8DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "V", qindex_base: 61, rdo_lambda_q8: 796, cdf_prob_init: 18227, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8V(): bool {
    let p = av1Profile20_8x8V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "H", qindex_base: 64, rdo_lambda_q8: 832, cdf_prob_init: 18324, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8H(): bool {
    let p = av1Profile20_8x8H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "D45", qindex_base: 67, rdo_lambda_q8: 868, cdf_prob_init: 18421, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8D45(): bool {
    let p = av1Profile20_8x8D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "D135", qindex_base: 70, rdo_lambda_q8: 904, cdf_prob_init: 18518, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8D135(): bool {
    let p = av1Profile20_8x8D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "D113", qindex_base: 73, rdo_lambda_q8: 940, cdf_prob_init: 18615, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8D113(): bool {
    let p = av1Profile20_8x8D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "D157", qindex_base: 76, rdo_lambda_q8: 976, cdf_prob_init: 18712, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8D157(): bool {
    let p = av1Profile20_8x8D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "D203", qindex_base: 79, rdo_lambda_q8: 1012, cdf_prob_init: 18809, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8D203(): bool {
    let p = av1Profile20_8x8D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "D67", qindex_base: 82, rdo_lambda_q8: 1048, cdf_prob_init: 18906, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8D67(): bool {
    let p = av1Profile20_8x8D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "SMOOTH", qindex_base: 85, rdo_lambda_q8: 1084, cdf_prob_init: 19003, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8SMOOTH(): bool {
    let p = av1Profile20_8x8SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "SMOOTH_V", qindex_base: 88, rdo_lambda_q8: 1120, cdf_prob_init: 19100, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8SMOOTHV(): bool {
    let p = av1Profile20_8x8SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "SMOOTH_H", qindex_base: 91, rdo_lambda_q8: 1156, cdf_prob_init: 19197, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8SMOOTHH(): bool {
    let p = av1Profile20_8x8SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "PAETH", qindex_base: 94, rdo_lambda_q8: 1192, cdf_prob_init: 19294, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8PAETH(): bool {
    let p = av1Profile20_8x8PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "NEARESTMV", qindex_base: 97, rdo_lambda_q8: 1228, cdf_prob_init: 19391, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8NEARESTMV(): bool {
    let p = av1Profile20_8x8NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "NEARMV", qindex_base: 100, rdo_lambda_q8: 1264, cdf_prob_init: 19488, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8NEARMV(): bool {
    let p = av1Profile20_8x8NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "GLOBALMV", qindex_base: 103, rdo_lambda_q8: 1300, cdf_prob_init: 19585, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8GLOBALMV(): bool {
    let p = av1Profile20_8x8GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x8NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x8", mode: "NEWMV", qindex_base: 106, rdo_lambda_q8: 1336, cdf_prob_init: 19682, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x8NEWMV(): bool {
    let p = av1Profile20_8x8NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "DC", qindex_base: 109, rdo_lambda_q8: 1372, cdf_prob_init: 19779, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16DC(): bool {
    let p = av1Profile20_16x16DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "V", qindex_base: 112, rdo_lambda_q8: 1408, cdf_prob_init: 19876, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16V(): bool {
    let p = av1Profile20_16x16V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "H", qindex_base: 115, rdo_lambda_q8: 1444, cdf_prob_init: 19973, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16H(): bool {
    let p = av1Profile20_16x16H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "D45", qindex_base: 118, rdo_lambda_q8: 1480, cdf_prob_init: 20070, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16D45(): bool {
    let p = av1Profile20_16x16D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "D135", qindex_base: 121, rdo_lambda_q8: 1516, cdf_prob_init: 20167, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16D135(): bool {
    let p = av1Profile20_16x16D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "D113", qindex_base: 124, rdo_lambda_q8: 1552, cdf_prob_init: 20264, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16D113(): bool {
    let p = av1Profile20_16x16D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "D157", qindex_base: 127, rdo_lambda_q8: 1588, cdf_prob_init: 20361, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16D157(): bool {
    let p = av1Profile20_16x16D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "D203", qindex_base: 130, rdo_lambda_q8: 1624, cdf_prob_init: 20458, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16D203(): bool {
    let p = av1Profile20_16x16D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "D67", qindex_base: 133, rdo_lambda_q8: 1660, cdf_prob_init: 20555, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16D67(): bool {
    let p = av1Profile20_16x16D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "SMOOTH", qindex_base: 136, rdo_lambda_q8: 1696, cdf_prob_init: 20652, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16SMOOTH(): bool {
    let p = av1Profile20_16x16SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "SMOOTH_V", qindex_base: 139, rdo_lambda_q8: 1732, cdf_prob_init: 20749, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16SMOOTHV(): bool {
    let p = av1Profile20_16x16SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "SMOOTH_H", qindex_base: 142, rdo_lambda_q8: 1768, cdf_prob_init: 20846, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16SMOOTHH(): bool {
    let p = av1Profile20_16x16SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "PAETH", qindex_base: 145, rdo_lambda_q8: 1804, cdf_prob_init: 20943, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16PAETH(): bool {
    let p = av1Profile20_16x16PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "NEARESTMV", qindex_base: 148, rdo_lambda_q8: 1840, cdf_prob_init: 21040, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16NEARESTMV(): bool {
    let p = av1Profile20_16x16NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "NEARMV", qindex_base: 151, rdo_lambda_q8: 1876, cdf_prob_init: 21137, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16NEARMV(): bool {
    let p = av1Profile20_16x16NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "GLOBALMV", qindex_base: 154, rdo_lambda_q8: 1912, cdf_prob_init: 21234, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16GLOBALMV(): bool {
    let p = av1Profile20_16x16GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x16NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x16", mode: "NEWMV", qindex_base: 157, rdo_lambda_q8: 1948, cdf_prob_init: 21331, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x16NEWMV(): bool {
    let p = av1Profile20_16x16NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "DC", qindex_base: 160, rdo_lambda_q8: 1984, cdf_prob_init: 21428, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32DC(): bool {
    let p = av1Profile20_32x32DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "V", qindex_base: 163, rdo_lambda_q8: 2020, cdf_prob_init: 21525, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32V(): bool {
    let p = av1Profile20_32x32V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "H", qindex_base: 166, rdo_lambda_q8: 2056, cdf_prob_init: 21622, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32H(): bool {
    let p = av1Profile20_32x32H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "D45", qindex_base: 169, rdo_lambda_q8: 2092, cdf_prob_init: 21719, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32D45(): bool {
    let p = av1Profile20_32x32D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "D135", qindex_base: 172, rdo_lambda_q8: 2128, cdf_prob_init: 21816, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32D135(): bool {
    let p = av1Profile20_32x32D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "D113", qindex_base: 175, rdo_lambda_q8: 2164, cdf_prob_init: 21913, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32D113(): bool {
    let p = av1Profile20_32x32D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "D157", qindex_base: 178, rdo_lambda_q8: 2200, cdf_prob_init: 22010, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32D157(): bool {
    let p = av1Profile20_32x32D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "D203", qindex_base: 181, rdo_lambda_q8: 2236, cdf_prob_init: 22107, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32D203(): bool {
    let p = av1Profile20_32x32D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "D67", qindex_base: 184, rdo_lambda_q8: 2272, cdf_prob_init: 22204, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32D67(): bool {
    let p = av1Profile20_32x32D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "SMOOTH", qindex_base: 187, rdo_lambda_q8: 2308, cdf_prob_init: 22301, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32SMOOTH(): bool {
    let p = av1Profile20_32x32SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "SMOOTH_V", qindex_base: 190, rdo_lambda_q8: 2344, cdf_prob_init: 22398, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32SMOOTHV(): bool {
    let p = av1Profile20_32x32SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "SMOOTH_H", qindex_base: 193, rdo_lambda_q8: 2380, cdf_prob_init: 22495, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32SMOOTHH(): bool {
    let p = av1Profile20_32x32SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "PAETH", qindex_base: 196, rdo_lambda_q8: 2416, cdf_prob_init: 22592, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32PAETH(): bool {
    let p = av1Profile20_32x32PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "NEARESTMV", qindex_base: 199, rdo_lambda_q8: 2452, cdf_prob_init: 22689, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32NEARESTMV(): bool {
    let p = av1Profile20_32x32NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "NEARMV", qindex_base: 202, rdo_lambda_q8: 2488, cdf_prob_init: 22786, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32NEARMV(): bool {
    let p = av1Profile20_32x32NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "GLOBALMV", qindex_base: 205, rdo_lambda_q8: 2524, cdf_prob_init: 22883, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32GLOBALMV(): bool {
    let p = av1Profile20_32x32GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x32NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x32", mode: "NEWMV", qindex_base: 208, rdo_lambda_q8: 2560, cdf_prob_init: 22980, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x32NEWMV(): bool {
    let p = av1Profile20_32x32NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "DC", qindex_base: 211, rdo_lambda_q8: 2596, cdf_prob_init: 23077, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64DC(): bool {
    let p = av1Profile20_64x64DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "V", qindex_base: 214, rdo_lambda_q8: 2632, cdf_prob_init: 23174, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64V(): bool {
    let p = av1Profile20_64x64V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "H", qindex_base: 217, rdo_lambda_q8: 2668, cdf_prob_init: 23271, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64H(): bool {
    let p = av1Profile20_64x64H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "D45", qindex_base: 220, rdo_lambda_q8: 2704, cdf_prob_init: 23368, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64D45(): bool {
    let p = av1Profile20_64x64D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "D135", qindex_base: 223, rdo_lambda_q8: 2740, cdf_prob_init: 23465, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64D135(): bool {
    let p = av1Profile20_64x64D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "D113", qindex_base: 226, rdo_lambda_q8: 2776, cdf_prob_init: 23562, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64D113(): bool {
    let p = av1Profile20_64x64D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "D157", qindex_base: 229, rdo_lambda_q8: 2812, cdf_prob_init: 23659, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64D157(): bool {
    let p = av1Profile20_64x64D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "D203", qindex_base: 232, rdo_lambda_q8: 2848, cdf_prob_init: 23756, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64D203(): bool {
    let p = av1Profile20_64x64D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "D67", qindex_base: 235, rdo_lambda_q8: 2884, cdf_prob_init: 23853, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64D67(): bool {
    let p = av1Profile20_64x64D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "SMOOTH", qindex_base: 238, rdo_lambda_q8: 2920, cdf_prob_init: 23950, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64SMOOTH(): bool {
    let p = av1Profile20_64x64SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "SMOOTH_V", qindex_base: 241, rdo_lambda_q8: 2956, cdf_prob_init: 24047, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64SMOOTHV(): bool {
    let p = av1Profile20_64x64SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "SMOOTH_H", qindex_base: 244, rdo_lambda_q8: 2992, cdf_prob_init: 24144, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64SMOOTHH(): bool {
    let p = av1Profile20_64x64SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "PAETH", qindex_base: 247, rdo_lambda_q8: 3028, cdf_prob_init: 24241, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64PAETH(): bool {
    let p = av1Profile20_64x64PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "NEARESTMV", qindex_base: 250, rdo_lambda_q8: 3064, cdf_prob_init: 24338, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64NEARESTMV(): bool {
    let p = av1Profile20_64x64NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "NEARMV", qindex_base: 253, rdo_lambda_q8: 3100, cdf_prob_init: 24435, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64NEARMV(): bool {
    let p = av1Profile20_64x64NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "GLOBALMV", qindex_base: 0, rdo_lambda_q8: 64, cdf_prob_init: 24532, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64GLOBALMV(): bool {
    let p = av1Profile20_64x64GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_64x64NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "64x64", mode: "NEWMV", qindex_base: 3, rdo_lambda_q8: 100, cdf_prob_init: 16437, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_64x64NEWMV(): bool {
    let p = av1Profile20_64x64NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "DC", qindex_base: 6, rdo_lambda_q8: 136, cdf_prob_init: 16534, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8DC(): bool {
    let p = av1Profile20_4x8DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "V", qindex_base: 9, rdo_lambda_q8: 172, cdf_prob_init: 16631, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8V(): bool {
    let p = av1Profile20_4x8V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "H", qindex_base: 12, rdo_lambda_q8: 208, cdf_prob_init: 16728, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8H(): bool {
    let p = av1Profile20_4x8H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "D45", qindex_base: 15, rdo_lambda_q8: 244, cdf_prob_init: 16825, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8D45(): bool {
    let p = av1Profile20_4x8D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "D135", qindex_base: 18, rdo_lambda_q8: 280, cdf_prob_init: 16922, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8D135(): bool {
    let p = av1Profile20_4x8D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "D113", qindex_base: 21, rdo_lambda_q8: 316, cdf_prob_init: 17019, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8D113(): bool {
    let p = av1Profile20_4x8D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "D157", qindex_base: 24, rdo_lambda_q8: 352, cdf_prob_init: 17116, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8D157(): bool {
    let p = av1Profile20_4x8D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "D203", qindex_base: 27, rdo_lambda_q8: 388, cdf_prob_init: 17213, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8D203(): bool {
    let p = av1Profile20_4x8D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "D67", qindex_base: 30, rdo_lambda_q8: 424, cdf_prob_init: 17310, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8D67(): bool {
    let p = av1Profile20_4x8D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "SMOOTH", qindex_base: 33, rdo_lambda_q8: 460, cdf_prob_init: 17407, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8SMOOTH(): bool {
    let p = av1Profile20_4x8SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "SMOOTH_V", qindex_base: 36, rdo_lambda_q8: 496, cdf_prob_init: 17504, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8SMOOTHV(): bool {
    let p = av1Profile20_4x8SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "SMOOTH_H", qindex_base: 39, rdo_lambda_q8: 532, cdf_prob_init: 17601, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8SMOOTHH(): bool {
    let p = av1Profile20_4x8SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "PAETH", qindex_base: 42, rdo_lambda_q8: 568, cdf_prob_init: 17698, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8PAETH(): bool {
    let p = av1Profile20_4x8PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "NEARESTMV", qindex_base: 45, rdo_lambda_q8: 604, cdf_prob_init: 17795, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8NEARESTMV(): bool {
    let p = av1Profile20_4x8NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "NEARMV", qindex_base: 48, rdo_lambda_q8: 640, cdf_prob_init: 17892, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8NEARMV(): bool {
    let p = av1Profile20_4x8NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "GLOBALMV", qindex_base: 51, rdo_lambda_q8: 676, cdf_prob_init: 17989, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8GLOBALMV(): bool {
    let p = av1Profile20_4x8GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x8NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x8", mode: "NEWMV", qindex_base: 54, rdo_lambda_q8: 712, cdf_prob_init: 18086, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x8NEWMV(): bool {
    let p = av1Profile20_4x8NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "DC", qindex_base: 57, rdo_lambda_q8: 748, cdf_prob_init: 18183, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4DC(): bool {
    let p = av1Profile20_8x4DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "V", qindex_base: 60, rdo_lambda_q8: 784, cdf_prob_init: 18280, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4V(): bool {
    let p = av1Profile20_8x4V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "H", qindex_base: 63, rdo_lambda_q8: 820, cdf_prob_init: 18377, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4H(): bool {
    let p = av1Profile20_8x4H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "D45", qindex_base: 66, rdo_lambda_q8: 856, cdf_prob_init: 18474, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4D45(): bool {
    let p = av1Profile20_8x4D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "D135", qindex_base: 69, rdo_lambda_q8: 892, cdf_prob_init: 18571, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4D135(): bool {
    let p = av1Profile20_8x4D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "D113", qindex_base: 72, rdo_lambda_q8: 928, cdf_prob_init: 18668, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4D113(): bool {
    let p = av1Profile20_8x4D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "D157", qindex_base: 75, rdo_lambda_q8: 964, cdf_prob_init: 18765, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4D157(): bool {
    let p = av1Profile20_8x4D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "D203", qindex_base: 78, rdo_lambda_q8: 1000, cdf_prob_init: 18862, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4D203(): bool {
    let p = av1Profile20_8x4D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "D67", qindex_base: 81, rdo_lambda_q8: 1036, cdf_prob_init: 18959, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4D67(): bool {
    let p = av1Profile20_8x4D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "SMOOTH", qindex_base: 84, rdo_lambda_q8: 1072, cdf_prob_init: 19056, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4SMOOTH(): bool {
    let p = av1Profile20_8x4SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "SMOOTH_V", qindex_base: 87, rdo_lambda_q8: 1108, cdf_prob_init: 19153, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4SMOOTHV(): bool {
    let p = av1Profile20_8x4SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "SMOOTH_H", qindex_base: 90, rdo_lambda_q8: 1144, cdf_prob_init: 19250, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4SMOOTHH(): bool {
    let p = av1Profile20_8x4SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "PAETH", qindex_base: 93, rdo_lambda_q8: 1180, cdf_prob_init: 19347, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4PAETH(): bool {
    let p = av1Profile20_8x4PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "NEARESTMV", qindex_base: 96, rdo_lambda_q8: 1216, cdf_prob_init: 19444, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4NEARESTMV(): bool {
    let p = av1Profile20_8x4NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "NEARMV", qindex_base: 99, rdo_lambda_q8: 1252, cdf_prob_init: 19541, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4NEARMV(): bool {
    let p = av1Profile20_8x4NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "GLOBALMV", qindex_base: 102, rdo_lambda_q8: 1288, cdf_prob_init: 19638, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4GLOBALMV(): bool {
    let p = av1Profile20_8x4GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x4NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x4", mode: "NEWMV", qindex_base: 105, rdo_lambda_q8: 1324, cdf_prob_init: 19735, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x4NEWMV(): bool {
    let p = av1Profile20_8x4NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "DC", qindex_base: 108, rdo_lambda_q8: 1360, cdf_prob_init: 19832, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16DC(): bool {
    let p = av1Profile20_8x16DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "V", qindex_base: 111, rdo_lambda_q8: 1396, cdf_prob_init: 19929, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16V(): bool {
    let p = av1Profile20_8x16V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "H", qindex_base: 114, rdo_lambda_q8: 1432, cdf_prob_init: 20026, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16H(): bool {
    let p = av1Profile20_8x16H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "D45", qindex_base: 117, rdo_lambda_q8: 1468, cdf_prob_init: 20123, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16D45(): bool {
    let p = av1Profile20_8x16D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "D135", qindex_base: 120, rdo_lambda_q8: 1504, cdf_prob_init: 20220, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16D135(): bool {
    let p = av1Profile20_8x16D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "D113", qindex_base: 123, rdo_lambda_q8: 1540, cdf_prob_init: 20317, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16D113(): bool {
    let p = av1Profile20_8x16D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "D157", qindex_base: 126, rdo_lambda_q8: 1576, cdf_prob_init: 20414, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16D157(): bool {
    let p = av1Profile20_8x16D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "D203", qindex_base: 129, rdo_lambda_q8: 1612, cdf_prob_init: 20511, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16D203(): bool {
    let p = av1Profile20_8x16D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "D67", qindex_base: 132, rdo_lambda_q8: 1648, cdf_prob_init: 20608, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16D67(): bool {
    let p = av1Profile20_8x16D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "SMOOTH", qindex_base: 135, rdo_lambda_q8: 1684, cdf_prob_init: 20705, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16SMOOTH(): bool {
    let p = av1Profile20_8x16SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "SMOOTH_V", qindex_base: 138, rdo_lambda_q8: 1720, cdf_prob_init: 20802, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16SMOOTHV(): bool {
    let p = av1Profile20_8x16SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "SMOOTH_H", qindex_base: 141, rdo_lambda_q8: 1756, cdf_prob_init: 20899, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16SMOOTHH(): bool {
    let p = av1Profile20_8x16SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "PAETH", qindex_base: 144, rdo_lambda_q8: 1792, cdf_prob_init: 20996, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16PAETH(): bool {
    let p = av1Profile20_8x16PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "NEARESTMV", qindex_base: 147, rdo_lambda_q8: 1828, cdf_prob_init: 21093, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16NEARESTMV(): bool {
    let p = av1Profile20_8x16NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "NEARMV", qindex_base: 150, rdo_lambda_q8: 1864, cdf_prob_init: 21190, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16NEARMV(): bool {
    let p = av1Profile20_8x16NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "GLOBALMV", qindex_base: 153, rdo_lambda_q8: 1900, cdf_prob_init: 21287, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16GLOBALMV(): bool {
    let p = av1Profile20_8x16GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x16NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x16", mode: "NEWMV", qindex_base: 156, rdo_lambda_q8: 1936, cdf_prob_init: 21384, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x16NEWMV(): bool {
    let p = av1Profile20_8x16NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "DC", qindex_base: 159, rdo_lambda_q8: 1972, cdf_prob_init: 21481, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8DC(): bool {
    let p = av1Profile20_16x8DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "V", qindex_base: 162, rdo_lambda_q8: 2008, cdf_prob_init: 21578, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8V(): bool {
    let p = av1Profile20_16x8V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "H", qindex_base: 165, rdo_lambda_q8: 2044, cdf_prob_init: 21675, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8H(): bool {
    let p = av1Profile20_16x8H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "D45", qindex_base: 168, rdo_lambda_q8: 2080, cdf_prob_init: 21772, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8D45(): bool {
    let p = av1Profile20_16x8D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "D135", qindex_base: 171, rdo_lambda_q8: 2116, cdf_prob_init: 21869, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8D135(): bool {
    let p = av1Profile20_16x8D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "D113", qindex_base: 174, rdo_lambda_q8: 2152, cdf_prob_init: 21966, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8D113(): bool {
    let p = av1Profile20_16x8D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "D157", qindex_base: 177, rdo_lambda_q8: 2188, cdf_prob_init: 22063, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8D157(): bool {
    let p = av1Profile20_16x8D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "D203", qindex_base: 180, rdo_lambda_q8: 2224, cdf_prob_init: 22160, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8D203(): bool {
    let p = av1Profile20_16x8D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "D67", qindex_base: 183, rdo_lambda_q8: 2260, cdf_prob_init: 22257, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8D67(): bool {
    let p = av1Profile20_16x8D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "SMOOTH", qindex_base: 186, rdo_lambda_q8: 2296, cdf_prob_init: 22354, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8SMOOTH(): bool {
    let p = av1Profile20_16x8SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "SMOOTH_V", qindex_base: 189, rdo_lambda_q8: 2332, cdf_prob_init: 22451, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8SMOOTHV(): bool {
    let p = av1Profile20_16x8SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "SMOOTH_H", qindex_base: 192, rdo_lambda_q8: 2368, cdf_prob_init: 22548, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8SMOOTHH(): bool {
    let p = av1Profile20_16x8SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "PAETH", qindex_base: 195, rdo_lambda_q8: 2404, cdf_prob_init: 22645, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8PAETH(): bool {
    let p = av1Profile20_16x8PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "NEARESTMV", qindex_base: 198, rdo_lambda_q8: 2440, cdf_prob_init: 22742, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8NEARESTMV(): bool {
    let p = av1Profile20_16x8NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "NEARMV", qindex_base: 201, rdo_lambda_q8: 2476, cdf_prob_init: 22839, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8NEARMV(): bool {
    let p = av1Profile20_16x8NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "GLOBALMV", qindex_base: 204, rdo_lambda_q8: 2512, cdf_prob_init: 22936, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8GLOBALMV(): bool {
    let p = av1Profile20_16x8GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x8NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x8", mode: "NEWMV", qindex_base: 207, rdo_lambda_q8: 2548, cdf_prob_init: 23033, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x8NEWMV(): bool {
    let p = av1Profile20_16x8NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "DC", qindex_base: 210, rdo_lambda_q8: 2584, cdf_prob_init: 23130, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32DC(): bool {
    let p = av1Profile20_16x32DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "V", qindex_base: 213, rdo_lambda_q8: 2620, cdf_prob_init: 23227, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32V(): bool {
    let p = av1Profile20_16x32V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "H", qindex_base: 216, rdo_lambda_q8: 2656, cdf_prob_init: 23324, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32H(): bool {
    let p = av1Profile20_16x32H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "D45", qindex_base: 219, rdo_lambda_q8: 2692, cdf_prob_init: 23421, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32D45(): bool {
    let p = av1Profile20_16x32D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "D135", qindex_base: 222, rdo_lambda_q8: 2728, cdf_prob_init: 23518, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32D135(): bool {
    let p = av1Profile20_16x32D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "D113", qindex_base: 225, rdo_lambda_q8: 2764, cdf_prob_init: 23615, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32D113(): bool {
    let p = av1Profile20_16x32D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "D157", qindex_base: 228, rdo_lambda_q8: 2800, cdf_prob_init: 23712, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32D157(): bool {
    let p = av1Profile20_16x32D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "D203", qindex_base: 231, rdo_lambda_q8: 2836, cdf_prob_init: 23809, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32D203(): bool {
    let p = av1Profile20_16x32D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "D67", qindex_base: 234, rdo_lambda_q8: 2872, cdf_prob_init: 23906, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32D67(): bool {
    let p = av1Profile20_16x32D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "SMOOTH", qindex_base: 237, rdo_lambda_q8: 2908, cdf_prob_init: 24003, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32SMOOTH(): bool {
    let p = av1Profile20_16x32SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "SMOOTH_V", qindex_base: 240, rdo_lambda_q8: 2944, cdf_prob_init: 24100, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32SMOOTHV(): bool {
    let p = av1Profile20_16x32SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "SMOOTH_H", qindex_base: 243, rdo_lambda_q8: 2980, cdf_prob_init: 24197, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32SMOOTHH(): bool {
    let p = av1Profile20_16x32SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "PAETH", qindex_base: 246, rdo_lambda_q8: 3016, cdf_prob_init: 24294, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32PAETH(): bool {
    let p = av1Profile20_16x32PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "NEARESTMV", qindex_base: 249, rdo_lambda_q8: 3052, cdf_prob_init: 24391, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32NEARESTMV(): bool {
    let p = av1Profile20_16x32NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "NEARMV", qindex_base: 252, rdo_lambda_q8: 3088, cdf_prob_init: 24488, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32NEARMV(): bool {
    let p = av1Profile20_16x32NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "GLOBALMV", qindex_base: 255, rdo_lambda_q8: 3124, cdf_prob_init: 16393, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32GLOBALMV(): bool {
    let p = av1Profile20_16x32GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x32NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x32", mode: "NEWMV", qindex_base: 2, rdo_lambda_q8: 88, cdf_prob_init: 16490, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x32NEWMV(): bool {
    let p = av1Profile20_16x32NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "DC", qindex_base: 5, rdo_lambda_q8: 124, cdf_prob_init: 16587, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16DC(): bool {
    let p = av1Profile20_32x16DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "V", qindex_base: 8, rdo_lambda_q8: 160, cdf_prob_init: 16684, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16V(): bool {
    let p = av1Profile20_32x16V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "H", qindex_base: 11, rdo_lambda_q8: 196, cdf_prob_init: 16781, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16H(): bool {
    let p = av1Profile20_32x16H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "D45", qindex_base: 14, rdo_lambda_q8: 232, cdf_prob_init: 16878, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16D45(): bool {
    let p = av1Profile20_32x16D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "D135", qindex_base: 17, rdo_lambda_q8: 268, cdf_prob_init: 16975, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16D135(): bool {
    let p = av1Profile20_32x16D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "D113", qindex_base: 20, rdo_lambda_q8: 304, cdf_prob_init: 17072, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16D113(): bool {
    let p = av1Profile20_32x16D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "D157", qindex_base: 23, rdo_lambda_q8: 340, cdf_prob_init: 17169, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16D157(): bool {
    let p = av1Profile20_32x16D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "D203", qindex_base: 26, rdo_lambda_q8: 376, cdf_prob_init: 17266, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16D203(): bool {
    let p = av1Profile20_32x16D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "D67", qindex_base: 29, rdo_lambda_q8: 412, cdf_prob_init: 17363, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16D67(): bool {
    let p = av1Profile20_32x16D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "SMOOTH", qindex_base: 32, rdo_lambda_q8: 448, cdf_prob_init: 17460, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16SMOOTH(): bool {
    let p = av1Profile20_32x16SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "SMOOTH_V", qindex_base: 35, rdo_lambda_q8: 484, cdf_prob_init: 17557, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16SMOOTHV(): bool {
    let p = av1Profile20_32x16SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "SMOOTH_H", qindex_base: 38, rdo_lambda_q8: 520, cdf_prob_init: 17654, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16SMOOTHH(): bool {
    let p = av1Profile20_32x16SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "PAETH", qindex_base: 41, rdo_lambda_q8: 556, cdf_prob_init: 17751, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16PAETH(): bool {
    let p = av1Profile20_32x16PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "NEARESTMV", qindex_base: 44, rdo_lambda_q8: 592, cdf_prob_init: 17848, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16NEARESTMV(): bool {
    let p = av1Profile20_32x16NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "NEARMV", qindex_base: 47, rdo_lambda_q8: 628, cdf_prob_init: 17945, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16NEARMV(): bool {
    let p = av1Profile20_32x16NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "GLOBALMV", qindex_base: 50, rdo_lambda_q8: 664, cdf_prob_init: 18042, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16GLOBALMV(): bool {
    let p = av1Profile20_32x16GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x16NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x16", mode: "NEWMV", qindex_base: 53, rdo_lambda_q8: 700, cdf_prob_init: 18139, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x16NEWMV(): bool {
    let p = av1Profile20_32x16NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "DC", qindex_base: 56, rdo_lambda_q8: 736, cdf_prob_init: 18236, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16DC(): bool {
    let p = av1Profile20_4x16DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "V", qindex_base: 59, rdo_lambda_q8: 772, cdf_prob_init: 18333, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16V(): bool {
    let p = av1Profile20_4x16V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "H", qindex_base: 62, rdo_lambda_q8: 808, cdf_prob_init: 18430, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16H(): bool {
    let p = av1Profile20_4x16H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "D45", qindex_base: 65, rdo_lambda_q8: 844, cdf_prob_init: 18527, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16D45(): bool {
    let p = av1Profile20_4x16D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "D135", qindex_base: 68, rdo_lambda_q8: 880, cdf_prob_init: 18624, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16D135(): bool {
    let p = av1Profile20_4x16D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "D113", qindex_base: 71, rdo_lambda_q8: 916, cdf_prob_init: 18721, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16D113(): bool {
    let p = av1Profile20_4x16D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "D157", qindex_base: 74, rdo_lambda_q8: 952, cdf_prob_init: 18818, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16D157(): bool {
    let p = av1Profile20_4x16D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "D203", qindex_base: 77, rdo_lambda_q8: 988, cdf_prob_init: 18915, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16D203(): bool {
    let p = av1Profile20_4x16D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "D67", qindex_base: 80, rdo_lambda_q8: 1024, cdf_prob_init: 19012, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16D67(): bool {
    let p = av1Profile20_4x16D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "SMOOTH", qindex_base: 83, rdo_lambda_q8: 1060, cdf_prob_init: 19109, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16SMOOTH(): bool {
    let p = av1Profile20_4x16SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "SMOOTH_V", qindex_base: 86, rdo_lambda_q8: 1096, cdf_prob_init: 19206, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16SMOOTHV(): bool {
    let p = av1Profile20_4x16SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "SMOOTH_H", qindex_base: 89, rdo_lambda_q8: 1132, cdf_prob_init: 19303, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16SMOOTHH(): bool {
    let p = av1Profile20_4x16SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "PAETH", qindex_base: 92, rdo_lambda_q8: 1168, cdf_prob_init: 19400, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16PAETH(): bool {
    let p = av1Profile20_4x16PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "NEARESTMV", qindex_base: 95, rdo_lambda_q8: 1204, cdf_prob_init: 19497, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16NEARESTMV(): bool {
    let p = av1Profile20_4x16NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "NEARMV", qindex_base: 98, rdo_lambda_q8: 1240, cdf_prob_init: 19594, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16NEARMV(): bool {
    let p = av1Profile20_4x16NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "GLOBALMV", qindex_base: 101, rdo_lambda_q8: 1276, cdf_prob_init: 19691, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16GLOBALMV(): bool {
    let p = av1Profile20_4x16GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_4x16NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "4x16", mode: "NEWMV", qindex_base: 104, rdo_lambda_q8: 1312, cdf_prob_init: 19788, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_4x16NEWMV(): bool {
    let p = av1Profile20_4x16NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "DC", qindex_base: 107, rdo_lambda_q8: 1348, cdf_prob_init: 19885, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4DC(): bool {
    let p = av1Profile20_16x4DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "V", qindex_base: 110, rdo_lambda_q8: 1384, cdf_prob_init: 19982, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4V(): bool {
    let p = av1Profile20_16x4V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "H", qindex_base: 113, rdo_lambda_q8: 1420, cdf_prob_init: 20079, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4H(): bool {
    let p = av1Profile20_16x4H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "D45", qindex_base: 116, rdo_lambda_q8: 1456, cdf_prob_init: 20176, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4D45(): bool {
    let p = av1Profile20_16x4D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "D135", qindex_base: 119, rdo_lambda_q8: 1492, cdf_prob_init: 20273, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4D135(): bool {
    let p = av1Profile20_16x4D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "D113", qindex_base: 122, rdo_lambda_q8: 1528, cdf_prob_init: 20370, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4D113(): bool {
    let p = av1Profile20_16x4D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "D157", qindex_base: 125, rdo_lambda_q8: 1564, cdf_prob_init: 20467, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4D157(): bool {
    let p = av1Profile20_16x4D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "D203", qindex_base: 128, rdo_lambda_q8: 1600, cdf_prob_init: 20564, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4D203(): bool {
    let p = av1Profile20_16x4D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "D67", qindex_base: 131, rdo_lambda_q8: 1636, cdf_prob_init: 20661, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4D67(): bool {
    let p = av1Profile20_16x4D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "SMOOTH", qindex_base: 134, rdo_lambda_q8: 1672, cdf_prob_init: 20758, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4SMOOTH(): bool {
    let p = av1Profile20_16x4SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "SMOOTH_V", qindex_base: 137, rdo_lambda_q8: 1708, cdf_prob_init: 20855, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4SMOOTHV(): bool {
    let p = av1Profile20_16x4SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "SMOOTH_H", qindex_base: 140, rdo_lambda_q8: 1744, cdf_prob_init: 20952, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4SMOOTHH(): bool {
    let p = av1Profile20_16x4SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "PAETH", qindex_base: 143, rdo_lambda_q8: 1780, cdf_prob_init: 21049, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4PAETH(): bool {
    let p = av1Profile20_16x4PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "NEARESTMV", qindex_base: 146, rdo_lambda_q8: 1816, cdf_prob_init: 21146, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4NEARESTMV(): bool {
    let p = av1Profile20_16x4NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "NEARMV", qindex_base: 149, rdo_lambda_q8: 1852, cdf_prob_init: 21243, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4NEARMV(): bool {
    let p = av1Profile20_16x4NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "GLOBALMV", qindex_base: 152, rdo_lambda_q8: 1888, cdf_prob_init: 21340, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4GLOBALMV(): bool {
    let p = av1Profile20_16x4GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_16x4NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "16x4", mode: "NEWMV", qindex_base: 155, rdo_lambda_q8: 1924, cdf_prob_init: 21437, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_16x4NEWMV(): bool {
    let p = av1Profile20_16x4NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "DC", qindex_base: 158, rdo_lambda_q8: 1960, cdf_prob_init: 21534, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32DC(): bool {
    let p = av1Profile20_8x32DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "V", qindex_base: 161, rdo_lambda_q8: 1996, cdf_prob_init: 21631, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32V(): bool {
    let p = av1Profile20_8x32V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "H", qindex_base: 164, rdo_lambda_q8: 2032, cdf_prob_init: 21728, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32H(): bool {
    let p = av1Profile20_8x32H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "D45", qindex_base: 167, rdo_lambda_q8: 2068, cdf_prob_init: 21825, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32D45(): bool {
    let p = av1Profile20_8x32D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "D135", qindex_base: 170, rdo_lambda_q8: 2104, cdf_prob_init: 21922, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32D135(): bool {
    let p = av1Profile20_8x32D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "D113", qindex_base: 173, rdo_lambda_q8: 2140, cdf_prob_init: 22019, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32D113(): bool {
    let p = av1Profile20_8x32D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "D157", qindex_base: 176, rdo_lambda_q8: 2176, cdf_prob_init: 22116, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32D157(): bool {
    let p = av1Profile20_8x32D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "D203", qindex_base: 179, rdo_lambda_q8: 2212, cdf_prob_init: 22213, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32D203(): bool {
    let p = av1Profile20_8x32D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "D67", qindex_base: 182, rdo_lambda_q8: 2248, cdf_prob_init: 22310, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32D67(): bool {
    let p = av1Profile20_8x32D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "SMOOTH", qindex_base: 185, rdo_lambda_q8: 2284, cdf_prob_init: 22407, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32SMOOTH(): bool {
    let p = av1Profile20_8x32SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "SMOOTH_V", qindex_base: 188, rdo_lambda_q8: 2320, cdf_prob_init: 22504, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32SMOOTHV(): bool {
    let p = av1Profile20_8x32SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "SMOOTH_H", qindex_base: 191, rdo_lambda_q8: 2356, cdf_prob_init: 22601, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32SMOOTHH(): bool {
    let p = av1Profile20_8x32SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "PAETH", qindex_base: 194, rdo_lambda_q8: 2392, cdf_prob_init: 22698, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32PAETH(): bool {
    let p = av1Profile20_8x32PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "NEARESTMV", qindex_base: 197, rdo_lambda_q8: 2428, cdf_prob_init: 22795, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32NEARESTMV(): bool {
    let p = av1Profile20_8x32NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "NEARMV", qindex_base: 200, rdo_lambda_q8: 2464, cdf_prob_init: 22892, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32NEARMV(): bool {
    let p = av1Profile20_8x32NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "GLOBALMV", qindex_base: 203, rdo_lambda_q8: 2500, cdf_prob_init: 22989, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32GLOBALMV(): bool {
    let p = av1Profile20_8x32GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_8x32NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "8x32", mode: "NEWMV", qindex_base: 206, rdo_lambda_q8: 2536, cdf_prob_init: 23086, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_8x32NEWMV(): bool {
    let p = av1Profile20_8x32NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8DC(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "DC", qindex_base: 209, rdo_lambda_q8: 2572, cdf_prob_init: 23183, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8DC(): bool {
    let p = av1Profile20_32x8DC();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8V(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "V", qindex_base: 212, rdo_lambda_q8: 2608, cdf_prob_init: 23280, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8V(): bool {
    let p = av1Profile20_32x8V();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8H(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "H", qindex_base: 215, rdo_lambda_q8: 2644, cdf_prob_init: 23377, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8H(): bool {
    let p = av1Profile20_32x8H();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8D45(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "D45", qindex_base: 218, rdo_lambda_q8: 2680, cdf_prob_init: 23474, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8D45(): bool {
    let p = av1Profile20_32x8D45();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8D135(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "D135", qindex_base: 221, rdo_lambda_q8: 2716, cdf_prob_init: 23571, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8D135(): bool {
    let p = av1Profile20_32x8D135();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8D113(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "D113", qindex_base: 224, rdo_lambda_q8: 2752, cdf_prob_init: 23668, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8D113(): bool {
    let p = av1Profile20_32x8D113();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8D157(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "D157", qindex_base: 227, rdo_lambda_q8: 2788, cdf_prob_init: 23765, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8D157(): bool {
    let p = av1Profile20_32x8D157();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8D203(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "D203", qindex_base: 230, rdo_lambda_q8: 2824, cdf_prob_init: 23862, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8D203(): bool {
    let p = av1Profile20_32x8D203();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8D67(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "D67", qindex_base: 233, rdo_lambda_q8: 2860, cdf_prob_init: 23959, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8D67(): bool {
    let p = av1Profile20_32x8D67();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8SMOOTH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "SMOOTH", qindex_base: 236, rdo_lambda_q8: 2896, cdf_prob_init: 24056, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8SMOOTH(): bool {
    let p = av1Profile20_32x8SMOOTH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8SMOOTHV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "SMOOTH_V", qindex_base: 239, rdo_lambda_q8: 2932, cdf_prob_init: 24153, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8SMOOTHV(): bool {
    let p = av1Profile20_32x8SMOOTHV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8SMOOTHH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "SMOOTH_H", qindex_base: 242, rdo_lambda_q8: 2968, cdf_prob_init: 24250, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8SMOOTHH(): bool {
    let p = av1Profile20_32x8SMOOTHH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8PAETH(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "PAETH", qindex_base: 245, rdo_lambda_q8: 3004, cdf_prob_init: 24347, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8PAETH(): bool {
    let p = av1Profile20_32x8PAETH();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8NEARESTMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "NEARESTMV", qindex_base: 248, rdo_lambda_q8: 3040, cdf_prob_init: 24444, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8NEARESTMV(): bool {
    let p = av1Profile20_32x8NEARESTMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8NEARMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "NEARMV", qindex_base: 251, rdo_lambda_q8: 3076, cdf_prob_init: 24541, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8NEARMV(): bool {
    let p = av1Profile20_32x8NEARMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8GLOBALMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "GLOBALMV", qindex_base: 254, rdo_lambda_q8: 3112, cdf_prob_init: 16446, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8GLOBALMV(): bool {
    let p = av1Profile20_32x8GLOBALMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1Profile20_32x8NEWMV(): Av1Table20Profile {
    return Av1Table20Profile { tx_size: "32x8", mode: "NEWMV", qindex_base: 1, rdo_lambda_q8: 76, cdf_prob_init: 16543, scan_coeffs: 16 };
}

pub fn verifyAv1Profile20_32x8NEWMV(): bool {
    let p = av1Profile20_32x8NEWMV();
    return p.cdf_prob_init > 0 && p.rdo_lambda_q8 > 0;
}

pub fn av1TableCount20(): usize { return 255; }
