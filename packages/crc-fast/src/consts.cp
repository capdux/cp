// CRC-16, CRC-32, and CRC-64 algorithm names, enum, and parameter definitions
// 1:1 port of crates.io/crc-fast@1.10.0 src/{consts,enums,structs,crc16/consts,crc32/consts,crc64/consts}.rs

const std = @import("std");

pub const NAME_CRC16_ARC: []const u8 = "CRC-16/ARC";
pub const NAME_CRC16_CDMA2000: []const u8 = "CRC-16/CDMA2000";
pub const NAME_CRC16_CMS: []const u8 = "CRC-16/CMS";
pub const NAME_CRC16_DDS_110: []const u8 = "CRC-16/DDS-110";
pub const NAME_CRC16_DECT_R: []const u8 = "CRC-16/DECT-R";
pub const NAME_CRC16_DECT_X: []const u8 = "CRC-16/DECT-X";
pub const NAME_CRC16_DNP: []const u8 = "CRC-16/DNP";
pub const NAME_CRC16_EN_13757: []const u8 = "CRC-16/EN-13757";
pub const NAME_CRC16_GENIBUS: []const u8 = "CRC-16/GENIBUS";
pub const NAME_CRC16_GSM: []const u8 = "CRC-16/GSM";
pub const NAME_CRC16_IBM_3740: []const u8 = "CRC-16/IBM-3740";
pub const NAME_CRC16_IBM_SDLC: []const u8 = "CRC-16/IBM-SDLC";
pub const NAME_CRC16_ISO_IEC_14443_3_A: []const u8 = "CRC-16/ISO-IEC-14443-3-A";
pub const NAME_CRC16_KERMIT: []const u8 = "CRC-16/KERMIT";
pub const NAME_CRC16_LJ1200: []const u8 = "CRC-16/LJ1200";
pub const NAME_CRC16_M17: []const u8 = "CRC-16/M17";
pub const NAME_CRC16_MAXIM_DOW: []const u8 = "CRC-16/MAXIM-DOW";
pub const NAME_CRC16_MCRF4XX: []const u8 = "CRC-16/MCRF4XX";
pub const NAME_CRC16_MODBUS: []const u8 = "CRC-16/MODBUS";
pub const NAME_CRC16_NRSC_5: []const u8 = "CRC-16/NRSC-5";
pub const NAME_CRC16_OPENSAFETY_A: []const u8 = "CRC-16/OPENSAFETY-A";
pub const NAME_CRC16_OPENSAFETY_B: []const u8 = "CRC-16/OPENSAFETY-B";
pub const NAME_CRC16_PROFIBUS: []const u8 = "CRC-16/PROFIBUS";
pub const NAME_CRC16_RIELLO: []const u8 = "CRC-16/RIELLO";
pub const NAME_CRC16_SPI_FUJITSU: []const u8 = "CRC-16/SPI-FUJITSU";
pub const NAME_CRC16_T10_DIF: []const u8 = "CRC-16/T10-DIF";
pub const NAME_CRC16_TELEDISK: []const u8 = "CRC-16/TELEDISK";
pub const NAME_CRC16_TMS37157: []const u8 = "CRC-16/TMS37157";
pub const NAME_CRC16_UMTS: []const u8 = "CRC-16/UMTS";
pub const NAME_CRC16_USB: []const u8 = "CRC-16/USB";
pub const NAME_CRC16_X25: []const u8 = "CRC-16/X-25";
pub const NAME_CRC16_XMODEM: []const u8 = "CRC-16/XMODEM";
pub const NAME_CRC32_AIXM: []const u8 = "CRC-32/AIXM";
pub const NAME_CRC32_AUTOSAR: []const u8 = "CRC-32/AUTOSAR";
pub const NAME_CRC32_BASE91_D: []const u8 = "CRC-32/BASE91-D";
pub const NAME_CRC32_BZIP2: []const u8 = "CRC-32/BZIP2";
pub const NAME_CRC32_CD_ROM_EDC: []const u8 = "CRC-32/CD-ROM-EDC";
pub const NAME_CRC32_CKSUM: []const u8 = "CRC-32/CKSUM";
pub const NAME_CRC32_ISCSI: []const u8 = "CRC-32/ISCSI";
pub const NAME_CRC32_ISO_HDLC: []const u8 = "CRC-32/ISO-HDLC";
pub const NAME_CRC32_JAMCRC: []const u8 = "CRC-32/JAMCRC";
pub const NAME_CRC32_MEF: []const u8 = "CRC-32/MEF";
pub const NAME_CRC32_MPEG_2: []const u8 = "CRC-32/MPEG-2";
pub const NAME_CRC32_XFER: []const u8 = "CRC-32/XFER";
pub const NAME_CRC64_ECMA_182: []const u8 = "CRC-64/ECMA-182";
pub const NAME_CRC64_GO_ISO: []const u8 = "CRC-64/GO-ISO";
pub const NAME_CRC64_MS: []const u8 = "CRC-64/MS";
pub const NAME_CRC64_NVME: []const u8 = "CRC-64/NVME";
pub const NAME_CRC64_REDIS: []const u8 = "CRC-64/REDIS";
pub const NAME_CRC64_WE: []const u8 = "CRC-64/WE";
pub const NAME_CRC64_XZ: []const u8 = "CRC-64/XZ";

