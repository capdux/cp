// Tests for crc-fast (crates.io/crc-fast@1.10.0)
const std = @import("std");
import {
    CrcAlgorithm,
    CrcParams,
    Digest,
    checksum,
    checksumWithParams,
    checksumCombine,
    checksumCombineWithParams,
    paramsForAlgorithm,
    getCalculatorTarget,
} from "crc-fast";

fn main(): !void {
    const check_data = "123456789";

    // 1. Standard Rocksoft CRC-16 check vectors ("123456789")
    const crc16_algos: [6]CrcAlgorithm = [
        .Crc16Arc,
        .Crc16Modbus,
        .Crc16Xmodem,
        .Crc16IbmSdlc,
        .Crc16Cdma2000,
        .Crc16Usb,
    ];
    for (algo of crc16_algos) {
        const p = paramsForAlgorithm(algo);
        const got = checksum(algo, check_data);
        if (got != p.check) return error.Crc16CheckFailed;
    }

    // 2. Standard Rocksoft CRC-32 check vectors ("123456789")
    const crc32_algos: [6]CrcAlgorithm = [
        .Crc32IsoHdlc,
        .Crc32Iscsi,
        .Crc32Bzip2,
        .Crc32Mpeg2,
        .Crc32Cksum,
        .Crc32Aixm,
    ];
    for (algo of crc32_algos) {
        const p = paramsForAlgorithm(algo);
        const got = checksum(algo, check_data);
        if (got != p.check) return error.Crc32CheckFailed;
    }
    if (checksum(.Crc32IsoHdlc, check_data) != 0xcbf43926) return error.Crc32IsoHdlcMismatch;
    if (checksum(.Crc32Iscsi, check_data) != 0xe3069283) return error.Crc32IscsiMismatch;

    // 3. Standard Rocksoft CRC-64 check vectors ("123456789")
    const crc64_algos: [7]CrcAlgorithm = [
        .Crc64Ecma182,
        .Crc64GoIso,
        .Crc64Ms,
        .Crc64Nvme,
        .Crc64Redis,
        .Crc64We,
        .Crc64Xz,
    ];
    for (algo of crc64_algos) {
        const p = paramsForAlgorithm(algo);
        const got = checksum(algo, check_data);
        if (got != p.check) return error.Crc64CheckFailed;
    }

    // 4. Slicing-by-16 fast path (>16 bytes) vs streaming 1-byte Digest updates
    const long_msg = "The quick brown fox jumps over the lazy dog! 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const test_algos: [6]CrcAlgorithm = [
        .Crc16Arc,
        .Crc16Xmodem,
        .Crc32IsoHdlc,
        .Crc32Bzip2,
        .Crc64Nvme,
        .Crc64Ecma182,
    ];
    for (algo of test_algos) {
        const bulk = checksum(algo, long_msg);
        let d = Digest.new(algo);
        let i: usize = 0;
        while (i < long_msg.len) : (i += 1) {
            d.update(long_msg[i .. i + 1]);
        }
        if (d.finalize() != bulk) return error.Slice16VsStreamingMismatch;
        if (d.getAmount() != long_msg.len) return error.DigestAmountMismatch;
    }

    // 5. GF(2) CRC combination (checksumCombine & Digest.combine)
    const part1 = long_msg[0..37];
    const part2 = long_msg[37..];
    for (algo of test_algos) {
        const full = checksum(algo, long_msg);
        const c1 = checksum(algo, part1);
        const c2 = checksum(algo, part2);
        const combined = checksumCombine(algo, c1, c2, @as(u64, part2.len));
        if (combined != full) return error.CombineMismatch;

        let d1 = Digest.new(algo);
        d1.update(part1);
        let d2 = Digest.new(algo);
        d2.update(part2);
        d1.combine(d2);
        if (d1.finalize() != full) return error.DigestCombineMismatch;
    }

    // 6. Custom CrcParams (CRC-32/ISO-HDLC constructed dynamically)
    const custom_p = CrcParams.new("CRC-32/CUSTOM", 32, 0x04c11db7, 0xffffffff, true, 0xffffffff, 0xcbf43926);
    if (checksumWithParams(custom_p, check_data) != 0xcbf43926) return error.CustomParamsFailed;
    const cc1 = checksumWithParams(custom_p, "1234");
    const cc2 = checksumWithParams(custom_p, "56789");
    if (checksumCombineWithParams(custom_p, cc1, cc2, 5) != 0xcbf43926) return error.CustomCombineFailed;

    // 7. Algorithm name roundtrip & target string
    const parsed = CrcAlgorithm.fromStr("CRC-64/NVME").?;
    if (parsed != .Crc64Nvme) return error.FromStrFailed;
    if (!std.mem.eql(u8, parsed.displayName(), "CRC-64/NVME")) return error.DisplayNameFailed;
    if (getCalculatorTarget().len == 0) return error.TargetEmpty;
}
