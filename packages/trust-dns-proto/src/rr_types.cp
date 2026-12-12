// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/dns_class.rs, record_type.rs, rr_key.rs, type_bit_map.rs)
// DNSClass, RecordType (full IANA codes + RFC 3597 TYPEnnn), RrKey, and RFC 4034 TypeBitMap.

import { ProtoErr, fmtU64Into, fmtStrInto } from "./error.cp";
import { BinEncoder, BinDecoder } from "./serialize_binary.cp";
import { Name, LowerName, toAsciiUpper } from "./rr_domain.cp";

/// Case-insensitive ASCII equality helper.
fn eqAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (toAsciiUpper(a[i]) != toAsciiUpper(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Parse an unsigned 16-bit decimal integer from ASCII digits.
fn parseU16Decimal(s: []const u8): u16? {
    if (s.len == 0 || s.len > 5) {
        return null;
    }
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch < '0' || ch > '9') {
            return null;
        }
        acc = acc * 10 + ((ch - '0') as u32);
        if (acc > 65535) {
            return null;
        }
        i += 1;
    }
    return acc as u16;
}

/// DNS Record Class (RFC 1035 / RFC 6891).
@[Copy, Clone, Debug]
pub enum DNSClass {
    /// Internet (1)
    IN: void,
    /// Chaos (3)
    CH: void,
    /// Hesiod (4)
    HS: void,
    /// QCLASS NONE (254, RFC 2136)
    NONE: void,
    /// QCLASS * / ANY (255)
    ANY: void,
    /// EDNS0 OPT UDP payload size overloaded in CLASS field (RFC 6891; <512 clamped to 512)
    OPT: u16,
    /// Unknown numeric class (RFC 3597 CLASSnnn)
    Unknown: u16,

    pub static fn fromU16(val: u16): ProtoErr!DNSClass {
        return switch (val) {
            1 => DNSClass.IN,
            3 => DNSClass.CH,
            4 => DNSClass.HS,
            254 => DNSClass.NONE,
            255 => DNSClass.ANY,
            else => error.UnknownDnsClassValue,
        };
    }

    /// Construct a `DNSClass` from any u16, falling back to `Unknown(val)`.
    pub static fn fromU16Lossy(val: u16): DNSClass {
        return switch (val) {
            1 => DNSClass.IN,
            3 => DNSClass.CH,
            4 => DNSClass.HS,
            254 => DNSClass.NONE,
            255 => DNSClass.ANY,
            else => DNSClass { Unknown: val },
        };
    }

    /// Construct an EDNS0 OPT class (RFC 6891: values lower than 512 MUST be treated as 512).
    pub static fn forOpt(val: u16): DNSClass {
        const clamped = if (val < 512) (512 as u16) else val;
        return DNSClass { OPT: clamped };
    }

    /// Parse a DNS class string (`IN`, `CH`, `HS`, `NONE`, `ANY`, `*`, or RFC 3597 `CLASSnnn`).
    pub static fn fromStr(s: []const u8): ProtoErr!DNSClass {
        if (eqAsciiIgnoreCase(s, "IN")) { return DNSClass.IN; }
        if (eqAsciiIgnoreCase(s, "CH")) { return DNSClass.CH; }
        if (eqAsciiIgnoreCase(s, "HS")) { return DNSClass.HS; }
        if (eqAsciiIgnoreCase(s, "NONE")) { return DNSClass.NONE; }
        if (eqAsciiIgnoreCase(s, "ANY") || (s.len == 1 && s[0] == '*')) {
            return DNSClass.ANY;
        }
        if (s.len > 5 && eqAsciiIgnoreCase(s[0..5], "CLASS")) {
            if (num := parseU16Decimal(s[5..s.len])) {
                return DNSClass.fromU16Lossy(num);
            }
        }
        return error.UnknownDnsClassStr;
    }