/// Supported CRC-16, CRC-32, and CRC-64 algorithms matching `crc_fast::CrcAlgorithm`.
pub enum CrcAlgorithm {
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
    Crc64Custom,

    /// Parses a canonical CRC catalogue name (e.g. `"CRC-32/ISO-HDLC"`).
    pub static fn fromStr(s: []const u8): CrcAlgorithm? {
        if (std.mem.eql(u8, s, NAME_CRC16_ARC)) return .Crc16Arc;
        if (std.mem.eql(u8, s, NAME_CRC16_CDMA2000)) return .Crc16Cdma2000;
        if (std.mem.eql(u8, s, NAME_CRC16_CMS)) return .Crc16Cms;
        if (std.mem.eql(u8, s, NAME_CRC16_DDS_110)) return .Crc16Dds110;
        if (std.mem.eql(u8, s, NAME_CRC16_DECT_R)) return .Crc16DectR;
        if (std.mem.eql(u8, s, NAME_CRC16_DECT_X)) return .Crc16DectX;
        if (std.mem.eql(u8, s, NAME_CRC16_DNP)) return .Crc16Dnp;
        if (std.mem.eql(u8, s, NAME_CRC16_EN_13757)) return .Crc16En13757;
        if (std.mem.eql(u8, s, NAME_CRC16_GENIBUS)) return .Crc16Genibus;
        if (std.mem.eql(u8, s, NAME_CRC16_GSM)) return .Crc16Gsm;
        if (std.mem.eql(u8, s, NAME_CRC16_IBM_3740)) return .Crc16Ibm3740;
        if (std.mem.eql(u8, s, NAME_CRC16_IBM_SDLC)) return .Crc16IbmSdlc;
        if (std.mem.eql(u8, s, NAME_CRC16_ISO_IEC_14443_3_A)) return .Crc16IsoIec144433A;
        if (std.mem.eql(u8, s, NAME_CRC16_KERMIT)) return .Crc16Kermit;
        if (std.mem.eql(u8, s, NAME_CRC16_LJ1200)) return .Crc16Lj1200;
        if (std.mem.eql(u8, s, NAME_CRC16_M17)) return .Crc16M17;
        if (std.mem.eql(u8, s, NAME_CRC16_MAXIM_DOW)) return .Crc16MaximDow;
        if (std.mem.eql(u8, s, NAME_CRC16_MCRF4XX)) return .Crc16Mcrf4xx;
        if (std.mem.eql(u8, s, NAME_CRC16_MODBUS)) return .Crc16Modbus;
        if (std.mem.eql(u8, s, NAME_CRC16_NRSC_5)) return .Crc16Nrsc5;
        if (std.mem.eql(u8, s, NAME_CRC16_OPENSAFETY_A)) return .Crc16OpensafetyA;
        if (std.mem.eql(u8, s, NAME_CRC16_OPENSAFETY_B)) return .Crc16OpensafetyB;
        if (std.mem.eql(u8, s, NAME_CRC16_PROFIBUS)) return .Crc16Profibus;
        if (std.mem.eql(u8, s, NAME_CRC16_RIELLO)) return .Crc16Riello;
        if (std.mem.eql(u8, s, NAME_CRC16_SPI_FUJITSU)) return .Crc16SpiFujitsu;
        if (std.mem.eql(u8, s, NAME_CRC16_T10_DIF)) return .Crc16T10Dif;
        if (std.mem.eql(u8, s, NAME_CRC16_TELEDISK)) return .Crc16Teledisk;
        if (std.mem.eql(u8, s, NAME_CRC16_TMS37157)) return .Crc16Tms37157;
        if (std.mem.eql(u8, s, NAME_CRC16_UMTS)) return .Crc16Umts;
        if (std.mem.eql(u8, s, NAME_CRC16_USB)) return .Crc16Usb;
        if (std.mem.eql(u8, s, NAME_CRC16_XMODEM)) return .Crc16Xmodem;
        if (std.mem.eql(u8, s, NAME_CRC32_AIXM)) return .Crc32Aixm;
        if (std.mem.eql(u8, s, NAME_CRC32_AUTOSAR)) return .Crc32Autosar;
        if (std.mem.eql(u8, s, NAME_CRC32_BASE91_D)) return .Crc32Base91D;
        if (std.mem.eql(u8, s, NAME_CRC32_BZIP2)) return .Crc32Bzip2;
        if (std.mem.eql(u8, s, NAME_CRC32_CD_ROM_EDC)) return .Crc32CdRomEdc;
        if (std.mem.eql(u8, s, NAME_CRC32_CKSUM)) return .Crc32Cksum;
        if (std.mem.eql(u8, s, NAME_CRC32_ISCSI)) return .Crc32Iscsi;
        if (std.mem.eql(u8, s, NAME_CRC32_ISO_HDLC)) return .Crc32IsoHdlc;
        if (std.mem.eql(u8, s, NAME_CRC32_JAMCRC)) return .Crc32Jamcrc;
        if (std.mem.eql(u8, s, NAME_CRC32_MEF)) return .Crc32Mef;
        if (std.mem.eql(u8, s, NAME_CRC32_MPEG_2)) return .Crc32Mpeg2;
        if (std.mem.eql(u8, s, NAME_CRC32_XFER)) return .Crc32Xfer;
        if (std.mem.eql(u8, s, NAME_CRC64_ECMA_182)) return .Crc64Ecma182;
        if (std.mem.eql(u8, s, NAME_CRC64_GO_ISO)) return .Crc64GoIso;
        if (std.mem.eql(u8, s, NAME_CRC64_MS)) return .Crc64Ms;
        if (std.mem.eql(u8, s, NAME_CRC64_NVME)) return .Crc64Nvme;
        if (std.mem.eql(u8, s, NAME_CRC64_REDIS)) return .Crc64Redis;
        if (std.mem.eql(u8, s, NAME_CRC64_WE)) return .Crc64We;
        if (std.mem.eql(u8, s, NAME_CRC64_XZ)) return .Crc64Xz;
        return null;
    }

