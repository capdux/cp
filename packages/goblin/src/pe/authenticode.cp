// goblin/src/pe/authenticode.cp — PE Authenticode Digest Byte Range Calculation

import { GoblinError } from "../error.cp";
import { checkedAdd } from "../container.cp";
import { PeHeader, SIZEOF_PE_MAGIC, SIZEOF_COFF_HEADER } from "./header.cp";
import { SIZEOF_STANDARD_FIELDS_32, SIZEOF_STANDARD_FIELDS_64 } from "./optional_header.cp";
import { DIR_CERTIFICATE_TABLE, SIZEOF_DATA_DIRECTORY } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";

pub struct ByteSpan {
    pub start: usize;
    pub end: usize;

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn slice(bytes: []const u8): ![]const u8 {
        if (_.end > bytes.len or _.start > _.end) return GoblinError.BadOffset;
        return bytes[_.start.._.end];
    }
}

/// Computes the ordered list of byte spans that must be hashed to produce a PE Authenticode digest,
/// following the Microsoft PE Authenticode specification:
/// 1. Bytes from 0 to CheckSum field
/// 2. Bytes after CheckSum to Certificate Table DataDirectory entry
/// 3. Bytes after Certificate Table DataDirectory entry to end of headers (`SizeOfHeaders`)
/// 4. Each section's raw data sorted by `PointerToRawData`
/// 5. Any trailing overlay data excluding the Attribute Certificate Table
pub struct AuthenticodeRanges {
    pub spans: std.ArrayListUnmanaged(ByteSpan);
    pub checksum_offset: usize;
    pub cert_table_entry_offset: usize;
    pub allocator: std.mem.Allocator;

    pub static fn compute(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        header: PeHeader,
        sections: []const SectionTable,
    ): !AuthenticodeRanges {
        const opt = header.optional_header orelse return GoblinError.Malformed;
        const pe_off: usize = @as(usize, header.dos_header.pe_pointer);
        const opt_off = try checkedAdd(pe_off, SIZEOF_PE_MAGIC + SIZEOF_COFF_HEADER);

        // CheckSum is at offset 64 from start of OptionalHeader for both PE32 and PE32+
        const checksum_off = try checkedAdd(opt_off, 64);
        const checksum_end = try checkedAdd(checksum_off, 4);

        // Certificate Table DataDirectory entry (index 4):
        // PE32: standard(28) + windows(68) = 96; PE32+: standard(24) + windows(88) = 112
        const dd_base = if (opt.is64()) opt_off + 112 else opt_off + 96;
        const cert_dd_off = try checkedAdd(dd_base, DIR_CERTIFICATE_TABLE * SIZEOF_DATA_DIRECTORY);
        const cert_dd_end = try checkedAdd(cert_dd_off, SIZEOF_DATA_DIRECTORY);

        const size_of_headers: usize = @as(usize, opt.windows_fields.size_of_headers);
        if (size_of_headers > bytes.len or cert_dd_end > size_of_headers) {
            return GoblinError.Malformed;
        }

        let spans = std.ArrayListUnmanaged(ByteSpan).empty;
        errdefer spans.deinit(allocator);

        // 1. DOS header through CheckSum
        spans.append(allocator, ByteSpan{ start: 0, end: checksum_off }) catch return GoblinError.OutOfMemory;
        // 2. After CheckSum through Certificate Table DataDirectory entry
        spans.append(allocator, ByteSpan{ start: checksum_end, end: cert_dd_off }) catch return GoblinError.OutOfMemory;
        // 3. After Certificate Table DataDirectory entry through SizeOfHeaders
        spans.append(allocator, ByteSpan{ start: cert_dd_end, end: size_of_headers }) catch return GoblinError.OutOfMemory;

        // 4. Collect non-empty sections and sort by PointerToRawData (insertion sort)
        let sec_spans = std.ArrayListUnmanaged(ByteSpan).empty;
        defer sec_spans.deinit(allocator);
        let i: usize = 0;
        while (i < sections.len) {
            const sec = sections[i];
            if (sec.size_of_raw_data > 0) {
                const s_start: usize = @as(usize, sec.pointer_to_raw_data);
                const s_end = try checkedAdd(s_start, @as(usize, sec.size_of_raw_data));
                if (s_end > bytes.len) return GoblinError.BufferTooShort;
                sec_spans.append(allocator, ByteSpan{ start: s_start, end: s_end }) catch return GoblinError.OutOfMemory;
            }
            i += 1;
        }

        let a: usize = 1;
        while (a < sec_spans.items.len) {
            const key = sec_spans.items[a];
            let b: usize = a;
            while (b > 0 and sec_spans.items[b - 1].start > key.start) {
                sec_spans.items[b] = sec_spans.items[b - 1];
                b -= 1;
            }
            sec_spans.items[b] = key;
            a += 1;
        }

        let sum_of_bytes_hashed: usize = size_of_headers;
        let k: usize = 0;
        while (k < sec_spans.items.len) {
            const sp = sec_spans.items[k];
            spans.append(allocator, sp) catch return GoblinError.OutOfMemory;
            if (sp.end > sum_of_bytes_hashed) {
                sum_of_bytes_hashed = sp.end;
            }
            k += 1;
        }

        // 5. Trailing overlay data excluding Certificate Table
        let cert_size: usize = 0;
        if (cert_dd := opt.data_directories.getCertificateTable()) {
            cert_size = @as(usize, cert_dd.size);
        }
        const extra_end = if (bytes.len >= cert_size) bytes.len - cert_size else 0;
        if (extra_end > sum_of_bytes_hashed) {
            spans.append(allocator, ByteSpan{ start: sum_of_bytes_hashed, end: extra_end }) catch return GoblinError.OutOfMemory;
        }

        return AuthenticodeRanges{
            spans: spans,
            checksum_offset: checksum_off,
            cert_table_entry_offset: cert_dd_off,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.spans.deinit(_.allocator);
    }

    pub fn totalBytes(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.spans.items.len) {
            total += _.spans.items[i].len();
            i += 1;
        }
        return total;
    }
}
