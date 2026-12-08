// goblin/src/pe/manifest_authenticode_ext.cp — ASN.1 DER TLV Scanner, PE Manifest Extractor & Overlay Detection

import { GoblinError } from "../error.cp";
import { greadU8, checkedAdd, bytesEqual } from "../container.cp";
import { SectionTable } from "./section_table.cp";
import { ResourceData, RT_MANIFEST } from "./resource.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

// Common ASN.1 DER Tags for Authenticode PKCS#7 inspection
pub const ASN1_TAG_BOOLEAN: u8 = 0x01;
pub const ASN1_TAG_INTEGER: u8 = 0x02;
pub const ASN1_TAG_BIT_STRING: u8 = 0x03;
pub const ASN1_TAG_OCTET_STRING: u8 = 0x04;
pub const ASN1_TAG_NULL: u8 = 0x05;
pub const ASN1_TAG_OID: u8 = 0x06;
pub const ASN1_TAG_UTF8_STRING: u8 = 0x0c;
pub const ASN1_TAG_PRINTABLE_STRING: u8 = 0x13;
pub const ASN1_TAG_IA5_STRING: u8 = 0x16;
pub const ASN1_TAG_UTC_TIME: u8 = 0x17;
pub const ASN1_TAG_SEQUENCE: u8 = 0x30;
pub const ASN1_TAG_SET: u8 = 0x31;

/// OID 1.3.6.1.4.1.311.2.1.4 (`SPC_INDIRECT_DATA_OBJID`) DER value bytes
pub const OID_SPC_INDIRECT_DATA: [10]u8 = [0x2b, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x04];
/// OID 1.2.840.113549.1.7.2 (`PKCS7_SIGNED_DATA`) DER value bytes
pub const OID_PKCS7_SIGNED_DATA: [9]u8 = [0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x07, 0x02];

pub struct Asn1Tlv {
    pub tag: u8;
    pub value: []const u8;
    pub total_len: usize;

    pub static fn parse(bytes: []const u8, offset: *usize): !Asn1Tlv {
        const start = offset.*;
        const tag = try greadU8(bytes, offset);
        const len_byte = try greadU8(bytes, offset);
        let length: usize = 0;
        if ((len_byte & 0x80) == 0) {
            length = @as(usize, len_byte);
        } else {
            const num_octets: usize = @as(usize, len_byte & 0x7f);
            if (num_octets == 0 or num_octets > 4) return GoblinError.Malformed;
            let i: usize = 0;
            while (i < num_octets) {
                const b = try greadU8(bytes, offset);
                length = (length << 8) | @as(usize, b);
                i += 1;
            }
        }
        const val_start = offset.*;
        const val_end = try checkedAdd(val_start, length);
        if (val_end > bytes.len) return GoblinError.BufferTooShort;
        offset.* = val_end;
        return Asn1Tlv{
            tag: tag,
            value: bytes[val_start..val_end],
            total_len: val_end - start,
        };
    }

    pub fn isConstructed(): bool {
        return (_.tag & 0x20) != 0;
    }

    pub fn isOid(oid_bytes: []const u8): bool {
        return _.tag == ASN1_TAG_OID and bytesEqual(_.value, oid_bytes);
    }
}

/// Checks if a PKCS#7 DER blob starts with a valid SEQUENCE containing `OID_PKCS7_SIGNED_DATA`.
pub fn isPkcs7SignedDataBlob(der: []const u8): bool {
    let off: usize = 0;
    const outer = Asn1Tlv.parse(der, *off) catch return false;
    if (outer.tag != ASN1_TAG_SEQUENCE) return false;
    let inner_off: usize = 0;
    const oid = Asn1Tlv.parse(outer.value, *inner_off) catch return false;
    return oid.isOid(OID_PKCS7_SIGNED_DATA[0..9]);
}

/// Extracts the first `RT_MANIFEST` XML payload from parsed PE `ResourceData`.
pub fn findManifestXml(
    bytes: []const u8,
    resources: ResourceData,
    sections: []const SectionTable,
    file_alignment: u32,
    opts: PeOptions,
): ([]const u8)? {
    let i: usize = 0;
    while (i < resources.leaves.items.len) {
        const leaf = resources.leaves.items[i];
        if (leaf.type_id == RT_MANIFEST) {
            const rva: usize = @as(usize, leaf.data_entry.data_rva);
            const sz: usize = @as(usize, leaf.data_entry.size);
            if (off := findOffset(rva, sections, file_alignment, opts)) {
                if (off + sz <= bytes.len) {
                    return bytes[off .. off + sz];
                }
            }
        }
        i += 1;
    }
    return null;
}

/// Computes the byte offset where PE overlay data begins (max end of all raw sections).
pub fn peOverlayOffset(sections: []const SectionTable, size_of_headers: usize): usize {
    let max_end: usize = size_of_headers;
    let i: usize = 0;
    while (i < sections.len) {
        const sec = sections[i];
        if (sec.size_of_raw_data > 0) {
            const end = @as(usize, sec.pointer_to_raw_data) +| @as(usize, sec.size_of_raw_data);
            if (end > max_end) {
                max_end = end;
            }
        }
        i += 1;
    }
    return max_end;
}

/// Returns the trailing PE overlay slice if any data exists past the last section.
pub fn peOverlaySlice(bytes: []const u8, sections: []const SectionTable, size_of_headers: usize): ([]const u8)? {
    const start = peOverlayOffset(sections, size_of_headers);
    if (start >= bytes.len) return null;
    return bytes[start..];
}