    /// Returns the canonical CRC catalogue display name.
    pub fn displayName(): []const u8 {
        return switch (_) {
            .Crc16Arc => NAME_CRC16_ARC,
            .Crc16Cdma2000 => NAME_CRC16_CDMA2000,
            .Crc16Cms => NAME_CRC16_CMS,
            .Crc16Dds110 => NAME_CRC16_DDS_110,
            .Crc16DectR => NAME_CRC16_DECT_R,
            .Crc16DectX => NAME_CRC16_DECT_X,
            .Crc16Dnp => NAME_CRC16_DNP,
            .Crc16En13757 => NAME_CRC16_EN_13757,
            .Crc16Genibus => NAME_CRC16_GENIBUS,
            .Crc16Gsm => NAME_CRC16_GSM,
            .Crc16Ibm3740 => NAME_CRC16_IBM_3740,
            .Crc16IbmSdlc => NAME_CRC16_IBM_SDLC,
            .Crc16IsoIec144433A => NAME_CRC16_ISO_IEC_14443_3_A,
            .Crc16Kermit => NAME_CRC16_KERMIT,
            .Crc16Lj1200 => NAME_CRC16_LJ1200,
            .Crc16M17 => NAME_CRC16_M17,
            .Crc16MaximDow => NAME_CRC16_MAXIM_DOW,
            .Crc16Mcrf4xx => NAME_CRC16_MCRF4XX,
            .Crc16Modbus => NAME_CRC16_MODBUS,
            .Crc16Nrsc5 => NAME_CRC16_NRSC_5,
            .Crc16OpensafetyA => NAME_CRC16_OPENSAFETY_A,
            .Crc16OpensafetyB => NAME_CRC16_OPENSAFETY_B,
            .Crc16Profibus => NAME_CRC16_PROFIBUS,
            .Crc16Riello => NAME_CRC16_RIELLO,
            .Crc16SpiFujitsu => NAME_CRC16_SPI_FUJITSU,
            .Crc16T10Dif => NAME_CRC16_T10_DIF,
            .Crc16Teledisk => NAME_CRC16_TELEDISK,
            .Crc16Tms37157 => NAME_CRC16_TMS37157,
            .Crc16Umts => NAME_CRC16_UMTS,
            .Crc16Usb => NAME_CRC16_USB,
            .Crc16Xmodem => NAME_CRC16_XMODEM,
            .Crc32Aixm => NAME_CRC32_AIXM,
            .Crc32Autosar => NAME_CRC32_AUTOSAR,
            .Crc32Base91D => NAME_CRC32_BASE91_D,
            .Crc32Bzip2 => NAME_CRC32_BZIP2,
            .Crc32CdRomEdc => NAME_CRC32_CD_ROM_EDC,
            .Crc32Cksum => NAME_CRC32_CKSUM,
            .Crc32Iscsi => NAME_CRC32_ISCSI,
            .Crc32IsoHdlc => NAME_CRC32_ISO_HDLC,
            .Crc32Jamcrc => NAME_CRC32_JAMCRC,
            .Crc32Mef => NAME_CRC32_MEF,
            .Crc32Mpeg2 => NAME_CRC32_MPEG_2,
            .Crc32Xfer => NAME_CRC32_XFER,
            .Crc64Ecma182 => NAME_CRC64_ECMA_182,
            .Crc64GoIso => NAME_CRC64_GO_ISO,
            .Crc64Ms => NAME_CRC64_MS,
            .Crc64Nvme => NAME_CRC64_NVME,
            .Crc64Redis => NAME_CRC64_REDIS,
            .Crc64We => NAME_CRC64_WE,
            .Crc64Xz => NAME_CRC64_XZ,
            .CrcCustom => "CRC/CUSTOM",
            .Crc32Custom => "CRC-32/CUSTOM",
            .Crc64Custom => "CRC-64/CUSTOM",
        };
    }
}

