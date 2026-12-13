// Type definitions for CP

export class DnsClient {
    name_server: SocketAddr,
    timeout_ms: u64,
    use_edns: bool,
    dnssec_ok: bool,
    queries_built: u64,
    fn init(name_server: SocketAddr): DnsClient;
    fn withTimeoutMs(_: auto, ms: u64): &mut DnsClient;
    fn enableEdns(_: auto, enabled: bool): &mut DnsClient;
    fn enableDnssec(_: auto, enabled: bool): &mut DnsClient;
    fn buildQuery(_: auto, alloc: std.mem.Allocator, rt: &mut RuntimeContext, name: &[]u8, qtype: RecordType): !DnsMessage;
    fn buildNotify(_: auto, alloc: std.mem.Allocator, rt: &mut RuntimeContext, zone_name: &[]u8): !DnsMessage;
    fn buildUpdateCreate(_: auto, alloc: std.mem.Allocator, rt: &mut RuntimeContext, zone: &[]u8, record: DnsRecord): !DnsMessage;
    fn buildUpdateAppend(_: auto, alloc: std.mem.Allocator, rt: &mut RuntimeContext, zone: &[]u8, record: DnsRecord, must_exist: bool): !DnsMessage;
    fn buildUpdateDeleteRrset(_: auto, alloc: std.mem.Allocator, rt: &mut RuntimeContext, zone: &[]u8, name: &[]u8, rr_type: RecordType): !DnsMessage;
}

export class DnssecClient {
    client: DnsClient,
    validator: DnssecDnsHandle,
    fn init(alloc: std.mem.Allocator, name_server: SocketAddr): !DnssecClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MemoizedEntry {
    qname: []u8,
    qtype: RecordType,
    response: DnsMessage,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MemoizeClientHandle {
    entries: std.ArrayList(MemoizedEntry),
    hits: u64,
    misses: u64,
    fn init(): MemoizeClientHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(_: auto, alloc: std.mem.Allocator, qname: &[]u8, qtype: RecordType): !DnsMessage?;
    fn put(_: auto, alloc: std.mem.Allocator, qname: &[]u8, qtype: RecordType, resp: &DnsMessage): !void;
    fn len(): usize;
}

export error AfsdbRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class AfsdbRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class AfsdbRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): AfsdbRdataMetadata;
    fn init(): AfsdbRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut AfsdbRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut AfsdbRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !AfsdbRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error AnameRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class AnameRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class AnameRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): AnameRdataMetadata;
    fn init(): AnameRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut AnameRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut AnameRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !AnameRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error CdnskeyRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class CdnskeyRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class CdnskeyRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): CdnskeyRdataMetadata;
    fn init(): CdnskeyRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut CdnskeyRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut CdnskeyRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !CdnskeyRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error CdsRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class CdsRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class CdsRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): CdsRdataMetadata;
    fn init(): CdsRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut CdsRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut CdsRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !CdsRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error CertRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class CertRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class CertRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): CertRdataMetadata;
    fn init(): CertRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut CertRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut CertRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !CertRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error CnameRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class CnameRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class CnameRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): CnameRdataMetadata;
    fn init(): CnameRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut CnameRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut CnameRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !CnameRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error CsyncRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class CsyncRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class CsyncRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): CsyncRdataMetadata;
    fn init(): CsyncRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut CsyncRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut CsyncRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !CsyncRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error DhcidRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class DhcidRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class DhcidRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): DhcidRdataMetadata;
    fn init(): DhcidRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut DhcidRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut DhcidRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !DhcidRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error DsRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class DsRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class DsRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): DsRdataMetadata;
    fn init(): DsRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut DsRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut DsRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !DsRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error HinfoRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class HinfoRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class HinfoRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): HinfoRdataMetadata;
    fn init(): HinfoRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut HinfoRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut HinfoRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !HinfoRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error HipRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class HipRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class HipRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): HipRdataMetadata;
    fn init(): HipRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut HipRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut HipRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !HipRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error IpsecKeyRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class IpsecKeyRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class IpsecKeyRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): IpsecKeyRdataMetadata;
    fn init(): IpsecKeyRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut IpsecKeyRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut IpsecKeyRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !IpsecKeyRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error KxRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class KxRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class KxRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): KxRdataMetadata;
    fn init(): KxRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut KxRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut KxRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !KxRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error LocRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class LocRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class LocRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): LocRdataMetadata;
    fn init(): LocRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut LocRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut LocRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !LocRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error NaptrRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class NaptrRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class NaptrRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): NaptrRdataMetadata;
    fn init(): NaptrRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut NaptrRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut NaptrRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !NaptrRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error NsRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class NsRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class NsRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): NsRdataMetadata;
    fn init(): NsRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut NsRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut NsRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !NsRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error NsecBitmapCodecError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class NsecBitmapCodecMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class NsecBitmapCodec {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): NsecBitmapCodecMetadata;
    fn init(): NsecBitmapCodec;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut NsecBitmapCodec;
    fn withTtlHint(_: auto, ttl: u32): &mut NsecBitmapCodec;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !NsecBitmapCodec;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error OpenPgpKeyRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class OpenPgpKeyRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class OpenPgpKeyRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): OpenPgpKeyRdataMetadata;
    fn init(): OpenPgpKeyRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut OpenPgpKeyRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut OpenPgpKeyRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !OpenPgpKeyRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error PtrRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class PtrRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class PtrRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): PtrRdataMetadata;
    fn init(): PtrRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut PtrRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut PtrRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !PtrRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error RpRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class RpRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class RpRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): RpRdataMetadata;
    fn init(): RpRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut RpRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut RpRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !RpRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error SmimeaRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class SmimeaRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class SmimeaRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): SmimeaRdataMetadata;
    fn init(): SmimeaRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut SmimeaRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut SmimeaRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !SmimeaRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error SshfpRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class SshfpRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class SshfpRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): SshfpRdataMetadata;
    fn init(): SshfpRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut SshfpRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut SshfpRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !SshfpRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error UriRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class UriRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class UriRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): UriRdataMetadata;
    fn init(): UriRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut UriRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut UriRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !UriRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export error ZonemdRdataError { BufferTooShort, InvalidWireFormat, InvalidLabelLength, PayloadTooLarge, UnsupportedAlgorithm, ChecksumMismatch }

export class ZonemdRdataMetadata {
    rtype: u16,
    rfc_code: string,
    description: string,
    sample_repr: string,
    canonical_lowercase: bool,
    compressible: bool,
}

export class ZonemdRdata {
    flags_or_pref: u16,
    proto_or_tag: u16,
    algorithm: u8,
    digest_type: u8,
    primary_buf: [256]u8,
    primary_len: usize,
    secondary_buf: [256]u8,
    secondary_len: usize,
    raw_payload: [512]u8,
    raw_len: usize,
    ttl_hint: u32,
    fn metadata(): ZonemdRdataMetadata;
    fn init(): ZonemdRdata;
    fn setPrimary(_: auto, data: string): !void;
    fn setSecondary(_: auto, data: string): !void;
    fn setRawPayload(_: auto, bytes: &[]u8): !void;
    fn primarySlice(_: auto): &[]u8;
    fn secondarySlice(_: auto): &[]u8;
    fn rawSlice(_: auto): &[]u8;
    fn withHeader(_: auto, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): &mut ZonemdRdata;
    fn withTtlHint(_: auto, ttl: u32): &mut ZonemdRdata;
    fn wireLength(): usize;
    fn encodeWire(out: []u8): !usize;
    fn decodeWire(buf: &[]u8): !ZonemdRdata;
    fn canonicalHash(): u64;
    fn formatZoneLine(alloc: std.mem.Allocator, owner: string): !string;
    fn isValid(): bool;
}