    pub fn toU16(): u16 {
        return switch (_) {
            .IN => 1,
            .CH => 3,
            .HS => 4,
            .NONE => 254,
            .ANY => 255,
            .OPT => |v| v,
            .Unknown => |v| v,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .IN => "IN",
            .CH => "CH",
            .HS => "HS",
            .NONE => "NONE",
            .ANY => "ANY",
            .OPT => "OPT",
            .Unknown => "CLASS",
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        switch (_) {
            .IN => {
                const pos = fmtStrInto(dst, 0, "IN");
                return dst[0..pos];
            },
            .CH => {
                const pos = fmtStrInto(dst, 0, "CH");
                return dst[0..pos];
            },
            .HS => {
                const pos = fmtStrInto(dst, 0, "HS");
                return dst[0..pos];
            },
            .NONE => {
                const pos = fmtStrInto(dst, 0, "NONE");
                return dst[0..pos];
            },
            .ANY => {
                const pos = fmtStrInto(dst, 0, "ANY");
                return dst[0..pos];
            },
            .OPT => |v| {
                let pos = fmtStrInto(dst, 0, "OPT(");
                pos = fmtU64Into(dst, pos, v as u64);
                pos = fmtStrInto(dst, pos, ")");
                return dst[0..pos];
            },
            .Unknown => |v| {
                let pos = fmtStrInto(dst, 0, "CLASS");
                pos = fmtU64Into(dst, pos, v as u64);
                return dst[0..pos];
            },
        }
    }

    pub fn equals(other: DNSClass): bool {
        return _.toU16() == other.toU16();
    }

    pub fn cmp(other: DNSClass): i32 {
        const a = _.toU16();
        const b = other.toU16();
        if (a < b) { return -1; }
        if (a > b) { return 1; }
        return 0;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emitU16(_.toU16());
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!DNSClass {
        const raw = (decoder.readU16()?).unverified();
        return DNSClass.fromU16(raw);
    }

    pub static fn readForOpt(decoder: *BinDecoder): ProtoErr!DNSClass {
        const raw = (decoder.readU16()?).unverified();
        return DNSClass.forOpt(raw);
    }
}

/// DNS Resource Record Type (RFC 1035, RFC 4034, RFC 5155, RFC 6891, RFC 9460, etc.).
@[Copy, Clone, Debug]
pub enum RecordType {
    /// RFC 1035 IPv4 address (1)
    A: void,
    /// RFC 3596 IPv6 address (28)
    AAAA: void,
    /// ANAME draft-ietf-dnsop-aname (65305)
    ANAME: void,
    /// RFC 1035 ANY / * (255)
    ANY: void,
    /// RFC 1035 Authoritative Zone Transfer (252)
    AXFR: void,
    /// RFC 6844 Certification Authority Authorization (257)
    CAA: void,
    /// RFC 7344 Child DS (59)
    CDS: void,
    /// RFC 7344 Child DNSKEY (60)
    CDNSKEY: void,
    /// RFC 1035 Canonical Name (5)
    CNAME: void,
    /// RFC 7477 Child-to-Parent Synchronization (62)
    CSYNC: void,
    /// RFC 4034 DNS Key (48)
    DNSKEY: void,
    /// RFC 4034 Delegation Signer (43)
    DS: void,
    /// RFC 1035 Host Information (13)
    HINFO: void,
    /// RFC 9460 HTTPS Service Binding (65)
    HTTPS: void,
    /// RFC 1996 Incremental Zone Transfer (251)
    IXFR: void,
    /// RFC 2535 / RFC 2930 Key (25)
    KEY: void,
    /// RFC 1035 Mail Exchange (15)
    MX: void,
    /// RFC 3403 Naming Authority Pointer (35)
    NAPTR: void,
    /// RFC 1035 Authoritative Name Server (2)
    NS: void,
    /// RFC 4034 Next-Secure (47)
    NSEC: void,
    /// RFC 5155 NSEC3 (50)
    NSEC3: void,
    /// RFC 5155 NSEC3 Parameters (51)
    NSEC3PARAM: void,
    /// RFC 1035 NULL (10)
    NULL: void,
    /// RFC 7929 OpenPGP Public Key (61)
    OPENPGPKEY: void,
    /// RFC 6891 EDNS0 Option (41)
    OPT: void,
    /// RFC 1035 Pointer (12)
    PTR: void,
    /// RFC 4034 Resource Record Signature (46)
    RRSIG: void,
    /// RFC 2535 / RFC 2931 SIG(0) (24)
    SIG: void,
    /// RFC 1035 Start of Authority (6)
    SOA: void,
    /// RFC 2782 Service Locator (33)
    SRV: void,
    /// RFC 4255 SSH Fingerprint (44)
    SSHFP: void,
    /// RFC 9460 Service Binding (64)
    SVCB: void,
    /// RFC 6698 TLSA Certificate Association (52)
    TLSA: void,
    /// RFC 8945 Transaction Signature (250)
    TSIG: void,
    /// RFC 1035 Text (16)
    TXT: void,
    /// Unrecognized or generic RFC 3597 type code
    Unknown: u16,
    /// Unspecified / zero record type (0)
    ZERO: void,

    pub static fn fromU16(val: u16): RecordType {
        return switch (val) {
            0 => RecordType.ZERO,
            1 => RecordType.A,
            2 => RecordType.NS,
            5 => RecordType.CNAME,
            6 => RecordType.SOA,
            10 => RecordType.NULL,
            12 => RecordType.PTR,
            13 => RecordType.HINFO,
            15 => RecordType.MX,
            16 => RecordType.TXT,
            24 => RecordType.SIG,
            25 => RecordType.KEY,
            28 => RecordType.AAAA,
            33 => RecordType.SRV,
            35 => RecordType.NAPTR,
            41 => RecordType.OPT,
            43 => RecordType.DS,
            44 => RecordType.SSHFP,
            46 => RecordType.RRSIG,
            47 => RecordType.NSEC,
            48 => RecordType.DNSKEY,
            50 => RecordType.NSEC3,
            51 => RecordType.NSEC3PARAM,
            52 => RecordType.TLSA,
            59 => RecordType.CDS,
            60 => RecordType.CDNSKEY,
            61 => RecordType.OPENPGPKEY,
            62 => RecordType.CSYNC,
            64 => RecordType.SVCB,
            65 => RecordType.HTTPS,
            250 => RecordType.TSIG,
            251 => RecordType.IXFR,
            252 => RecordType.AXFR,
            255 => RecordType.ANY,
            257 => RecordType.CAA,
            65305 => RecordType.ANAME,
            else => RecordType { Unknown: val },
        };
    }

    pub fn toU16(): u16 {
        return switch (_) {
            .ZERO => 0,
            .A => 1,
            .NS => 2,
            .CNAME => 5,
            .SOA => 6,
            .NULL => 10,
            .PTR => 12,
            .HINFO => 13,
            .MX => 15,
            .TXT => 16,
            .SIG => 24,
            .KEY => 25,
            .AAAA => 28,
            .SRV => 33,
            .NAPTR => 35,
            .OPT => 41,
            .DS => 43,
            .SSHFP => 44,
            .RRSIG => 46,
            .NSEC => 47,
            .DNSKEY => 48,
            .NSEC3 => 50,
            .NSEC3PARAM => 51,
            .TLSA => 52,
            .CDS => 59,
            .CDNSKEY => 60,
            .OPENPGPKEY => 61,
            .CSYNC => 62,
            .SVCB => 64,
            .HTTPS => 65,
            .TSIG => 250,
            .IXFR => 251,
            .AXFR => 252,
            .ANY => 255,
            .CAA => 257,
            .ANAME => 65305,
            .Unknown => |v| v,
        };
    }

    /// Parse a DNS record type mnemonic (case-insensitive) or RFC 3597 `TYPEnnn`.
    pub static fn fromStr(s: []const u8): ProtoErr!RecordType {
        if (eqAsciiIgnoreCase(s, "A")) { return RecordType.A; }
        if (eqAsciiIgnoreCase(s, "AAAA")) { return RecordType.AAAA; }
        if (eqAsciiIgnoreCase(s, "ANAME")) { return RecordType.ANAME; }
        if (eqAsciiIgnoreCase(s, "ANY") || (s.len == 1 && s[0] == '*')) { return RecordType.ANY; }
        if (eqAsciiIgnoreCase(s, "AXFR")) { return RecordType.AXFR; }
        if (eqAsciiIgnoreCase(s, "CAA")) { return RecordType.CAA; }
        if (eqAsciiIgnoreCase(s, "CDS")) { return RecordType.CDS; }
        if (eqAsciiIgnoreCase(s, "CDNSKEY")) { return RecordType.CDNSKEY; }
        if (eqAsciiIgnoreCase(s, "CNAME")) { return RecordType.CNAME; }
        if (eqAsciiIgnoreCase(s, "CSYNC")) { return RecordType.CSYNC; }
        if (eqAsciiIgnoreCase(s, "DNSKEY")) { return RecordType.DNSKEY; }
        if (eqAsciiIgnoreCase(s, "DS")) { return RecordType.DS; }
        if (eqAsciiIgnoreCase(s, "HINFO")) { return RecordType.HINFO; }
        if (eqAsciiIgnoreCase(s, "HTTPS")) { return RecordType.HTTPS; }
        if (eqAsciiIgnoreCase(s, "IXFR")) { return RecordType.IXFR; }
        if (eqAsciiIgnoreCase(s, "KEY")) { return RecordType.KEY; }
        if (eqAsciiIgnoreCase(s, "MX")) { return RecordType.MX; }
        if (eqAsciiIgnoreCase(s, "NAPTR")) { return RecordType.NAPTR; }
        if (eqAsciiIgnoreCase(s, "NS")) { return RecordType.NS; }
        if (eqAsciiIgnoreCase(s, "NSEC")) { return RecordType.NSEC; }
        if (eqAsciiIgnoreCase(s, "NSEC3")) { return RecordType.NSEC3; }
        if (eqAsciiIgnoreCase(s, "NSEC3PARAM")) { return RecordType.NSEC3PARAM; }
        if (eqAsciiIgnoreCase(s, "NULL")) { return RecordType.NULL; }
        if (eqAsciiIgnoreCase(s, "OPENPGPKEY")) { return RecordType.OPENPGPKEY; }
        if (eqAsciiIgnoreCase(s, "OPT")) { return RecordType.OPT; }
        if (eqAsciiIgnoreCase(s, "PTR")) { return RecordType.PTR; }
        if (eqAsciiIgnoreCase(s, "RRSIG")) { return RecordType.RRSIG; }
        if (eqAsciiIgnoreCase(s, "SIG")) { return RecordType.SIG; }
        if (eqAsciiIgnoreCase(s, "SOA")) { return RecordType.SOA; }
        if (eqAsciiIgnoreCase(s, "SRV")) { return RecordType.SRV; }
        if (eqAsciiIgnoreCase(s, "SSHFP")) { return RecordType.SSHFP; }
        if (eqAsciiIgnoreCase(s, "SVCB")) { return RecordType.SVCB; }
        if (eqAsciiIgnoreCase(s, "TLSA")) { return RecordType.TLSA; }
        if (eqAsciiIgnoreCase(s, "TSIG")) { return RecordType.TSIG; }
        if (eqAsciiIgnoreCase(s, "TXT")) { return RecordType.TXT; }
        if (eqAsciiIgnoreCase(s, "ZERO")) { return RecordType.ZERO; }
        if (s.len > 4 && eqAsciiIgnoreCase(s[0..4], "TYPE")) {
            if (num := parseU16Decimal(s[4..s.len])) {
                return RecordType.fromU16(num);
            }
        }
        return error.UnknownRecordTypeStr;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .A => "A",
            .AAAA => "AAAA",
            .ANAME => "ANAME",
            .ANY => "ANY",
            .AXFR => "AXFR",
            .CAA => "CAA",
            .CDS => "CDS",
            .CDNSKEY => "CDNSKEY",
            .CNAME => "CNAME",
            .CSYNC => "CSYNC",
            .DNSKEY => "DNSKEY",
            .DS => "DS",
            .HINFO => "HINFO",
            .HTTPS => "HTTPS",
            .IXFR => "IXFR",
            .KEY => "KEY",
            .MX => "MX",
            .NAPTR => "NAPTR",
            .NS => "NS",
            .NSEC => "NSEC",
            .NSEC3 => "NSEC3",
            .NSEC3PARAM => "NSEC3PARAM",
            .NULL => "NULL",
            .OPENPGPKEY => "OPENPGPKEY",
            .OPT => "OPT",
            .PTR => "PTR",
            .RRSIG => "RRSIG",
            .SIG => "SIG",
            .SOA => "SOA",
            .SRV => "SRV",
            .SSHFP => "SSHFP",
            .SVCB => "SVCB",
            .TLSA => "TLSA",
            .TSIG => "TSIG",
            .TXT => "TXT",
            .ZERO => "ZERO",
            .Unknown => "TYPE",
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        switch (_) {
            .Unknown => |v| {
                let pos = fmtStrInto(dst, 0, "TYPE");
                pos = fmtU64Into(dst, pos, v as u64);
                return dst[0..pos];
            },
            else => {
                const pos = fmtStrInto(dst, 0, _.asStr());
                return dst[0..pos];
            },
        }
    }

    pub fn isAny(): bool { return _.toU16() == 255; }
    pub fn isCname(): bool { return _.toU16() == 5; }
    pub fn isNs(): bool { return _.toU16() == 2; }
    pub fn isSoa(): bool { return _.toU16() == 6; }
    pub fn isSrv(): bool { return _.toU16() == 33; }
    pub fn isZero(): bool { return _.toU16() == 0; }

    pub fn isIpAddr(): bool {
        const code = _.toU16();
        return code == 1 || code == 28;
    }

    pub fn isDnssec(): bool {
        return switch (_) {
            .DNSKEY, .CDNSKEY, .DS, .CDS, .KEY, .NSEC, .NSEC3, .NSEC3PARAM, .RRSIG, .SIG, .TSIG => true,
            else => false,
        };
    }

    pub fn isSigned(): bool {
        return switch (_) {
            .NSEC, .NSEC3, .RRSIG, .SIG => true,
            else => false,
        };
    }

    pub fn isPseudo(): bool {
        return switch (_) {
            .OPT, .TSIG, .IXFR, .AXFR, .ANY => true,
            else => false,
        };
    }

    pub fn isUnknown(): bool {
        return switch (_) {
            .Unknown => true,
            else => false,
        };
    }

    pub fn equals(other: RecordType): bool {
        return _.toU16() == other.toU16();
    }

    pub fn cmp(other: RecordType): i32 {
        const a = _.toU16();
        const b = other.toU16();
        if (a < b) { return -1; }
        if (a > b) { return 1; }
        return 0;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emitU16(_.toU16());
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!RecordType {
        const raw = (decoder.readU16()?).unverified();
        return RecordType.fromU16(raw);
    }
}

/// Unique key identifying an RRset: `(LowerName, RecordType)`.
@[Copy, Clone, Debug]
pub struct RrKey {
    name: LowerName = LowerName.root();
    record_type: RecordType = RecordType.ZERO;

    pub static fn init(name: LowerName, record_type: RecordType): RrKey {
        return RrKey {
            name: name,
            record_type: record_type,
        };
    }

    pub static fn fromName(name: Name, record_type: RecordType): RrKey {
        return RrKey {
            name: LowerName.from(name),
            record_type: record_type,
        };
    }

    pub fn getName(): LowerName {
        return _.name;
    }

    pub fn getRecordType(): RecordType {
        return _.record_type;
    }

    pub fn equals(other: RrKey): bool {
        return _.record_type.equals(other.record_type) && _.name.equals(other.name);
    }

    pub fn cmp(other: RrKey): i32 {
        const name_cmp = _.name.cmpCanonical(other.name);
        if (name_cmp != 0) {
            return name_cmp;
        }
        return _.record_type.cmp(other.record_type);
    }

    pub fn hash(): u64 {
        let h = _.name.hash();
        h = h ^ (_.record_type.toU16() as u64);
        h = h *% 0x100000001b3;
        return h;
    }
}

pub const MAX_TYPE_BITMAP_TYPES: usize = 64;

/// Sorted, deduplicated set of `RecordType`s implementing RFC 4034 §4.1.2 Type Bit Maps
/// (used in `NSEC`, `NSEC3`, and `CSYNC` records).
@[Copy, Clone, Debug]
pub struct TypeBitMap {
    types: [MAX_TYPE_BITMAP_TYPES]RecordType = [RecordType.ZERO; MAX_TYPE_BITMAP_TYPES];
    count: u16 = 0;

    pub static fn empty(): TypeBitMap {
        return TypeBitMap {};
    }

    pub static fn fromSlice(slice: []const RecordType): ProtoErr!TypeBitMap {
        let map = TypeBitMap.empty();
        let i: usize = 0;
        while (i < slice.len) {
            map.insert(slice[i])?;
            i += 1;
        }
        return map;
    }

    pub fn len(): usize {
        return _.count as usize;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn asSlice(): []const RecordType {
        return _.types[0..(_.count as usize)];
    }

    pub fn contains(rt: RecordType): bool {
        const target = rt.toU16();
        let lo: usize = 0;
        let hi: usize = _.count as usize;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mid_val = _.types[mid].toU16();
            if (mid_val == target) {
                return true;
            }
            if (mid_val < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return false;
    }

    /// Insert a `RecordType` keeping the array sorted and deduplicated.
    pub fn insert(*_, rt: RecordType): ProtoErr!void {
        const target = rt.toU16();
        let pos: usize = 0;
        while (pos < (_.count as usize)) {
            const cur = _.types[pos].toU16();
            if (cur == target) {
                return;
            }
            if (cur > target) {
                break;
            }
            pos += 1;
        }
        if ((_.count as usize) >= MAX_TYPE_BITMAP_TYPES) {
            return error.BufferTooSmall;
        }
        let shift = _.count as usize;
        while (shift > pos) {
            _.types[shift] = _.types[shift - 1];
            shift -= 1;
        }
        _.types[pos] = rt;
        _.count += 1;
    }

    /// Remove a `RecordType` if present.
    pub fn remove(*_, rt: RecordType): bool {
        const target = rt.toU16();
        let pos: usize = 0;
        while (pos < (_.count as usize)) {
            if (_.types[pos].toU16() == target) {
                let shift = pos;
                while (shift + 1 < (_.count as usize)) {
                    _.types[shift] = _.types[shift + 1];
                    shift += 1;
                }
                _.count -= 1;
                return true;
            }
            pos += 1;
        }
        return false;
    }

    pub fn equals(other: TypeBitMap): bool {
        if (_.count != other.count) {
            return false;
        }
        let i: usize = 0;
        while (i < (_.count as usize)) {
            if (!_.types[i].equals(other.types[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Encode this TypeBitMap in RFC 4034 §4.1.2 wire format:
    /// `[Window Block # (1B)][Bitmap Length (1..32B)][Bitmap bytes...]`.
    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        if (_.count == 0) {
            return;
        }
        let idx: usize = 0;
        while (idx < (_.count as usize)) {
            const first_code = _.types[idx].toU16();
            const window: u8 = (first_code >> 8) as u8;
            let bitmap: [32]u8 = [0; 32];
            let max_byte_idx: usize = 0;

            while (idx < (_.count as usize)) {
                const code = _.types[idx].toU16();
                const cur_win: u8 = (code >> 8) as u8;
                if (cur_win != window) {
                    break;
                }
                const low = (code & 0xFF) as usize;
                const byte_idx = low / 8;
                const bit_shift: u3 = (7 - (low % 8)) as u3;
                bitmap[byte_idx] = bitmap[byte_idx] | ((1 as u8) << bit_shift);
                if (byte_idx > max_byte_idx) {
                    max_byte_idx = byte_idx;
                }
                idx += 1;
            }

            const bitmap_len = max_byte_idx + 1;
            encoder.emit(window)?;
            encoder.emit(bitmap_len as u8)?;
            encoder.emitVec(bitmap[0..bitmap_len])?;
        }
    }

    /// Decode an RFC 4034 §4.1.2 TypeBitMap of exact byte length `rdata_len`.
    pub static fn read(decoder: *BinDecoder, rdata_len: usize): ProtoErr!TypeBitMap {
        let map = TypeBitMap.empty();
        let remaining = rdata_len;
        let last_window: i32 = -1;

        while (remaining > 0) {
            if (remaining < 2) {
                return error.InvalidBitMap;
            }
            const window = (decoder.pop()?).unverified();
            const bitmap_len = (decoder.pop()?).unverified() as usize;
            remaining -= 2;

            // RFC 4034 §4.1.2: window blocks must be strictly increasing, bitmap_len in 1..=32.
            if ((window as i32) <= last_window) {
                return error.InvalidBitMap;
            }
            if (bitmap_len == 0 || bitmap_len > 32 || bitmap_len > remaining) {
                return error.InvalidBitMap;
            }
            last_window = window as i32;

            const bytes = (decoder.readSlice(bitmap_len)?).unverified();
            remaining -= bitmap_len;

            // RFC 4034 §4.1.2: trailing zero octets in bitmap are forbidden.
            if (bytes[bitmap_len - 1] == 0) {
                return error.InvalidBitMap;
            }

            let byte_idx: usize = 0;
            while (byte_idx < bitmap_len) {
                const octet = bytes[byte_idx];
                if (octet != 0) {
                    let bit: usize = 0;
                    while (bit < 8) {
                        const shift: u3 = (7 - bit) as u3;
                        if ((octet & ((1 as u8) << shift)) != 0) {
                            const code: u16 = ((window as u16) << 8) | ((byte_idx * 8 + bit) as u16);
                            map.insert(RecordType.fromU16(code))?;
                        }
                        bit += 1;
                    }
                }
                byte_idx += 1;
            }
        }
        return map;
    }

    /// Format space-separated record type mnemonics into `dst`.
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        let i: usize = 0;
        while (i < (_.count as usize)) {
            if (i > 0) {
                if (pos >= dst.len) { return error.BufferTooSmall; }
                dst[pos] = ' ';
                pos += 1;
            }
            const part = _.types[i].formatInto(dst[pos..dst.len])?;
            pos += part.len;
            i += 1;
        }
        return dst[0..pos];
    }
}

/// Alias matching upstream `RecordTypeSet`.
pub type RecordTypeSet = TypeBitMap;

// ============================================================================
// Extended IANA RecordType Metadata & TypeBitMap Set Algebra
// ============================================================================

/// Return the primary IETF RFC number defining `rt`, or 0 for unknown types.
pub fn recordTypeRfc(rt: RecordType): u16 {
    return switch (rt) {
        .A, .NS, .CNAME, .SOA, .NULL, .PTR, .HINFO, .MX, .TXT, .AXFR, .ANY => 1035,
        .IXFR => 1996,
        .SIG, .KEY => 2535,
        .SRV => 2782,
        .NAPTR => 3403,
        .AAAA => 3596,
        .DS, .RRSIG, .NSEC, .DNSKEY => 4034,
        .SSHFP => 4255,
        .NSEC3, .NSEC3PARAM => 5155,
        .TLSA => 6698,
        .CAA => 6844,
        .OPT => 6891,
        .CDS, .CDNSKEY => 7344,
        .CSYNC => 7477,
        .OPENPGPKEY => 7929,
        .TSIG => 8945,
        .SVCB, .HTTPS => 9460,
        else => 0,
    };
}

/// Returns true if RFC 3597 §4 permits DNS name compression inside this RR type's RDATA.
/// Only well-known RFC 1035 types (NS, CNAME, SOA, PTR, MX) allow RDATA compression.
pub fn recordTypeAllowsRdataCompression(rt: RecordType): bool {
    return switch (rt) {
        .NS, .CNAME, .SOA, .PTR, .MX => true,
        else => false,
    };
}

/// Returns true if this record type triggers additional-section glue processing (NS, MX, SRV, SVCB, HTTPS).
pub fn recordTypeNeedsAdditionalSection(rt: RecordType): bool {
    return switch (rt) {
        .NS, .MX, .SRV, .SVCB, .HTTPS => true,
        else => false,
    };
}

/// Returns true if `cls` is the standard Internet class `IN`.
pub fn dnsClassIsInternet(cls: DNSClass): bool {
    return cls.toU16() == 1;
}

/// Extract the EDNS0 UDP payload size from an `OPT` `DNSClass`, or `null` if not `OPT`.
pub fn dnsClassOptPayloadSize(cls: DNSClass): u16? {
    return switch (cls) {
        .OPT => |v| v,
        else => null,
    };
}

/// Iterator over all `RecordType`s in a `TypeBitMap` in ascending numeric order.
@[Copy, Clone, Debug]
pub struct TypeBitMapIter {
    map: TypeBitMap;
    idx: usize = 0;

    pub static fn init(map: TypeBitMap): TypeBitMapIter {
        return TypeBitMapIter { map: map, idx: 0 };
    }

    pub fn next(*_): RecordType? {
        if (_.idx >= (_.map.count as usize)) {
            return null;
        }
        const rt = _.map.types[_.idx];
        _.idx += 1;
        return rt;
    }

    pub fn remaining(): usize {
        if (_.idx >= (_.map.count as usize)) { return 0; }
        return (_.map.count as usize) - _.idx;
    }
}

/// Compute the set union of two `TypeBitMap`s.
pub fn typeBitMapUnion(a: TypeBitMap, b: TypeBitMap): ProtoErr!TypeBitMap {
    let out = a;
    let i: usize = 0;
    while (i < (b.count as usize)) {
        out.insert(b.types[i])?;
        i += 1;
    }
    return out;
}

/// Compute the set intersection of two `TypeBitMap`s.
pub fn typeBitMapIntersection(a: TypeBitMap, b: TypeBitMap): ProtoErr!TypeBitMap {
    let out = TypeBitMap.empty();
    let i: usize = 0;
    while (i < (a.count as usize)) {
        if (b.contains(a.types[i])) {
            out.insert(a.types[i])?;
        }
        i += 1;
    }
    return out;
}

/// Compute the set difference `a \ b` of two `TypeBitMap`s.
pub fn typeBitMapDifference(a: TypeBitMap, b: TypeBitMap): ProtoErr!TypeBitMap {
    let out = TypeBitMap.empty();
    let i: usize = 0;
    while (i < (a.count as usize)) {
        if (!b.contains(a.types[i])) {
            out.insert(a.types[i])?;
        }
        i += 1;
    }
    return out;
}

/// Returns true if every type in `subset` is also present in `superset`.
pub fn typeBitMapIsSubset(subset: TypeBitMap, superset: TypeBitMap): bool {
    let i: usize = 0;
    while (i < (subset.count as usize)) {
        if (!superset.contains(subset.types[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}