/// Full Rocksoft CRC parameter specification matching `crc_fast::CrcParams`.
pub struct CrcParams {
    algorithm: CrcAlgorithm,
    name: []const u8,
    width: u8,
    poly: u64,
    init: u64,
    init_algorithm: u64,
    refin: bool,
    refout: bool,
    xorout: u64,
    check: u64,
    residue: u64,

    /// Constructs custom CRC parameters for any 16-, 32-, or 64-bit Rocksoft CRC.
    pub static fn new(
        name: []const u8,
        width: u8,
        poly: u64,
        init: u64,
        reflected: bool,
        xorout: u64,
        check: u64,
    ): CrcParams {
        const init_alg: u64 = if (width == 16 && reflected)
            @as(u64, @bitReverse(@as(u16, @truncate(init))))
        else
            init;
        return CrcParams {
            algorithm: .CrcCustom,
            name: name,
            width: width,
            poly: poly,
            init: init,
            init_algorithm: init_alg,
            refin: reflected,
            refout: reflected,
            xorout: xorout,
            check: check,
            residue: 0,
        };
    }
}

pub const CRC_16_ARC: CrcParams = CrcParams {
    algorithm: .Crc16Arc,
    name: NAME_CRC16_ARC,
    width: 16,
    poly: 0x8005,
    init: 0x0,
    init_algorithm: 0x0,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0xbb3d,
    residue: 0x0,
};

pub const CRC_16_CDMA2000: CrcParams = CrcParams {
    algorithm: .Crc16Cdma2000,
    name: NAME_CRC16_CDMA2000,
    width: 16,
    poly: 0xc867,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x4c06,
    residue: 0x0,
};

pub const CRC_16_CMS: CrcParams = CrcParams {
    algorithm: .Crc16Cms,
    name: NAME_CRC16_CMS,
    width: 16,
    poly: 0x8005,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0xaee7,
    residue: 0x0,
};

pub const CRC_16_DDS_110: CrcParams = CrcParams {
    algorithm: .Crc16Dds110,
    name: NAME_CRC16_DDS_110,
    width: 16,
    poly: 0x8005,
    init: 0x800d,
    init_algorithm: 0x800d,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x9ecf,
    residue: 0x0,
};

pub const CRC_16_DECT_R: CrcParams = CrcParams {
    algorithm: .Crc16DectR,
    name: NAME_CRC16_DECT_R,
    width: 16,
    poly: 0x0589,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x1,
    check: 0x007e,
    residue: 0x0589,
};

pub const CRC_16_DECT_X: CrcParams = CrcParams {
    algorithm: .Crc16DectX,
    name: NAME_CRC16_DECT_X,
    width: 16,
    poly: 0x0589,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x007f,
    residue: 0x0,
};

pub const CRC_16_DNP: CrcParams = CrcParams {
    algorithm: .Crc16Dnp,
    name: NAME_CRC16_DNP,
    width: 16,
    poly: 0x3d65,
    init: 0x0,
    init_algorithm: 0x0,
    refin: true,
    refout: true,
    xorout: 0xffff,
    check: 0xea82,
    residue: 0x66c5,
};