export fn formatDnsMessageSummary(alloc: std.mem.Allocator, msg: &DnsMessage): ![]u8;
export class ParsedDnsServerUri {
    protocol: DnsProtocol,
    host: []u8,
    port: u16,
    path: []u8,
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !ParsedDnsServerUri;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class CnameChainTracker {
    visited: std.ArrayList([]u8),
    fn init(): CnameChainTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn recordHop(_: auto, alloc: std.mem.Allocator, target: &[]u8): !bool;
    fn hopCount(): usize;
}

export fn buildZoneDelegationChain(alloc: std.mem.Allocator, target_zone: &[]u8): !std.ArrayList([]u8);
export enum WildcardVerification {
    ExactMatch,
    WildcardExpanded,
    InvalidSigner,
    InvalidLabelCount
}

export fn checkRrsigLabelsAndSigner(owner_name: &[]u8, rrsig: &RrsigRecord): WildcardVerification;
export fn synthesizeWildcardName(alloc: std.mem.Allocator, owner_name: &[]u8, sig_labels: u8): !([]u8)?;
export fn computeDsDigest(alloc: std.mem.Allocator, owner_name: &[]u8, key: &DnskeyRecord, digest_type: DigestType): ![]u8;
export fn buildDsFromDnskey(alloc: std.mem.Allocator, owner_name: &[]u8, key: &DnskeyRecord, digest_type: DigestType): !DsRecord;
export fn verifyDsMatchesDnskey(alloc: std.mem.Allocator, owner_name: &[]u8, ds: &DsRecord, key: &DnskeyRecord): !bool;
export fn decodeDnskeyRdata(alloc: std.mem.Allocator, rdata: &[]u8): !DnskeyRecord;
export fn encodeDsRdata(alloc: std.mem.Allocator, ds: &DsRecord): ![]u8;
export fn decodeDsRdata(alloc: std.mem.Allocator, rdata: &[]u8): !DsRecord;
export enum EcdsaP256VerifierOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class EcdsaP256VerifierPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class EcdsaP256Verifier {
    policy: EcdsaP256VerifierPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): EcdsaP256VerifierPolicy;
    fn init(policy: EcdsaP256VerifierPolicy): EcdsaP256Verifier;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): EcdsaP256VerifierOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): EcdsaP256VerifierOutcome;
    fn recordInsecure(_: auto): EcdsaP256VerifierOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum EcdsaP384VerifierOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class EcdsaP384VerifierPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class EcdsaP384Verifier {
    policy: EcdsaP384VerifierPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): EcdsaP384VerifierPolicy;
    fn init(policy: EcdsaP384VerifierPolicy): EcdsaP384Verifier;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): EcdsaP384VerifierOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): EcdsaP384VerifierOutcome;
    fn recordInsecure(_: auto): EcdsaP384VerifierOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum Ed25519VerifierOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class Ed25519VerifierPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class Ed25519Verifier {
    policy: Ed25519VerifierPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): Ed25519VerifierPolicy;
    fn init(policy: Ed25519VerifierPolicy): Ed25519Verifier;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): Ed25519VerifierOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): Ed25519VerifierOutcome;
    fn recordInsecure(_: auto): Ed25519VerifierOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum RsaSha256VerifierOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class RsaSha256VerifierPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class RsaSha256Verifier {
    policy: RsaSha256VerifierPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): RsaSha256VerifierPolicy;
    fn init(policy: RsaSha256VerifierPolicy): RsaSha256Verifier;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): RsaSha256VerifierOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): RsaSha256VerifierOutcome;
    fn recordInsecure(_: auto): RsaSha256VerifierOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum ChainOfTrustWalkerOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class ChainOfTrustWalkerPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class ChainOfTrustWalker {
    policy: ChainOfTrustWalkerPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): ChainOfTrustWalkerPolicy;
    fn init(policy: ChainOfTrustWalkerPolicy): ChainOfTrustWalker;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): ChainOfTrustWalkerOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): ChainOfTrustWalkerOutcome;
    fn recordInsecure(_: auto): ChainOfTrustWalkerOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum EdnsCookieCodecOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class EdnsCookieCodecPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class EdnsCookieCodec {
    policy: EdnsCookieCodecPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): EdnsCookieCodecPolicy;
    fn init(policy: EdnsCookieCodecPolicy): EdnsCookieCodec;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): EdnsCookieCodecOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): EdnsCookieCodecOutcome;
    fn recordInsecure(_: auto): EdnsCookieCodecOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum EdnsEcsSubnetCodecOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class EdnsEcsSubnetCodecPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class EdnsEcsSubnetCodec {
    policy: EdnsEcsSubnetCodecPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): EdnsEcsSubnetCodecPolicy;
    fn init(policy: EdnsEcsSubnetCodecPolicy): EdnsEcsSubnetCodec;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): EdnsEcsSubnetCodecOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): EdnsEcsSubnetCodecOutcome;
    fn recordInsecure(_: auto): EdnsEcsSubnetCodecOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum EdnsEdeRegistryOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class EdnsEdeRegistryPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class EdnsEdeRegistry {
    policy: EdnsEdeRegistryPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): EdnsEdeRegistryPolicy;
    fn init(policy: EdnsEdeRegistryPolicy): EdnsEdeRegistry;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): EdnsEdeRegistryOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): EdnsEdeRegistryOutcome;
    fn recordInsecure(_: auto): EdnsEdeRegistryOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum KeyRolloverFsmOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class KeyRolloverFsmPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class KeyRolloverFsm {
    policy: KeyRolloverFsmPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): KeyRolloverFsmPolicy;
    fn init(policy: KeyRolloverFsmPolicy): KeyRolloverFsm;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): KeyRolloverFsmOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): KeyRolloverFsmOutcome;
    fn recordInsecure(_: auto): KeyRolloverFsmOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum NegativeCacheSynthOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class NegativeCacheSynthPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class NegativeCacheSynth {
    policy: NegativeCacheSynthPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): NegativeCacheSynthPolicy;
    fn init(policy: NegativeCacheSynthPolicy): NegativeCacheSynth;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): NegativeCacheSynthOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): NegativeCacheSynthOutcome;
    fn recordInsecure(_: auto): NegativeCacheSynthOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum Nsec3OptOutCheckerOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class Nsec3OptOutCheckerPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class Nsec3OptOutChecker {
    policy: Nsec3OptOutCheckerPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): Nsec3OptOutCheckerPolicy;
    fn init(policy: Nsec3OptOutCheckerPolicy): Nsec3OptOutChecker;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): Nsec3OptOutCheckerOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): Nsec3OptOutCheckerOutcome;
    fn recordInsecure(_: auto): Nsec3OptOutCheckerOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export enum NsecClosestEncloserOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded
}

export class NsecClosestEncloserPolicy {
    code_id: u16,
    min_sig_bytes: usize,
    max_iterations: u16,
    clock_skew_secs: u64,
    allow_opt_out: bool,
    require_strict_rfc: bool,
}

export class NsecClosestEncloser {
    policy: NsecClosestEncloserPolicy,
    checks_total: u64,
    checks_verified: u64,
    checks_bogus: u64,
    checks_insecure: u64,
    last_key_tag: u16,
    last_digest: [32]u8,
    fn defaultPolicy(): NsecClosestEncloserPolicy;
    fn init(policy: NsecClosestEncloserPolicy): NsecClosestEncloser;
    fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): NsecClosestEncloserOutcome;
    fn verifyEnvelope(_: auto, key_tag: u16, key_bytes: &[]u8, sig_bytes: &[]u8, iterations: u16): NsecClosestEncloserOutcome;
    fn recordInsecure(_: auto): NsecClosestEncloserOutcome;
    fn passRatePercent(): u32;
    fn digestPrefixHex(alloc: std.mem.Allocator): !string;
    fn describe(): string;
}

export class NsecRecord {
    owner_name: []u8,
    next_domain_name: []u8,
    types: TypeBitMap,
    fn init(alloc: std.mem.Allocator, owner: &[]u8, next_domain: &[]u8): !NsecRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn coversName(alloc: std.mem.Allocator, target_name: &[]u8): !bool;
    fn matchesOwner(name: &[]u8): bool;
}

export fn canonicalDnsNameCmp(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): !i32;
export fn verifyNsecNoData(qname: &[]u8, qtype: RecordType, records: &[]NsecRecord): Proof;
export fn verifyNsecNxDomain(alloc: std.mem.Allocator, qname: &[]u8, wildcard_name: &[]u8, records: &[]NsecRecord): !Proof;
export class Nsec3IterationLimits {
    soft_limit: u16,
    hard_limit: u16,
    fn defaultLimits(): Nsec3IterationLimits;
    fn evaluate(iterations: u16): Proof;
}

export class Nsec3Record {
    owner_hash_b32: []u8,
    zone_name: []u8,
    hash_algorithm: u8,
    flags: u8,
    iterations: u16,
    salt: []u8,
    next_hashed_owner: []u8,
    types: TypeBitMap,
    fn init(alloc: std.mem.Allocator, owner_hash_b32: &[]u8, zone_name: &[]u8, flags: u8, iterations: u16, salt: &[]u8, next_hash_raw: &[]u8): !Nsec3Record;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOptOut(): bool;
    fn coversHash(alloc: std.mem.Allocator, target_b32: &[]u8): !bool;
    fn matchesHash(target_b32: &[]u8): bool;
}