pub const CRC_16_EN_13757: CrcParams = CrcParams {
    algorithm: .Crc16En13757,
    name: NAME_CRC16_EN_13757,
    width: 16,
    poly: 0x3d65,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0xffff,
    check: 0xc2b7,
    residue: 0xa366,
};

pub const CRC_16_GENIBUS: CrcParams = CrcParams {
    algorithm: .Crc16Genibus,
    name: NAME_CRC16_GENIBUS,
    width: 16,
    poly: 0x1021,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: false,
    refout: false,
    xorout: 0xffff,
    check: 0xd64e,
    residue: 0x1d0f,
};

pub const CRC_16_GSM: CrcParams = CrcParams {
    algorithm: .Crc16Gsm,
    name: NAME_CRC16_GSM,
    width: 16,
    poly: 0x1021,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0xffff,
    check: 0xce3c,
    residue: 0x1d0f,
};

pub const CRC_16_IBM_3740: CrcParams = CrcParams {
    algorithm: .Crc16Ibm3740,
    name: NAME_CRC16_IBM_3740,
    width: 16,
    poly: 0x1021,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x29b1,
    residue: 0x0,
};

pub const CRC_16_IBM_SDLC: CrcParams = CrcParams {
    algorithm: .Crc16IbmSdlc,
    name: NAME_CRC16_IBM_SDLC,
    width: 16,
    poly: 0x1021,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: true,
    refout: true,
    xorout: 0xffff,
    check: 0x906e,
    residue: 0xf0b8,
};

pub const CRC_16_ISO_IEC_14443_3_A: CrcParams = CrcParams {
    algorithm: .Crc16IsoIec144433A,
    name: NAME_CRC16_ISO_IEC_14443_3_A,
    width: 16,
    poly: 0x1021,
    init: 0xc6c6,
    init_algorithm: 0x6363,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0xbf05,
    residue: 0x0,
};

pub const CRC_16_KERMIT: CrcParams = CrcParams {
    algorithm: .Crc16Kermit,
    name: NAME_CRC16_KERMIT,
    width: 16,
    poly: 0x1021,
    init: 0x0,
    init_algorithm: 0x0,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0x2189,
    residue: 0x0,
};

pub const CRC_16_LJ1200: CrcParams = CrcParams {
    algorithm: .Crc16Lj1200,
    name: NAME_CRC16_LJ1200,
    width: 16,
    poly: 0x6f63,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0xbdf4,
    residue: 0x0,
};

pub const CRC_16_M17: CrcParams = CrcParams {
    algorithm: .Crc16M17,
    name: NAME_CRC16_M17,
    width: 16,
    poly: 0x5935,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x772b,
    residue: 0x0,
};

pub const CRC_16_MAXIM_DOW: CrcParams = CrcParams {
    algorithm: .Crc16MaximDow,
    name: NAME_CRC16_MAXIM_DOW,
    width: 16,
    poly: 0x8005,
    init: 0x0,
    init_algorithm: 0x0,
    refin: true,
    refout: true,
    xorout: 0xffff,
    check: 0x44c2,
    residue: 0xb001,
};

pub const CRC_16_MCRF4XX: CrcParams = CrcParams {
    algorithm: .Crc16Mcrf4xx,
    name: NAME_CRC16_MCRF4XX,
    width: 16,
    poly: 0x1021,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0x6f91,
    residue: 0x0,
};

pub const CRC_16_MODBUS: CrcParams = CrcParams {
    algorithm: .Crc16Modbus,
    name: NAME_CRC16_MODBUS,
    width: 16,
    poly: 0x8005,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0x4b37,
    residue: 0x0,
};

pub const CRC_16_NRSC_5: CrcParams = CrcParams {
    algorithm: .Crc16Nrsc5,
    name: NAME_CRC16_NRSC_5,
    width: 16,
    poly: 0x080b,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0xa066,
    residue: 0x0,
};

pub const CRC_16_OPENSAFETY_A: CrcParams = CrcParams {
    algorithm: .Crc16OpensafetyA,
    name: NAME_CRC16_OPENSAFETY_A,
    width: 16,
    poly: 0x5935,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x5d38,
    residue: 0x0,
};

pub const CRC_16_OPENSAFETY_B: CrcParams = CrcParams {
    algorithm: .Crc16OpensafetyB,
    name: NAME_CRC16_OPENSAFETY_B,
    width: 16,
    poly: 0x755b,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x20fe,
    residue: 0x0,
};

pub const CRC_16_PROFIBUS: CrcParams = CrcParams {
    algorithm: .Crc16Profibus,
    name: NAME_CRC16_PROFIBUS,
    width: 16,
    poly: 0x1dcf,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: false,
    refout: false,
    xorout: 0xffff,
    check: 0xa819,
    residue: 0xe394,
};

pub const CRC_16_RIELLO: CrcParams = CrcParams {
    algorithm: .Crc16Riello,
    name: NAME_CRC16_RIELLO,
    width: 16,
    poly: 0x1021,
    init: 0xb2aa,
    init_algorithm: 0x554d,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0x63d0,
    residue: 0x0,
};

pub const CRC_16_SPI_FUJITSU: CrcParams = CrcParams {
    algorithm: .Crc16SpiFujitsu,
    name: NAME_CRC16_SPI_FUJITSU,
    width: 16,
    poly: 0x1021,
    init: 0x1d0f,
    init_algorithm: 0x1d0f,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0xe5cc,
    residue: 0x0,
};

pub const CRC_16_T10_DIF: CrcParams = CrcParams {
    algorithm: .Crc16T10Dif,
    name: NAME_CRC16_T10_DIF,
    width: 16,
    poly: 0x8bb7,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0xd0db,
    residue: 0x0,
};

pub const CRC_16_TELEDISK: CrcParams = CrcParams {
    algorithm: .Crc16Teledisk,
    name: NAME_CRC16_TELEDISK,
    width: 16,
    poly: 0xa097,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x0fb3,
    residue: 0x0,
};

pub const CRC_16_TMS37157: CrcParams = CrcParams {
    algorithm: .Crc16Tms37157,
    name: NAME_CRC16_TMS37157,
    width: 16,
    poly: 0x1021,
    init: 0x89ec,
    init_algorithm: 0x3791,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0x26b1,
    residue: 0x0,
};

pub const CRC_16_UMTS: CrcParams = CrcParams {
    algorithm: .Crc16Umts,
    name: NAME_CRC16_UMTS,
    width: 16,
    poly: 0x8005,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0xfee8,
    residue: 0x0,
};

pub const CRC_16_USB: CrcParams = CrcParams {
    algorithm: .Crc16Usb,
    name: NAME_CRC16_USB,
    width: 16,
    poly: 0x8005,
    init: 0xffff,
    init_algorithm: 0xffff,
    refin: true,
    refout: true,
    xorout: 0xffff,
    check: 0xb4c8,
    residue: 0xb001,
};

pub const CRC_16_XMODEM: CrcParams = CrcParams {
    algorithm: .Crc16Xmodem,
    name: NAME_CRC16_XMODEM,
    width: 16,
    poly: 0x1021,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x31c3,
    residue: 0x0,
};

pub const CRC_32_AIXM: CrcParams = CrcParams {
    algorithm: .Crc32Aixm,
    name: NAME_CRC32_AIXM,
    width: 32,
    poly: 0x814141ab,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x3010bf7f,
    residue: 0x0,
};

pub const CRC_32_AUTOSAR: CrcParams = CrcParams {
    algorithm: .Crc32Autosar,
    name: NAME_CRC32_AUTOSAR,
    width: 32,
    poly: 0xf4acfb13,
    init: 0xffffffff,
    init_algorithm: 0xffffffff,
    refin: true,
    refout: true,
    xorout: 0xffffffff,
    check: 0x1697d06a,
    residue: 0x904cddbf,
};

pub const CRC_32_BASE91_D: CrcParams = CrcParams {
    algorithm: .Crc32Base91D,
    name: NAME_CRC32_BASE91_D,
    width: 32,
    poly: 0xa833982b,
    init: 0xffffffff,
    init_algorithm: 0xffffffff,
    refin: true,
    refout: true,
    xorout: 0xffffffff,
    check: 0x87315576,
    residue: 0x45270551,
};

pub const CRC_32_BZIP2: CrcParams = CrcParams {
    algorithm: .Crc32Bzip2,
    name: NAME_CRC32_BZIP2,
    width: 32,
    poly: 0x4c11db7,
    init: 0xffffffff,
    init_algorithm: 0xffffffff,
    refin: false,
    refout: false,
    xorout: 0xffffffff,
    check: 0xfc891918,
    residue: 0xc704dd7b,
};

pub const CRC_32_CD_ROM_EDC: CrcParams = CrcParams {
    algorithm: .Crc32CdRomEdc,
    name: NAME_CRC32_CD_ROM_EDC,
    width: 32,
    poly: 0x8001801b,
    init: 0x0,
    init_algorithm: 0x0,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0x6ec2edc4,
    residue: 0x0,
};