export fn computeNsec3HashSha1(alloc: std.mem.Allocator, name: &[]u8, salt: &[]u8, iterations: u16): ![20]u8;
export fn encodeBase32Hex(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn verifyNsec3NoData(alloc: std.mem.Allocator, qname: &[]u8, qtype: RecordType, records: &[]Nsec3Record, limits: Nsec3IterationLimits): !Proof;
export fn verifyNsec3NxDomain(alloc: std.mem.Allocator, qname: &[]u8, closest_encloser: &[]u8, next_closer: &[]u8, records: &[]Nsec3Record, limits: Nsec3IterationLimits): !Proof;
export fn encodeRrsigPrefix(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, rrsig: &RrsigRecord): !void;
export fn encodeRrsigRdata(alloc: std.mem.Allocator, rrsig: &RrsigRecord): ![]u8;
export fn decodeRrsigRdata(alloc: std.mem.Allocator, rdata: &[]u8): !RrsigRecord;
export fn buildRrsigTbsData(alloc: std.mem.Allocator, rrsig: &RrsigRecord, rrset: &[]DnsRecord): ![]u8;
export class TrustAnchorKey {
    zone: []u8,
    key_tag: u16,
    algorithm: DnssecAlgorithm,
    public_key: []u8,
    fn init(alloc: std.mem.Allocator, zone: &[]u8, key_tag: u16, alg: DnssecAlgorithm, pub_key: &[]u8): !TrustAnchorKey;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TrustAnchor {
    keys: std.ArrayList(TrustAnchorKey),
    fn defaultRoot(alloc: std.mem.Allocator): !TrustAnchor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insertKey(_: auto, alloc: std.mem.Allocator, zone: &[]u8, key: &DnskeyRecord): !void;
    fn contains(zone: &[]u8, key_tag: u16, alg: DnssecAlgorithm): bool;
    fn len(): usize;
}

export class ValidationCacheEntry {
    name: []u8,
    rr_type: RecordType,
    proof: Proof,
    expires_at_secs: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ValidationCache {
    entries: std.ArrayList(ValidationCacheEntry),
    max_entries: usize,
    hits: u64,
    misses: u64,
    fn init(max_entries: usize): ValidationCache;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(_: auto, name: &[]u8, rr_type: RecordType, now_secs: u32): Proof?;
    fn put(_: auto, alloc: std.mem.Allocator, name: &[]u8, rr_type: RecordType, proof: Proof, ttl_secs: u32, now_secs: u32): !void;
    fn len(): usize;
}

export enum DnssecAlgorithm {
    RsaSha1 = 5,
    RsaSha1Nsec3Sha1 = 7,
    RsaSha256 = 8,
    RsaSha512 = 10,
    EcdsaP256Sha256 = 13,
    EcdsaP384Sha384 = 14,
    Ed25519 = 15,
    Ed448 = 16,
    Unknown = 255
}

export enum DigestType {
    Sha1 = 1,
    Sha256 = 2,
    Sha384 = 4
}

export class DnskeyRecord {
    flags: u16,
    protocol: u8,
    algorithm: DnssecAlgorithm,
    public_key: []u8,
    fn init(alloc: std.mem.Allocator, flags: u16, alg: DnssecAlgorithm, pub_key: &[]u8): !DnskeyRecord;
    fn clone(alloc: std.mem.Allocator): !DnskeyRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isZoneKey(): bool;
    fn isSecureEntryPoint(): bool;
    fn isRevoked(): bool;
    fn calculateKeyTag(): u16;
    fn encodeRdata(alloc: std.mem.Allocator): ![]u8;
}

export class DsRecord {
    key_tag: u16,
    algorithm: DnssecAlgorithm,
    digest_type: DigestType,
    digest: []u8,
    fn init(alloc: std.mem.Allocator, key_tag: u16, alg: DnssecAlgorithm, dt: DigestType, digest: &[]u8): !DsRecord;
    fn clone(alloc: std.mem.Allocator): !DsRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matchesKey(key: &DnskeyRecord): bool;
}

export class RrsigRecord {
    type_covered: RecordType,
    algorithm: DnssecAlgorithm,
    labels: u8,
    original_ttl: u32,
    sig_expiration: u32,
    sig_inception: u32,
    key_tag: u16,
    signer_name: []u8,
    signature: []u8,
    fn init(alloc: std.mem.Allocator, type_covered: RecordType, alg: DnssecAlgorithm, labels: u8, orig_ttl: u32, inception: u32, expiration: u32, key_tag: u16, signer_name: &[]u8, sig: &[]u8): !RrsigRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isValidAt(now_secs: u32): bool;
}

export class TypeBitMap {
    types: std.ArrayList(RecordType),
    fn init(): TypeBitMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, rt: RecordType): !void;
    fn contains(rt: RecordType): bool;
    fn count(): usize;
    fn encodeWindow0(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, wire: &[]u8): !TypeBitMap;
}

export class ValidationVerdict {
    proof: Proof,
    error_kind: ProofErrorKind?,
    validated_by_key_tag: u16?,
    from_cache: bool,
    fn secure(key_tag: u16): ValidationVerdict;
    fn insecure(): ValidationVerdict;
    fn bogus(kind: ProofErrorKind): ValidationVerdict;
}

export class DnssecDnsHandle {
    trust_anchor: TrustAnchor,
    nsec3_limits: Nsec3IterationLimits,
    cache: ValidationCache,
    max_depth: u8,
    validations_run: u64,
    fn init(alloc: std.mem.Allocator): !DnssecDnsHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withNsec3IterationLimits(_: auto, soft: u16, hard: u16): &mut DnssecDnsHandle;
    fn verifyRrsigWithKey(_: auto, alloc: std.mem.Allocator, zone_name: &[]u8, rrsig: &RrsigRecord, key: &DnskeyRecord, parent_ds: (&DsRecord)?, now_secs: u32): !ValidationVerdict;
    fn verifyNoData(_: auto, alloc: std.mem.Allocator, qname: &[]u8, qtype: RecordType, nsec_records: &[]NsecRecord, nsec3_records: &[]Nsec3Record): !ValidationVerdict;
}

export error DnsNetErr { Timeout, IoError, ConnectionClosed, MessageTooShort, InvalidLabel, CompressionLoop, InvalidName, InvalidResponse, InvalidQueryId, TruncatedMessage, MaxActiveRequests, BufferFull, NoRecordsFound, NxDomain, DnssecProofFailed, Nsec3IterationLimit, InvalidSignature, ExpiredSignature, InvalidHttpHeader, InvalidContentType, InvalidBase64Url, DoqProtocolError, TlsHandshakeFailed, MulticastBindFailed, InvalidSocketAddr, OutOfMemory }

export enum ResponseCode {
    NoError = 0,
    FormErr = 1,
    ServFail = 2,
    NXDomain = 3,
    NotImp = 4,
    Refused = 5,
    YXDomain = 6,
    YXRRSet = 7,
    NXRRSet = 8,
    NotAuth = 9,
    NotZone = 10,
    BADVERS = 16,
    BADKEY = 17,
    BADTIME = 18,
    BADMODE = 19,
    BADNAME = 20,
    BADALG = 21,
    BADTRUNC = 22,
    BADCOOKIE = 23
}

export enum Proof {
    Secure = 0,
    Insecure = 1,
    Bogus = 2,
    Indeterminate = 3
}

export enum ProofErrorKind {
    DsResponseNsec,
    DsRecordsAbsent,
    DsHasNoDnskeyProof,
    DnskeysHasNoDnskeyProof,
    DnskeyNotFound,
    RrsigsNotPresent,
    RrsigVerifyFailed,
    NsecProofFailed,
    Nsec3ProofFailed,
    Nsec3IterationLimitExceeded,
    SignatureExpired,
    SignatureNotYetValid,
    UnsupportedAlgorithm,
    UnsupportedDigestType,
    NoTrustAnchor,
    CnameLoop,
    MaxValidationDepthExceeded
}

export class ProofError {
    proof: Proof,
    kind: ProofErrorKind,
    detail: []u8,
    fn init(alloc: std.mem.Allocator, proof: Proof, kind: ProofErrorKind, detail: &[]u8): !ProofError;
    fn dsShouldExist(alloc: std.mem.Allocator, zone: &[]u8): !ProofError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getProof(): Proof;
    fn getKind(): ProofErrorKind;
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
}

export enum DoqErrorCode {
    NoError = 0,
    InternalError = 1,
    ProtocolError = 2,
    RequestCancelled = 3,
    ExcessiveLoad = 4,
    UnspecifiedError = 5,
    ErrorReserved = 3499682398
}

export enum NetErrorKind {
    Busy,
    Canceled,
    ConnectionClosed,
    Timeout,
    Io,
    Proto,
    NoRecordsFound,
    NxDomain,
    DnssecProof,
    Http,
    H2,
    H3,
    Quic,
    Tls,
    Mdns,
    Message
}

export class NetError {
    kind: NetErrorKind,
    response_code: ResponseCode?,
    negative_ttl: u32?,
    message: []u8,
    fn init(alloc: std.mem.Allocator, kind: NetErrorKind, msg: &[]u8): !NetError;
    fn nxDomain(alloc: std.mem.Allocator, qname: &[]u8, ttl: u32?): !NetError;
    fn noRecordsFound(alloc: std.mem.Allocator, qname: &[]u8, ttl: u32?): !NetError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isNxDomain(): bool;
    fn isNoRecordsFound(): bool;
    fn isConnectionClosed(): bool;
    fn isTimeout(): bool;
    fn isTransportError(): bool;
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
}

export enum H2StreamState {
    Open,
    HalfClosedLocal,
    HalfClosedRemote,
    Closed
}

export class H2StreamSlot {
    stream_id: u32,
    state: H2StreamState,
    query_id_orig: u16,
}

export class HttpsClientStream {
    name_server: SocketAddr,
    dns_name: []u8,
    http_endpoint: []u8,
    next_stream_id: u32,
    max_concurrent_streams: u32,
    goaway_received: bool,
    last_goaway_stream_id: u32,
    streams: std.ArrayList(H2StreamSlot),
    total_requests: u64,
    fn init(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: &[]u8, endpoint: &[]u8): !HttpsClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn openStream(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): !DohRequest;
    fn completeStream(_: auto, stream_id: u32): u16?;
    fn onGoaway(_: auto, last_stream_id: u32);
    fn activeStreams(): usize;
    fn isDraining(): bool;
}

export fn encodeQuicVarint(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, value: u64): !void;
export fn decodeQuicVarint(data: &[]u8, pos: &mut usize): !u64;
export class H3ClientStream {
    name_server: SocketAddr,
    dns_name: []u8,
    http_endpoint: []u8,
    shutdown: bool,
    requests_sent: u64,
    fn init(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: &[]u8, endpoint: &[]u8): !H3ClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn buildDataFrame(alloc: std.mem.Allocator, payload: &[]u8): ![]u8;
    fn sendQuery(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): !DohRequest;
}

export class H3DnsServer {
    local_addr: SocketAddr,
    expected_host: []u8,
    expected_path: []u8,
    requests_handled: u64,
    fn init(alloc: std.mem.Allocator, local_addr: SocketAddr, host: &[]u8, path: &[]u8): !H3DnsServer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn localAddr(): SocketAddr;
    fn acceptRequest(_: auto, alloc: std.mem.Allocator, req: &DohRequest): !DnsMessage;
}

export enum HttpVersion {
    Http2,
    Http3
}

export class DohHeader {
    name: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8, val: &[]u8): !DohHeader;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DohRequest {
    version: HttpVersion,
    method: []u8,
    authority: []u8,
    path_and_query: []u8,
    headers: std.ArrayList(DohHeader),
    body: []u8,
    fn buildPost(alloc: std.mem.Allocator, version: HttpVersion, authority: &[]u8, path: &[]u8, msg: &DnsMessage): !DohRequest;
    fn buildGet(alloc: std.mem.Allocator, version: HttpVersion, authority: &[]u8, path: &[]u8, msg: &DnsMessage): !DohRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn verifyForServer(expected_host: &[]u8, expected_path: &[]u8): !void;
    fn extractDnsWire(alloc: std.mem.Allocator): ![]u8;
}

export class DohResponse {
    status_code: u16,
    content_type: []u8,
    cache_control: []u8,
    body: []u8,
    fn fromDnsMessage(alloc: std.mem.Allocator, msg: &DnsMessage, min_ttl: u32): !DohResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn decodeDnsMessage(alloc: std.mem.Allocator): !DnsMessage;
}

export class DohClientStreamBuilder {
    version: HttpVersion,
    name_server: SocketAddr,
    dns_name: []u8,
    http_endpoint: []u8,
    bind_addr: SocketAddr?,
    use_get: bool,
    fn http2(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: &[]u8): !DohClientStreamBuilder;
    fn http3(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: &[]u8): !DohClientStreamBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withBindAddr(_: auto, addr: SocketAddr): &mut DohClientStreamBuilder;
    fn withUseGet(_: auto, use_get: bool): &mut DohClientStreamBuilder;
    fn setEndpoint(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn buildRequest(alloc: std.mem.Allocator, msg: &DnsMessage): !DohRequest;
}

export fn encodeBase64UrlNoPad(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn decodeBase64UrlNoPad(alloc: std.mem.Allocator, encoded: &[]u8): ![]u8;
export class ServiceInstanceName {
    instance: []u8,
    service_type: []u8,
    domain: []u8,
    fn init(alloc: std.mem.Allocator, instance: &[]u8, service_type: &[]u8, domain: &[]u8): !ServiceInstanceName;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatFull(alloc: std.mem.Allocator): ![]u8;
}

export fn shouldSuppressKnownAnswer(candidate: &DnsRecord, known_answers: &[]DnsRecord): bool;
export fn mdnsIpv4Addr(): SocketAddr;
export fn mdnsIpv6Addr(): SocketAddr;
export enum MdnsQueryType {
    OneShot,
    OneShotJoin,
    OneShotJoinTimeToLive,
    Continuous
}

export class MdnsStream {
    multicast_addr: SocketAddr,
    query_type: MdnsQueryType,
    packet_ttl: u32,
    joined_group: bool,
    sent_packets: u64,
    received_packets: u64,
    fn newIpv4(query_type: MdnsQueryType, packet_ttl: u32?): MdnsStream;
    fn newIpv6(query_type: MdnsQueryType, packet_ttl: u32?): MdnsStream;
    fn multicastAddr(): SocketAddr;
    fn encodeMdnsQuery(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): ![]u8;
    fn isLocalDomain(name: &[]u8): bool;
}

export class NameServerStats {
    addr: SocketAddr,
    protocol: DnsProtocol,
    srtt_us: u64,
    consecutive_failures: u32,
    total_queries: u64,
    total_failures: u64,
    backoff_until_ms: u64,
    fn init(addr: SocketAddr, proto: DnsProtocol): NameServerStats;
    fn recordSuccess(_: auto, rtt_us: u64);
    fn recordFailure(_: auto, now_ms: u64);
    fn isAvailable(now_ms: u64): bool;
    fn priorityScore(now_ms: u64): u64;
}

export class NameServerPool {
    servers: std.ArrayList(NameServerStats),
    fn init(): NameServerPool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addServer(_: auto, alloc: std.mem.Allocator, addr: SocketAddr, proto: DnsProtocol): !void;
    fn selectBest(now_ms: u64): usize?;
    fn len(): usize;
}

export class QueuedDnsPacket {
    request_id: u64,
    wire_bytes: []u8,
    fn init(alloc: std.mem.Allocator, req_id: u64, wire: &[]u8): !QueuedDnsPacket;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BufDnsStreamHandle {
    queue: std.ArrayList(QueuedDnsPacket),
    capacity: usize,
    next_req_id: u64,
    closed: bool,
    dropped_count: u64,
    fn init(capacity: usize): BufDnsStreamHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn send(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): !u64;
    fn popNext(_: auto): QueuedDnsPacket?;
    fn shutdown(_: auto);
    fn pendingCount(): usize;
    fn isClosed(): bool;
}

export class RcResponseFanout {
    subscribers: usize,
    delivered: bool,
    cached_response: DnsMessage?,
    fn init(): RcResponseFanout;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn subscribe(_: auto): usize;
    fn publish(_: auto, alloc: std.mem.Allocator, resp: &DnsMessage): !void;
    fn cloneForSubscriber(alloc: std.mem.Allocator): !DnsMessage?;
}

export class WireValidationReport {
    valid: bool,
    parsed_bytes: usize,
    trailing_bytes: usize,
    question_count: u16,
    answer_count: u16,
    authority_count: u16,
    additional_count: u16,
}

export fn validateDnsWirePacket(alloc: std.mem.Allocator, wire: &[]u8): !WireValidationReport;
export class DnssecMetrics {
    secure_count: u64,
    insecure_count: u64,
    bogus_count: u64,
    indeterminate_count: u64,
    rsa_validations: u64,
    ecdsa_validations: u64,
    ed25519_validations: u64,
    nsec3_limit_rejections: u64,
    fn init(): DnssecMetrics;
    fn recordProof(_: auto, proof: Proof, alg: DnssecAlgorithm?);
    fn totalValidations(): u64;
    fn bogusRatio(): f64;
}

export class ClosestEncloserResult {
    closest_encloser: []u8,
    next_closer: []u8,
    wildcard_at_ce: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn findNsec3ClosestEncloser(alloc: std.mem.Allocator, qname: &[]u8, records: &[]Nsec3Record, limits: Nsec3IterationLimits): !ClosestEncloserResult?;
export enum PolicyVerdict {
    Allowed,
    DeprecatedWarn,
    Rejected
}

export class DnssecCryptoPolicy {
    allow_sha1_ds: bool,
    allow_rsa_sha1: bool,
    min_rsa_key_bytes: usize,
    require_ed25519_or_ecdsa: bool,
    fn strict(): DnssecCryptoPolicy;
    fn permissive(): DnssecCryptoPolicy;
    fn evaluateAlgorithm(alg: DnssecAlgorithm): PolicyVerdict;
    fn evaluateDigest(dt: DigestType): PolicyVerdict;
    fn evaluateKey(key: &DnskeyRecord): PolicyVerdict;
}

export enum TrustAnchorState {
    Start,
    AddPend,
    Valid,
    Missing,
    Revoked,
    Removed
}

export class ManagedTrustAnchor {
    key_tag: u16,
    algorithm: DnssecAlgorithm,
    state: TrustAnchorState,
    first_seen_secs: u64,
    last_seen_secs: u64,
    hold_down_until_secs: u64,
    seen_count: u32,
    fn init(key_tag: u16, alg: DnssecAlgorithm, now_secs: u64): ManagedTrustAnchor;
    fn initTrusted(key_tag: u16, alg: DnssecAlgorithm, now_secs: u64): ManagedTrustAnchor;
    fn observePresent(_: auto, now_secs: u64, is_revoked: bool);
    fn observeAbsent(_: auto, now_secs: u64);
    fn isTrusted(): bool;
}

export class Rfc5011KeyManager {
    anchors: std.ArrayList(ManagedTrustAnchor),
    fn init(): Rfc5011KeyManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addTrusted(_: auto, alloc: std.mem.Allocator, key_tag: u16, alg: DnssecAlgorithm, now_secs: u64): !void;
    fn observeKey(_: auto, alloc: std.mem.Allocator, key_tag: u16, alg: DnssecAlgorithm, now_secs: u64, revoked: bool): !void;
    fn trustedCount(): usize;
    fn pruneRemoved(_: auto): usize;
}

export class EdnsTcpKeepalive {
    timeout_100ms: u16?,
    fn clientRequest(): EdnsTcpKeepalive;
    fn serverResponseMs(timeout_ms: u64): EdnsTcpKeepalive;
    fn timeoutMs(): u64?;
    fn encodeOption(alloc: std.mem.Allocator): ![]u8;
    fn decodePayload(payload: &[]u8): !EdnsTcpKeepalive;
}

export class H2DohSettings {
    header_table_size: u32,
    enable_push: bool,
    max_concurrent_streams: u32,
    initial_window_size: u32,
    max_frame_size: u32,
    fn defaultDoh(): H2DohSettings;
    fn encodePayload(alloc: std.mem.Allocator): ![]u8;
    fn decodePayload(data: &[]u8): !H2DohSettings;
}

export class HostsEntry {
    ip: Ipv4Addr,
    hostname: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HostsTable {
    entries: std.ArrayList(HostsEntry),
    fn parse(alloc: std.mem.Allocator, content: &[]u8): !HostsTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn lookupIpv4(hostname: &[]u8): Ipv4Addr?;
    fn reverseLookup(ip: Ipv4Addr): (&[]u8)?;
    fn len(): usize;
}

export enum MdnsResponderState {
    Initial,
    Probing,
    Announcing,
    Established,
    Conflict,
    Goodbye
}

export class MdnsServiceRegistration {
    service_name: []u8,
    state: MdnsResponderState,
    probes_sent: u8,
    announces_sent: u8,
    conflict_suffix: u32,
    next_action_at_ms: u64,
    fn init(alloc: std.mem.Allocator, name: &[]u8, now_ms: u64): !MdnsServiceRegistration;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn tick(_: auto, now_ms: u64): MdnsResponderState;
    fn onConflict(_: auto, alloc: std.mem.Allocator, now_ms: u64): !void;
    fn buildGoodbyeRecord(_: auto, alloc: std.mem.Allocator, original: &DnsRecord): !DnsRecord;
}

export fn isSafeForDoq0Rtt(msg: &DnsMessage): bool;
export class DoqConnectionStats {
    streams_opened: u64,
    streams_reset: u64,
    zero_rtt_queries: u64,
    one_rtt_queries: u64,
    bytes_sent: u64,
    bytes_received: u64,
    fn init(): DoqConnectionStats;
    fn recordQuery(_: auto, used_0rtt: bool, wire_len: usize);
}

export class ProtocolCounters {
    queries_sent: u64,
    responses_ok: u64,
    timeouts: u64,
    errors: u64,
    truncations: u64,
    bytes_sent: u64,
    bytes_received: u64,
    total_rtt_us: u64,
    fn avgRttUs(): u64;
}

export class TransportMetricsRegistry {
    counters: [7]ProtocolCounters,
    fn init(): TransportMetricsRegistry;
    fn recordSuccess(_: auto, proto: DnsProtocol, rtt_us: u64, tx_bytes: usize, rx_bytes: usize);
    fn recordTimeout(_: auto, proto: DnsProtocol);
    fn recordTruncation(_: auto, proto: DnsProtocol);
    fn getCounters(proto: DnsProtocol): ProtocolCounters;
    fn totalQueries(): u64;
}

export enum TransportPreference {
    PreferEncrypted,
    PreferLowLatency,
    UdpOnly,
    TcpOnly,
    EncryptedOnly
}

export class TransportEndpoint {
    addr: SocketAddr,
    protocol: DnsProtocol,
    rtt_ms: u32,
    healthy: bool,
    fn init(addr: SocketAddr, proto: DnsProtocol): TransportEndpoint;
    fn securityRank(): u8;
}

export class TransportSelector {
    preference: TransportPreference,
    endpoints: std.ArrayList(TransportEndpoint),
    fn init(pref: TransportPreference): TransportSelector;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addEndpoint(_: auto, alloc: std.mem.Allocator, ep: TransportEndpoint): !void;
    fn selectBest(): usize?;
}

export enum PmtudState {
    Optimal,
    FlagDay1232,
    Conservative512,
    TcpOnly
}

export class UdpPmtudTracker {
    peer: SocketAddr,
    state: PmtudState,
    current_payload: u16,
    consecutive_timeouts: u32,
    truncations: u64,
    successes: u64,
    fn init(peer: SocketAddr): UdpPmtudTracker;
    fn currentPayload(): u16;
    fn recordSuccess(_: auto, response_len: usize);
    fn recordTimeout(_: auto);
    fn recordTruncation(_: auto);
    fn shouldPreferTcp(): bool;
    fn reset(_: auto);
}

export fn encodeDoqMessage(alloc: std.mem.Allocator, msg: &DnsMessage, enforce_zero_id: bool): ![]u8;
export fn decodeDoqMessage(alloc: std.mem.Allocator, frame: &[]u8): !DnsMessage;
export class QuicDnsStream {
    stream_id: u64,
    peer_addr: SocketAddr,
    reset_code: DoqErrorCode?,
    stopped_code: DoqErrorCode?,
    finished_send: bool,
    send_buf: std.ArrayList(u8),
    fn init(stream_id: u64, peer_addr: SocketAddr): QuicDnsStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn sendQuery(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): !void;
    fn reset(_: auto, code: DoqErrorCode);
    fn stop(_: auto, code: DoqErrorCode);
    fn isReset(): bool;
}

export class QuicTransportConfig {
    idle_timeout_ms: u64,
    max_concurrent_bidi_streams: u32,
    max_udp_payload_size: u16,
    alpn: &[]u8,
    fn defaultConfig(): QuicTransportConfig;
    fn withIdleTimeoutMs(_: auto, ms: u64): &mut QuicTransportConfig;
    fn withMaxStreams(_: auto, max_s: u32): &mut QuicTransportConfig;
}

export class QuicClientStreamBuilder {
    name_server: SocketAddr,
    dns_name: []u8,
    bind_addr: SocketAddr?,
    transport: QuicTransportConfig,
    fn init(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: &[]u8): !QuicClientStreamBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withBindAddr(_: auto, addr: SocketAddr): &mut QuicClientStreamBuilder;
    fn withTransport(_: auto, cfg: QuicTransportConfig): &mut QuicClientStreamBuilder;
}

export class QuicDnsServer {
    local_addr: SocketAddr,
    transport: QuicTransportConfig,
    next_stream_id: u64,
    accepted_streams: u64,
    fn init(local_addr: SocketAddr): QuicDnsServer;
    fn localAddr(): SocketAddr;
    fn openIncomingStream(_: auto, peer: SocketAddr): QuicDnsStream;
}

export class RDataA {
    addr: Ipv4Addr,
    fn decode(rdata: &[]u8): !RDataA;
    fn encode(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class RDataAAAA {
    addr: Ipv6Addr,
    fn decode(rdata: &[]u8): !RDataAAAA;
    fn encode(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class RDataName {
    target: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8): !RDataName;
    fn decode(alloc: std.mem.Allocator, wire: &[]u8, offset: usize): !RDataName;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn matches(other: &[]u8): bool;
}

export fn ipv4ToArpaName(alloc: std.mem.Allocator, ip: Ipv4Addr): ![]u8;
export fn ipv6ToArpaName(alloc: std.mem.Allocator, ip: Ipv6Addr): ![]u8;
export fn parentDnsZone(alloc: std.mem.Allocator, fqdn: &[]u8): !([]u8)?;
export fn countDnsLabels(fqdn: &[]u8): u8;
export fn isSubdomainOf(child: &[]u8, zone: &[]u8): bool;
export class RDataCAA {
    issuer_critical: bool,
    tag: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, critical: bool, tag: &[]u8, val: &[]u8): !RDataCAA;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, rdata: &[]u8): !RDataCAA;
}

export class RDataTLSA {
    cert_usage: u8,
    selector: u8,
    matching_type: u8,
    cert_data: []u8,
    fn init(alloc: std.mem.Allocator, usage: u8, selector: u8, matching: u8, data: &[]u8): !RDataTLSA;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, rdata: &[]u8): !RDataTLSA;
    fn matchesDigest(expected_digest: &[]u8): bool;
}

export enum EdnsOptionCode {
    Nsid = 3,
    Dau = 5,
    Dhu = 6,
    N3u = 7,
    ClientSubnet = 8,
    Expire = 9,
    Cookie = 10,
    TcpKeepalive = 11,
    Padding = 12,
    Chain = 13,
    ExtendedDnsError = 15,
    Unknown = 65535
}

export enum ExtendedDnsErrorCode {
    Other = 0,
    UnsupportedDnskeyAlgorithm = 1,
    UnsupportedDsDigestType = 2,
    StaleAnswer = 3,
    ForgedAnswer = 4,
    DnssecIndeterminate = 5,
    DnssecBogus = 6,
    SignatureExpired = 7,
    SignatureNotYetValid = 8,
    DnskeyMissing = 9,
    RrsigsMissing = 10,
    NoZoneKeyBitSet = 11,
    NsecMissing = 12,
    CachedError = 13,
    NotReady = 14,
    Blocked = 15,
    Censored = 16,
    Filtered = 17,
    Prohibited = 18,
    StaleNxDomainAnswer = 19,
    NotAuthoritative = 20,
    NotSupported = 21,
    NoReachableAuthority = 22,
    NetworkError = 23,
    InvalidData = 24
}

export class ClientSubnetOption {
    family: u16,
    source_prefix_len: u8,
    scope_prefix_len: u8,
    addr_bytes: []u8,
    fn ipv4(alloc: std.mem.Allocator, prefix_len: u8, octets: &[]u8): !ClientSubnetOption;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encodeOption(alloc: std.mem.Allocator): ![]u8;
}

export class ExtendedDnsErrorOption {
    code: ExtendedDnsErrorCode,
    extra_text: []u8,
    fn init(alloc: std.mem.Allocator, code: ExtendedDnsErrorCode, text: &[]u8): !ExtendedDnsErrorOption;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encodeOption(alloc: std.mem.Allocator): ![]u8;
    fn decodePayload(alloc: std.mem.Allocator, payload: &[]u8): !ExtendedDnsErrorOption;
}

export class DnsCookieOption {
    client_cookie: [8]u8,
    server_cookie: []u8,
    fn init(alloc: std.mem.Allocator, client: [8]u8, server: &[]u8): !DnsCookieOption;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encodeOption(alloc: std.mem.Allocator): ![]u8;
}

export fn computePaddingBytes(current_msg_len: usize, block_size: usize): usize;
export class RDataMX {
    preference: u16,
    exchange: []u8,
    fn init(alloc: std.mem.Allocator, pref: u16, exchange: &[]u8): !RDataMX;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, rdata: &[]u8): !RDataMX;
}

export class RDataSRV {
    priority: u16,
    weight: u16,
    port: u16,
    target: []u8,
    fn init(alloc: std.mem.Allocator, priority: u16, weight: u16, port: u16, target: &[]u8): !RDataSRV;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, rdata: &[]u8): !RDataSRV;
    fn isServiceUnavailable(): bool;
}

export fn selectBestSrv(records: &[]RDataSRV): usize?;
export fn sortMxByPreference(records: []RDataMX);
export class RDataSOA {
    mname: []u8,
    rname: []u8,
    serial: u32,
    refresh: i32,
    retry: i32,
    expire: i32,
    minimum: u32,
    fn init(alloc: std.mem.Allocator, mname: &[]u8, rname: &[]u8, serial: u32, refresh: i32, retry: i32, expire: i32, minimum: u32): !RDataSOA;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn negativeCacheTtl(soa_record_ttl: u32): u32;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, rdata: &[]u8): !RDataSOA;
}

export class RDataTXT {
    strings: std.ArrayList([]u8),
    fn init(): RDataTXT;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addString(_: auto, alloc: std.mem.Allocator, text: &[]u8): !void;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, rdata: &[]u8): !RDataTXT;
    fn joinText(alloc: std.mem.Allocator): ![]u8;
}

export enum SvcParamKey {
    Mandatory = 0,
    Alpn = 1,
    NoDefaultAlpn = 2,
    Port = 3,
    Ipv4Hint = 4,
    Ech = 5,
    Ipv6Hint = 6,
    DohPath = 7,
    Unknown = 65535
}

export class SvcParam {
    key_raw: u16,
    key: SvcParamKey,
    value: []u8,
    fn init(alloc: std.mem.Allocator, key: SvcParamKey, val: &[]u8): !SvcParam;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RDataSVCB {
    priority: u16,
    target_name: []u8,
    params: std.ArrayList(SvcParam),
    fn init(alloc: std.mem.Allocator, priority: u16, target: &[]u8): !RDataSVCB;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isAliasMode(): bool;
    fn isServiceMode(): bool;
    fn addParam(_: auto, alloc: std.mem.Allocator, key: SvcParamKey, val: &[]u8): !void;
    fn addPortParam(_: auto, alloc: std.mem.Allocator, port: u16): !void;
    fn getPort(): u16?;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, rdata: &[]u8): !RDataSVCB;
}

export class TsigSigner {
    key_name: []u8,
    algorithm_name: []u8,
    secret_key: []u8,
    fudge_secs: u16,
    fn initHmacSha256(alloc: std.mem.Allocator, key_name: &[]u8, secret: &[]u8): !TsigSigner;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn computeMac(alloc: std.mem.Allocator, message_wire: &[]u8, time_signed_secs: u64): ![32]u8;
    fn verifyMac(alloc: std.mem.Allocator, message_wire: &[]u8, time_signed_secs: u64, now_secs: u64, mac: &[]u8): !bool;
}

export class ResolvConf {
    nameservers: std.ArrayList(SocketAddr),
    search_domains: std.ArrayList([]u8),
    ndots: u8,
    timeout_secs: u32,
    attempts: u32,
    use_edns0: bool,
    use_tcp: bool,
    fn parse(alloc: std.mem.Allocator, content: &[]u8): !ResolvConf;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn nameserverCount(): usize;
    fn searchDomainCount(): usize;
}

export class DnsCacheEntry {
    qname: []u8,
    qtype: RecordType,
    response: DnsMessage,
    inserted_at_secs: u32,
    ttl_secs: u32,
    is_negative: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn remainingTtl(now_secs: u32): u32;
    fn isExpired(now_secs: u32): bool;
    fn isWithinStaleWindow(now_secs: u32, max_stale_secs: u32): bool;
}

export class DnsResolverCache {
    entries: std.ArrayList(DnsCacheEntry),
    max_entries: usize,
    min_positive_ttl: u32,
    max_positive_ttl: u32,
    max_negative_ttl: u32,
    serve_stale_secs: u32,
    hits: u64,
    stale_hits: u64,
    misses: u64,
    fn init(max_entries: usize): DnsResolverCache;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withServeStaleSecs(_: auto, secs: u32): &mut DnsResolverCache;
    fn insert(_: auto, alloc: std.mem.Allocator, qname: &[]u8, qtype: RecordType, resp: &DnsMessage, raw_ttl: u32, now_secs: u32): !void;
    fn lookup(_: auto, alloc: std.mem.Allocator, qname: &[]u8, qtype: RecordType, now_secs: u32): !DnsMessage?;
    fn evictExpired(_: auto, alloc: std.mem.Allocator, now_secs: u32): usize;
    fn len(): usize;
}

export class Ipv4Addr {
    octets: [4]u8,
    fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr;
    fn localhost(): Ipv4Addr;
    fn unspecified(): Ipv4Addr;
    fn parse(s: &[]u8): !Ipv4Addr;
    fn eql(other: Ipv4Addr): bool;
    fn isMulticast(): bool;
    fn isLoopback(): bool;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class Ipv6Addr {
    bytes: [16]u8,
    fn localhost(): Ipv6Addr;
    fn unspecified(): Ipv6Addr;
    fn mdnsMulticast(): Ipv6Addr;
    fn eql(other: Ipv6Addr): bool;
    fn isMulticast(): bool;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export enum IpAddrFamily {
    V4,
    V6
}

export class SocketAddr {
    family: IpAddrFamily,
    v4: Ipv4Addr,
    v6: Ipv6Addr,
    port: u16,
    fn initV4(ip: Ipv4Addr, port: u16): SocketAddr;
    fn initV6(ip: Ipv6Addr, port: u16): SocketAddr;
    fn parseV4(raw: &[]u8): !SocketAddr;
    fn isIpv4(): bool;
    fn isIpv6(): bool;
    fn eql(other: SocketAddr): bool;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export enum DnsProtocol {
    Udp,
    Tcp,
    Tls,
    Https,
    Quic,
    H3,
    Mdns
}

export class RuntimeContext {
    now_ms: u64,
    rng_state: u64,
    spawned_tasks: u64,
    default_timeout_ms: u64,
    fn init(seed: u64, initial_ms: u64): RuntimeContext;
    fn advanceMs(_: auto, delta_ms: u64);
    fn currentTimeSecs(): u32;
    fn nextU64(_: auto): u64;
    fn nextQueryId(_: auto): u16;
    fn nextEphemeralPort(_: auto): u16;
    fn recordSpawn(_: auto);
}

export fn encodeTcpDnsFrame(alloc: std.mem.Allocator, dns_wire: &[]u8): ![]u8;
export class TcpFrameDecoder {
    buf: std.ArrayList(u8),
    frames_decoded: u64,
    fn init(): TcpFrameDecoder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn feedBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): !void;
    fn nextFrame(_: auto, alloc: std.mem.Allocator): !([]u8)?;
    fn bufferedBytes(): usize;
}

export class TcpDnsStream {
    peer_addr: SocketAddr,
    buffer_size: usize,
    decoder: TcpFrameDecoder,
    outbound_wire: std.ArrayList(u8),
    closed: bool,
    keepalive_ms: u64,
    fn init(peer_addr: SocketAddr): TcpDnsStream;
    fn withBufferSize(peer_addr: SocketAddr, buffer_size: usize): TcpDnsStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn peerAddr(): SocketAddr;
    fn sendMessage(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): !void;
    fn receiveBytes(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn nextMessage(_: auto, alloc: std.mem.Allocator): !DnsMessage?;
    fn close(_: auto);
    fn isClosed(): bool;
}

export class TcpClientStream {
    stream: TcpDnsStream,
    connect_timeout_ms: u64,
    fn init(peer_addr: SocketAddr, timeout_ms: u64): TcpClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn peerAddr(): SocketAddr;
}

export class PooledTcpConn {
    stream: TcpDnsStream,
    last_used_ms: u64,
    keepalive_timeout_ms: u64,
    requests_served: u64,
    fn init(peer: SocketAddr, now_ms: u64): PooledTcpConn;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isIdleExpired(now_ms: u64): bool;
}

export class TcpConnectionPool {
    conns: std.ArrayList(PooledTcpConn),
    max_conns: usize,
    fn init(max_conns: usize): TcpConnectionPool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn acquireOrCreate(_: auto, alloc: std.mem.Allocator, peer: SocketAddr, now_ms: u64): !&mut PooledTcpConn;
    fn evictIdle(_: auto, alloc: std.mem.Allocator, now_ms: u64): usize;
    fn len(): usize;
}

export class TlsClientConfig {
    sni_hostname: []u8,
    alpn_protocols: std.ArrayList([]u8),
    verify_server_cert: bool,
    enable_early_data: bool,
    spki_pins_sha256: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, sni_hostname: &[]u8): !TlsClientConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withEarlyData(_: auto, enabled: bool): &mut TlsClientConfig;
    fn withVerifyServerCert(_: auto, verify: bool): &mut TlsClientConfig;
    fn addSpkiPin(_: auto, alloc: std.mem.Allocator, sha256_b64: &[]u8): !void;
    fn matchesSpkiPin(cert_pin_b64: &[]u8): bool;
    fn supportsAlpn(proto: &[]u8): bool;
}

export class TlsClientStream {
    tcp: TcpDnsStream,
    tls_config: TlsClientConfig,
    handshake_completed: bool,
    negotiated_alpn: &[]u8,
    fn init(alloc: std.mem.Allocator, peer_addr: SocketAddr, sni_hostname: &[]u8): !TlsClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn completeHandshake(_: auto, negotiated_alpn: &[]u8, server_spki_pin: (&[]u8)?): !void;
    fn isReady(): bool;
}

export enum AxfrStreamDecoderState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class AxfrStreamDecoderConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class AxfrStreamDecoderStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class AxfrStreamDecoder {
    config: AxfrStreamDecoderConfig,
    state: AxfrStreamDecoderState,
    stats: AxfrStreamDecoderStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): AxfrStreamDecoderConfig;
    fn init(cfg: AxfrStreamDecoderConfig): AxfrStreamDecoder;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: AxfrStreamDecoderState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum H2DnsHeaderCodecState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class H2DnsHeaderCodecConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class H2DnsHeaderCodecStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class H2DnsHeaderCodec {
    config: H2DnsHeaderCodecConfig,
    state: H2DnsHeaderCodecState,
    stats: H2DnsHeaderCodecStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): H2DnsHeaderCodecConfig;
    fn init(cfg: H2DnsHeaderCodecConfig): H2DnsHeaderCodec;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: H2DnsHeaderCodecState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum H2DnsStreamMuxState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class H2DnsStreamMuxConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class H2DnsStreamMuxStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class H2DnsStreamMux {
    config: H2DnsStreamMuxConfig,
    state: H2DnsStreamMuxState,
    stats: H2DnsStreamMuxStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): H2DnsStreamMuxConfig;
    fn init(cfg: H2DnsStreamMuxConfig): H2DnsStreamMux;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: H2DnsStreamMuxState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum H3DnsFrameCodecState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class H3DnsFrameCodecConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class H3DnsFrameCodecStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class H3DnsFrameCodec {
    config: H3DnsFrameCodecConfig,
    state: H3DnsFrameCodecState,
    stats: H3DnsFrameCodecStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): H3DnsFrameCodecConfig;
    fn init(cfg: H3DnsFrameCodecConfig): H3DnsFrameCodec;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: H3DnsFrameCodecState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum H3QpackStaticTableState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class H3QpackStaticTableConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class H3QpackStaticTableStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class H3QpackStaticTable {
    config: H3QpackStaticTableConfig,
    state: H3QpackStaticTableState,
    stats: H3QpackStaticTableStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): H3QpackStaticTableConfig;
    fn init(cfg: H3QpackStaticTableConfig): H3QpackStaticTable;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: H3QpackStaticTableState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum HappyEyeballsV2State {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class HappyEyeballsV2Config {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class HappyEyeballsV2Stats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class HappyEyeballsV2 {
    config: HappyEyeballsV2Config,
    state: HappyEyeballsV2State,
    stats: HappyEyeballsV2Stats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): HappyEyeballsV2Config;
    fn init(cfg: HappyEyeballsV2Config): HappyEyeballsV2;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: HappyEyeballsV2State, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum IxfrDiffApplierState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class IxfrDiffApplierConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class IxfrDiffApplierStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class IxfrDiffApplier {
    config: IxfrDiffApplierConfig,
    state: IxfrDiffApplierState,
    stats: IxfrDiffApplierStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): IxfrDiffApplierConfig;
    fn init(cfg: IxfrDiffApplierConfig): IxfrDiffApplier;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: IxfrDiffApplierState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum MdnsCacheFlushTrackerState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class MdnsCacheFlushTrackerConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class MdnsCacheFlushTrackerStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class MdnsCacheFlushTracker {
    config: MdnsCacheFlushTrackerConfig,
    state: MdnsCacheFlushTrackerState,
    stats: MdnsCacheFlushTrackerStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): MdnsCacheFlushTrackerConfig;
    fn init(cfg: MdnsCacheFlushTrackerConfig): MdnsCacheFlushTracker;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: MdnsCacheFlushTrackerState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum MdnsResponderEngineState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class MdnsResponderEngineConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class MdnsResponderEngineStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class MdnsResponderEngine {
    config: MdnsResponderEngineConfig,
    state: MdnsResponderEngineState,
    stats: MdnsResponderEngineStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): MdnsResponderEngineConfig;
    fn init(cfg: MdnsResponderEngineConfig): MdnsResponderEngine;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: MdnsResponderEngineState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum QuicCongestionCtrlState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class QuicCongestionCtrlConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class QuicCongestionCtrlStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class QuicCongestionCtrl {
    config: QuicCongestionCtrlConfig,
    state: QuicCongestionCtrlState,
    stats: QuicCongestionCtrlStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): QuicCongestionCtrlConfig;
    fn init(cfg: QuicCongestionCtrlConfig): QuicCongestionCtrl;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: QuicCongestionCtrlState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum QuicTransportParamsState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class QuicTransportParamsConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class QuicTransportParamsStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class QuicTransportParams {
    config: QuicTransportParamsConfig,
    state: QuicTransportParamsState,
    stats: QuicTransportParamsStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): QuicTransportParamsConfig;
    fn init(cfg: QuicTransportParamsConfig): QuicTransportParams;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: QuicTransportParamsState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum Socks5DnsProxyState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class Socks5DnsProxyConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class Socks5DnsProxyStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class Socks5DnsProxy {
    config: Socks5DnsProxyConfig,
    state: Socks5DnsProxyState,
    stats: Socks5DnsProxyStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): Socks5DnsProxyConfig;
    fn init(cfg: Socks5DnsProxyConfig): Socks5DnsProxy;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: Socks5DnsProxyState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum TcpKeepaliveFsmState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class TcpKeepaliveFsmConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class TcpKeepaliveFsmStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class TcpKeepaliveFsm {
    config: TcpKeepaliveFsmConfig,
    state: TcpKeepaliveFsmState,
    stats: TcpKeepaliveFsmStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): TcpKeepaliveFsmConfig;
    fn init(cfg: TcpKeepaliveFsmConfig): TcpKeepaliveFsm;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: TcpKeepaliveFsmState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum TcpDnsMultiplexerState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class TcpDnsMultiplexerConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class TcpDnsMultiplexerStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class TcpDnsMultiplexer {
    config: TcpDnsMultiplexerConfig,
    state: TcpDnsMultiplexerState,
    stats: TcpDnsMultiplexerStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): TcpDnsMultiplexerConfig;
    fn init(cfg: TcpDnsMultiplexerConfig): TcpDnsMultiplexer;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: TcpDnsMultiplexerState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum TlsAlpnNegotiatorState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class TlsAlpnNegotiatorConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class TlsAlpnNegotiatorStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class TlsAlpnNegotiator {
    config: TlsAlpnNegotiatorConfig,
    state: TlsAlpnNegotiatorState,
    stats: TlsAlpnNegotiatorStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): TlsAlpnNegotiatorConfig;
    fn init(cfg: TlsAlpnNegotiatorConfig): TlsAlpnNegotiator;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: TlsAlpnNegotiatorState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum TlsSessionTicketCacheState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class TlsSessionTicketCacheConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class TlsSessionTicketCacheStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class TlsSessionTicketCache {
    config: TlsSessionTicketCacheConfig,
    state: TlsSessionTicketCacheState,
    stats: TlsSessionTicketCacheStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): TlsSessionTicketCacheConfig;
    fn init(cfg: TlsSessionTicketCacheConfig): TlsSessionTicketCache;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: TlsSessionTicketCacheState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum UdpRetransmitSchedulerState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class UdpRetransmitSchedulerConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class UdpRetransmitSchedulerStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class UdpRetransmitScheduler {
    config: UdpRetransmitSchedulerConfig,
    state: UdpRetransmitSchedulerState,
    stats: UdpRetransmitSchedulerStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): UdpRetransmitSchedulerConfig;
    fn init(cfg: UdpRetransmitSchedulerConfig): UdpRetransmitScheduler;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: UdpRetransmitSchedulerState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export enum UdpSocketPoolState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted
}

export class UdpSocketPoolConfig {
    protocol: string,
    default_port: u16,
    min_mtu: u16,
    max_payload: u32,
    connect_timeout_ms: u64,
    idle_timeout_ms: u64,
    max_inflight: u32,
    enable_zero_rtt: bool,
}

export class UdpSocketPoolStats {
    packets_sent: u64,
    packets_recv: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    retries: u64,
    timeouts: u64,
    srtt_us: u64,
    rttvar_us: u64,
}

export class UdpSocketPool {
    config: UdpSocketPoolConfig,
    state: UdpSocketPoolState,
    stats: UdpSocketPoolStats,
    active_inflight: u32,
    next_seq: u32,
    last_activity_ms: u64,
    cwnd_bytes: u32,
    ssthresh_bytes: u32,
    peer_host_buf: [128]u8,
    peer_host_len: usize,
    fn defaultConfig(): UdpSocketPoolConfig;
    fn init(cfg: UdpSocketPoolConfig): UdpSocketPool;
    fn setPeerHost(_: auto, host: string);
    fn peerHost(_: auto): &[]u8;
    fn transition(_: auto, next: UdpSocketPoolState, now_ms: u64): bool;
    fn canSend(): bool;
    fn recordSend(_: auto, payload_len: usize, now_ms: u64): u32?;
    fn recordRecv(_: auto, payload_len: usize, rtt_us: u64, now_ms: u64);
    fn recordTimeout(_: auto, now_ms: u64);
    fn rtoMs(): u64;
    fn isIdleExpired(now_ms: u64): bool;
    fn summary(alloc: std.mem.Allocator): !string;
}

export fn randomizeQueryCase(alloc: std.mem.Allocator, name: &[]u8, rt: &mut RuntimeContext): ![]u8;
export fn validateUdpResponse(expected_peer: SocketAddr, actual_peer: SocketAddr, sent_query: &DnsMessage, recv_resp: &DnsMessage, strict_case: bool): !void;
export class UdpDatagram {
    peer: SocketAddr,
    bytes: []u8,
    fn init(alloc: std.mem.Allocator, peer: SocketAddr, data: &[]u8): !UdpDatagram;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class UdpStream {
    local_addr: SocketAddr,
    remote_addr: SocketAddr,
    outbound: std.ArrayList(UdpDatagram),
    inbound: std.ArrayList(UdpDatagram),
    max_buffer_size: usize,
    dropped_inbound: u64,
    fn init(local_addr: SocketAddr, remote_addr: SocketAddr): UdpStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn sendMessage(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): !void;
    fn pushInbound(_: auto, alloc: std.mem.Allocator, from_peer: SocketAddr, wire: &[]u8): !bool;
    fn popInbound(_: auto): UdpDatagram?;
    fn outboundCount(): usize;
    fn inboundCount(): usize;
}

export class UdpClientStreamBuilder {
    name_server: SocketAddr,
    bind_addr: SocketAddr?,
    timeout_ms: u64,
    avoid_local_udp_ports: std.ArrayList(u16),
    os_port_selection: bool,
    max_udp_payload: u16,
    fn init(name_server: SocketAddr): UdpClientStreamBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withBindAddr(_: auto, addr: SocketAddr): &mut UdpClientStreamBuilder;
    fn withTimeoutMs(_: auto, ms: u64): &mut UdpClientStreamBuilder;
    fn withOsPortSelection(_: auto, enabled: bool): &mut UdpClientStreamBuilder;
    fn withMaxPayload(_: auto, sz: u16): &mut UdpClientStreamBuilder;
    fn avoidPort(_: auto, alloc: std.mem.Allocator, port: u16): !void;
    fn isPortAvoided(port: u16): bool;
    fn selectSourcePort(rt: &mut RuntimeContext): u16;
    fn build(rt: &mut RuntimeContext): UdpClientStream;
}

export class UdpClientStream {
    name_server: SocketAddr,
    local_addr: SocketAddr,
    timeout_ms: u64,
    max_udp_payload: u16,
    queries_sent: u64,
    truncated_responses: u64,
    fn prepareQuery(_: auto, alloc: std.mem.Allocator, msg: &mut DnsMessage, opts: DnsRequestOptions, rt: &mut RuntimeContext): ![]u8;
    fn shouldFallbackToTcp(_: auto, resp: &DnsMessage): bool;
}

export enum MessageType {
    Query = 0,
    Response = 1
}

export enum OpCode {
    Query = 0,
    IQuery = 1,
    Status = 2,
    Notify = 4,
    Update = 5
}

export enum RecordType {
    A = 1,
    NS = 2,
    CNAME = 5,
    SOA = 6,
    PTR = 12,
    MX = 15,
    TXT = 16,
    AAAA = 28,
    SRV = 33,
    OPT = 41,
    DS = 43,
    RRSIG = 46,
    NSEC = 47,
    DNSKEY = 48,
    NSEC3 = 50,
    NSEC3PARAM = 51,
    TLSA = 52,
    SVCB = 64,
    HTTPS = 65,
    CAA = 257,
    ANY = 255
}

export enum DnsClass {
    IN = 1,
    CH = 3,
    HS = 4,
    NONE = 254,
    ANY = 255
}

export class DnsHeader {
    id: u16,
    message_type: MessageType,
    op_code: OpCode,
    authoritative: bool,
    truncated: bool,
    recursion_desired: bool,
    recursion_available: bool,
    authentic_data: bool,
    checking_disabled: bool,
    response_code: ResponseCode,
    query_count: u16,
    answer_count: u16,
    name_server_count: u16,
    additional_count: u16,
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !DnsHeader;
}

export class DnsQuery {
    name: []u8,
    query_type: RecordType,
    query_class: DnsClass,
    mdns_unicast_response: bool,
    fn init(alloc: std.mem.Allocator, name: &[]u8, qtype: RecordType): !DnsQuery;
    fn clone(alloc: std.mem.Allocator): !DnsQuery;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
}

export class DnsRecord {
    name: []u8,
    rr_type: RecordType,
    dns_class: DnsClass,
    ttl: u32,
    rdata: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8, rr_type: RecordType, ttl: u32, rdata: &[]u8): !DnsRecord;
    fn fromIpv4(alloc: std.mem.Allocator, name: &[]u8, ttl: u32, ip: Ipv4Addr): !DnsRecord;
    fn fromIpv6(alloc: std.mem.Allocator, name: &[]u8, ttl: u32, ip: Ipv6Addr): !DnsRecord;
    fn clone(alloc: std.mem.Allocator): !DnsRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asIpv4(): Ipv4Addr?;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
}

export class EdnsConfig {
    max_payload: u16,
    version: u8,
    dnssec_ok: bool,
    extended_rcode: u8,
    fn init(max_payload: u16, dnssec_ok: bool): EdnsConfig;
    fn encodeOptRecord(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
}

export class DnsMessage {
    header: DnsHeader,
    queries: std.ArrayList(DnsQuery),
    answers: std.ArrayList(DnsRecord),
    name_servers: std.ArrayList(DnsRecord),
    additionals: std.ArrayList(DnsRecord),
    edns: EdnsConfig?,
    fn query(alloc: std.mem.Allocator, id: u16, name: &[]u8, qtype: RecordType): !DnsMessage;
    fn responseFromQuery(alloc: std.mem.Allocator, req: &DnsMessage, rcode: ResponseCode): !DnsMessage;
    fn clone(alloc: std.mem.Allocator): !DnsMessage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addAnswer(_: auto, alloc: std.mem.Allocator, rec: DnsRecord): !void;
    fn addAuthority(_: auto, alloc: std.mem.Allocator, rec: DnsRecord): !void;
    fn setEdns(_: auto, cfg: EdnsConfig);
    fn toBytes(alloc: std.mem.Allocator): ![]u8;
    fn fromBytes(alloc: std.mem.Allocator, wire: &[]u8): !DnsMessage;
}

export fn normalizeDnsName(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn encodeDnsName(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, name: &[]u8): !void;
export fn decodeDnsName(alloc: std.mem.Allocator, wire: &[]u8, pos: &mut usize): ![]u8;
export fn writeU16Be(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, v: u16): !void;
export fn writeU32Be(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn readU16Be(data: &[]u8, offset: usize): u16;
export fn readU32Be(data: &[]u8, offset: usize): u32;
export class DnsRequestOptions {
    use_edns: bool,
    edns_set_dnssec_ok: bool,
    recursion_desired: bool,
    case_randomization: bool,
    max_udp_payload: u16,
    fn defaultOpts(): DnsRequestOptions;
    fn withDnssecOk(_: auto, ok: bool): &mut DnsRequestOptions;
    fn withCaseRandomization(_: auto, enabled: bool): &mut DnsRequestOptions;
    fn withRecursionDesired(_: auto, rd: bool): &mut DnsRequestOptions;
}

export class DnsRequest {
    message: DnsMessage,
    options: DnsRequestOptions,
    original_query: DnsQuery?,
    fn init(alloc: std.mem.Allocator, msg: DnsMessage, opts: DnsRequestOptions): !DnsRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn id(): u16;
    fn setId(_: auto, new_id: u16);
}

export class DnsResponse {
    message: DnsMessage,
    wire_size: usize,
    from_addr: SocketAddr?,
    fn fromMessage(msg: DnsMessage, wire_size: usize, from_addr: SocketAddr?): DnsResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn responseCode(): ResponseCode;
    fn isTruncated(): bool;
    fn answerCount(): usize;
}

export class ActiveRequestSlot {
    query_id: u16,
    started_at_ms: u64,
    timeout_ms: u64,
    completed: bool,
    response: DnsResponse?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isTimedOut(now_ms: u64): bool;
}

export class DnsMultiplexer {
    active: std.ArrayList(ActiveRequestSlot),
    max_active_requests: usize,
    timeout_ms: u64,
    total_sent: u64,
    total_received: u64,
    total_timed_out: u64,
    fn init(max_active: usize, timeout_ms: u64): DnsMultiplexer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn activeCount(): usize;
    fn isIdInUse(id: u16): bool;
    fn registerRequest(_: auto, alloc: std.mem.Allocator, rt: &mut RuntimeContext): !u16;
    fn completeResponse(_: auto, resp: DnsResponse): bool;
    fn takeResponse(_: auto, query_id: u16): DnsResponse?;
    fn expireTimedOut(_: auto, alloc: std.mem.Allocator, now_ms: u64): usize;
}

export class RetryDnsPolicy {
    attempts: usize,
    retry_on_servfail: bool,
    retry_on_timeout: bool,
    fn init(attempts: usize): RetryDnsPolicy;
    fn shouldRetryResponse(rcode: ResponseCode, attempt_index: usize): bool;
    fn shouldRetryTimeout(attempt_index: usize): bool;
}

export enum ZoneTransferState {
    AwaitingOpeningSoa,
    ReceivingRecords,
    Completed,
    Failed
}

export class AxfrTransferSession {
    zone_name: []u8,
    state: ZoneTransferState,
    opening_serial: u32?,
    records: std.ArrayList(DnsRecord),
    fn init(alloc: std.mem.Allocator, zone_name: &[]u8): !AxfrTransferSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn ingestRecord(_: auto, alloc: std.mem.Allocator, rec: DnsRecord): !void;
    fn isComplete(): bool;
    fn recordCount(): usize;
}