pub const CRC_32_CKSUM: CrcParams = CrcParams {
    algorithm: .Crc32Cksum,
    name: NAME_CRC32_CKSUM,
    width: 32,
    poly: 0x4c11db7,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0xffffffff,
    check: 0x765e7680,
    residue: 0xc704dd7b,
};

pub const CRC_32_ISCSI: CrcParams = CrcParams {
    algorithm: .Crc32Iscsi,
    name: NAME_CRC32_ISCSI,
    width: 32,
    poly: 0x1edc6f41,
    init: 0xffffffff,
    init_algorithm: 0xffffffff,
    refin: true,
    refout: true,
    xorout: 0xffffffff,
    check: 0xe3069283,
    residue: 0xb798b438,
};

pub const CRC_32_ISO_HDLC: CrcParams = CrcParams {
    algorithm: .Crc32IsoHdlc,
    name: NAME_CRC32_ISO_HDLC,
    width: 32,
    poly: 0x4c11db7,
    init: 0xffffffff,
    init_algorithm: 0xffffffff,
    refin: true,
    refout: true,
    xorout: 0xffffffff,
    check: 0xcbf43926,
    residue: 0xdebb20e3,
};

pub const CRC_32_JAMCRC: CrcParams = CrcParams {
    algorithm: .Crc32Jamcrc,
    name: NAME_CRC32_JAMCRC,
    width: 32,
    poly: 0x4c11db7,
    init: 0xffffffff,
    init_algorithm: 0xffffffff,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0x340bc6d9,
    residue: 0x0,
};

pub const CRC_32_MEF: CrcParams = CrcParams {
    algorithm: .Crc32Mef,
    name: NAME_CRC32_MEF,
    width: 32,
    poly: 0x741b8cd7,
    init: 0xffffffff,
    init_algorithm: 0xffffffff,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0xd2c22f51,
    residue: 0x0,
};

pub const CRC_32_MPEG_2: CrcParams = CrcParams {
    algorithm: .Crc32Mpeg2,
    name: NAME_CRC32_MPEG_2,
    width: 32,
    poly: 0x4c11db7,
    init: 0xffffffff,
    init_algorithm: 0xffffffff,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x376e6e7,
    residue: 0x0,
};

pub const CRC_32_XFER: CrcParams = CrcParams {
    algorithm: .Crc32Xfer,
    name: NAME_CRC32_XFER,
    width: 32,
    poly: 0xaf,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0xbd0be338,
    residue: 0x0,
};

pub const CRC_64_ECMA_182: CrcParams = CrcParams {
    algorithm: .Crc64Ecma182,
    name: NAME_CRC64_ECMA_182,
    width: 64,
    poly: 0x42f0e1eba9ea3693,
    init: 0x0,
    init_algorithm: 0x0,
    refin: false,
    refout: false,
    xorout: 0x0,
    check: 0x6c40df5f0b497347,
    residue: 0x0,
};

pub const CRC_64_GO_ISO: CrcParams = CrcParams {
    algorithm: .Crc64GoIso,
    name: NAME_CRC64_GO_ISO,
    width: 64,
    poly: 0x1b,
    init: 0xffffffffffffffff,
    init_algorithm: 0xffffffffffffffff,
    refin: true,
    refout: true,
    xorout: 0xffffffffffffffff,
    check: 0xb90956c775a41001,
    residue: 0x5300000000000000,
};

pub const CRC_64_MS: CrcParams = CrcParams {
    algorithm: .Crc64Ms,
    name: NAME_CRC64_MS,
    width: 64,
    poly: 0x259c84cba6426349,
    init: 0xffffffffffffffff,
    init_algorithm: 0xffffffffffffffff,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0x75d4b74f024eceea,
    residue: 0x0,
};

pub const CRC_64_NVME: CrcParams = CrcParams {
    algorithm: .Crc64Nvme,
    name: NAME_CRC64_NVME,
    width: 64,
    poly: 0xad93d23594c93659,
    init: 0xffffffffffffffff,
    init_algorithm: 0xffffffffffffffff,
    refin: true,
    refout: true,
    xorout: 0xffffffffffffffff,
    check: 0xae8b14860a799888,
    residue: 0xf310303b2b6f6e42,
};

pub const CRC_64_REDIS: CrcParams = CrcParams {
    algorithm: .Crc64Redis,
    name: NAME_CRC64_REDIS,
    width: 64,
    poly: 0xad93d23594c935a9,
    init: 0x0,
    init_algorithm: 0x0,
    refin: true,
    refout: true,
    xorout: 0x0,
    check: 0xe9c6d914c4b8d9ca,
    residue: 0x0,
};

pub const CRC_64_WE: CrcParams = CrcParams {
    algorithm: .Crc64We,
    name: NAME_CRC64_WE,
    width: 64,
    poly: 0x42f0e1eba9ea3693,
    init: 0xffffffffffffffff,
    init_algorithm: 0xffffffffffffffff,
    refin: false,
    refout: false,
    xorout: 0xffffffffffffffff,
    check: 0x62ec59e3f1a4f00a,
    residue: 0xfcacbebd5931a992,
};

pub const CRC_64_XZ: CrcParams = CrcParams {
    algorithm: .Crc64Xz,
    name: NAME_CRC64_XZ,
    width: 64,
    poly: 0x42f0e1eba9ea3693,
    init: 0xffffffffffffffff,
    init_algorithm: 0xffffffffffffffff,
    refin: true,
    refout: true,
    xorout: 0xffffffffffffffff,
    check: 0x995dc9bbdf1939fa,
    residue: 0x49958c9abd7d353f,
};

/// Looks up the predefined `CrcParams` for a standard `CrcAlgorithm`.
pub fn paramsForAlgorithm(algo: CrcAlgorithm): CrcParams {
    return switch (algo) {
        .Crc16Arc => CRC_16_ARC,
        .Crc16Cdma2000 => CRC_16_CDMA2000,
        .Crc16Cms => CRC_16_CMS,
        .Crc16Dds110 => CRC_16_DDS_110,
        .Crc16DectR => CRC_16_DECT_R,
        .Crc16DectX => CRC_16_DECT_X,
        .Crc16Dnp => CRC_16_DNP,
        .Crc16En13757 => CRC_16_EN_13757,
        .Crc16Genibus => CRC_16_GENIBUS,
        .Crc16Gsm => CRC_16_GSM,
        .Crc16Ibm3740 => CRC_16_IBM_3740,
        .Crc16IbmSdlc => CRC_16_IBM_SDLC,
        .Crc16IsoIec144433A => CRC_16_ISO_IEC_14443_3_A,
        .Crc16Kermit => CRC_16_KERMIT,
        .Crc16Lj1200 => CRC_16_LJ1200,
        .Crc16M17 => CRC_16_M17,
        .Crc16MaximDow => CRC_16_MAXIM_DOW,
        .Crc16Mcrf4xx => CRC_16_MCRF4XX,
        .Crc16Modbus => CRC_16_MODBUS,
        .Crc16Nrsc5 => CRC_16_NRSC_5,
        .Crc16OpensafetyA => CRC_16_OPENSAFETY_A,
        .Crc16OpensafetyB => CRC_16_OPENSAFETY_B,
        .Crc16Profibus => CRC_16_PROFIBUS,
        .Crc16Riello => CRC_16_RIELLO,
        .Crc16SpiFujitsu => CRC_16_SPI_FUJITSU,
        .Crc16T10Dif => CRC_16_T10_DIF,
        .Crc16Teledisk => CRC_16_TELEDISK,
        .Crc16Tms37157 => CRC_16_TMS37157,
        .Crc16Umts => CRC_16_UMTS,
        .Crc16Usb => CRC_16_USB,
        .Crc16Xmodem => CRC_16_XMODEM,
        .Crc32Aixm => CRC_32_AIXM,
        .Crc32Autosar => CRC_32_AUTOSAR,
        .Crc32Base91D => CRC_32_BASE91_D,
        .Crc32Bzip2 => CRC_32_BZIP2,
        .Crc32CdRomEdc => CRC_32_CD_ROM_EDC,
        .Crc32Cksum => CRC_32_CKSUM,
        .Crc32Iscsi => CRC_32_ISCSI,
        .Crc32IsoHdlc => CRC_32_ISO_HDLC,
        .Crc32Jamcrc => CRC_32_JAMCRC,
        .Crc32Mef => CRC_32_MEF,
        .Crc32Mpeg2 => CRC_32_MPEG_2,
        .Crc32Xfer => CRC_32_XFER,
        .Crc64Ecma182 => CRC_64_ECMA_182,
        .Crc64GoIso => CRC_64_GO_ISO,
        .Crc64Ms => CRC_64_MS,
        .Crc64Nvme => CRC_64_NVME,
        .Crc64Redis => CRC_64_REDIS,
        .Crc64We => CRC_64_WE,
        .Crc64Xz => CRC_64_XZ,
        .CrcCustom, .Crc32Custom => CRC_32_ISO_HDLC,
        .Crc64Custom => CRC_64_XZ,
    };
}
