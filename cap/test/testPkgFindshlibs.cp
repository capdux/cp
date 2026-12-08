// cap/test/testPkgFindshlibs.cp — Comprehensive tests for `findshlibs`
const std = @import("std");
import { expect } from "cap:test";
import {
    TARGET_SUPPORTED,
    Svma,
    Avma,
    Bias,
    IterationControl,
    SharedLibraryId,
    PT_LOAD,
    PF_R,
    PF_X,
    NT_GNU_BUILD_ID,
    Elf64Phdr,
    parseGnuBuildId,
    LinuxSharedLibrary,
    parseProcMapsLine,
    iterateProcMaps,
    MH_MAGIC_64,
    LC_SEGMENT_64,
    LC_UUID,
    parseMachO64,
    MacSharedLibrary,
    IMAGE_DOS_SIGNATURE,
    IMAGE_NT_SIGNATURE,
    IMAGE_SCN_CNT_CODE,
    CV_SIGNATURE_RSDS,
    parseCodeViewPdb70,
    parsePeHeaders,
    WinSharedLibrary,
    TargetSharedLibrary,
} from "findshlibs";

const CountCtx = struct {
    count: usize,
    saw_code_seg: bool,
    stop_after: usize,
};

fn countCallback(ctx: *CountCtx, shlib: *const LinuxSharedLibrary): IterationControl {
    ctx.count += 1;
    let it = shlib.segments();
    while (seg := it.next()) {
        if (seg.isCode()) {
            ctx.saw_code_seg = true;
        }
    }
    if (ctx.stop_after > 0 and ctx.count >= ctx.stop_after) {
        return .Break;
    }
    return .Continue;
}

fn main(): !void {
    // 1. Address newtypes
    {
        expect(TARGET_SUPPORTED);
        const s = Svma.from(0x1000);
        const b = Bias.from(0x400000);
        const a = s.addBias(b);
        expect(a.toUsize() == 0x401000);
        expect(a.subBias(b).eql(s));

        let buf: [32]u8 = undefined;
        expect(std.mem.eql(u8, a.formatHex(&buf)?, "0x401000"));
    }

    // 2. SharedLibraryId formatting (Uuid, GnuBuildId, PeSignature, PdbSignature)
    {
        let buf: [128]u8 = undefined;
        const uuid_bytes: [16]u8 = [
            0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef,
            0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10,
        ];
        const uid = SharedLibraryId.uuid(uuid_bytes);
        expect(std.mem.eql(u8, uid.format(&buf)?, "01234567-89ab-cdef-fedc-ba9876543210"));
        expect(uid.asBytes().len == 16);

        const bid_bytes: [4]u8 = [0xde, 0xad, 0xbe, 0xef];
        const bid = SharedLibraryId.gnuBuildId(&bid_bytes);
        expect(std.mem.eql(u8, bid.format(&buf)?, "deadbeef"));
        expect(std.mem.eql(u8, bid.formatDebug(&buf)?, "GnuBuildId(\"deadbeef\")"));

        const pe = SharedLibraryId.peSignature(0x5f3a1234, 0x20000);
        expect(std.mem.eql(u8, pe.format(&buf)?, "5F3A123420000"));
        expect(pe.asBytes().len == 0);

        const pdb = SharedLibraryId.pdbSignature(uuid_bytes, 3);
        expect(std.mem.eql(u8, pdb.format(&buf)?, "01234567-89AB-CDEF-FEDC-BA98765432103"));
    }

    // 3. ELF PT_NOTE GNU build-id parser
    {
        let note: [24]u8 = undefined;
        std.mem.writeInt(u32, note[0..4], 4, .little); // namesz = 4 ("GNU\0")
        std.mem.writeInt(u32, note[4..8], 4, .little); // descsz = 4
        std.mem.writeInt(u32, note[8..12], NT_GNU_BUILD_ID, .little);
        @memcpy(note[12..16], "GNU\x00");
        note[16] = 0xca;
        note[17] = 0xfe;
        note[18] = 0xba;
        note[19] = 0xbe;
        @memset(note[20..24], 0);

        const parsed = parseGnuBuildId(&note, 4).?;
        expect(parsed.len == 4 and parsed[0] == 0xca and parsed[3] == 0xbe);
    }

    // 4. Linux /proc/self/maps parsing + live TargetSharedLibrary.each()
    {
        const sample =
            "00400000-00402000 r-xp 00000000 08:01 100 /usr/bin/app\n" ++
            "00402000-00403000 rw-p 00002000 08:01 100 /usr/bin/app\n" ++
            "7f000000-7f010000 r-xp 00000000 08:01 200 /usr/lib/libc.so.6\n";

        const line1 = parseProcMapsLine("00400000-00402000 r-xp 00000000 08:01 100 /usr/bin/app").?;
        expect(line1.start == 0x400000 and line1.end == 0x402000 and line1.executable);
        expect(std.mem.eql(u8, line1.pathname, "/usr/bin/app"));

        let c1 = CountCtx { count: 0, saw_code_seg: false, stop_after: 0 };
        iterateProcMaps(sample, CountCtx, &c1, countCallback);
        expect(c1.count == 2 and c1.saw_code_seg);

        let ctx_break = CountCtx { count: 0, saw_code_seg: false, stop_after: 1 };
        iterateProcMaps(sample, CountCtx, &ctx_break, countCallback);
        expect(ctx_break.count == 1);

        // Live process enumeration
        let live_ctx = CountCtx { count: 0, saw_code_seg: false, stop_after: 0 };
        TargetSharedLibrary.each(CountCtx, &live_ctx, countCallback);
        expect(live_ctx.count >= 1);
    }

    // 5. Mach-O 64-bit parsing
    {
        let buf: [128]u8 = @splat(0);
        std.mem.writeInt(u32, buf[0..4], MH_MAGIC_64, .little);
        std.mem.writeInt(u32, buf[16..20], 2, .little); // ncmds = 2
        std.mem.writeInt(u32, buf[20..24], 96, .little); // sizeofcmds = 72 + 24

        // LC_SEGMENT_64 (__TEXT) at offset 32
        std.mem.writeInt(u32, buf[32..36], LC_SEGMENT_64, .little);
        std.mem.writeInt(u32, buf[36..40], 72, .little);
        @memcpy(buf[40..46], "__TEXT");
        std.mem.writeInt(u64, buf[56..64], 0x100000000, .little);
        std.mem.writeInt(u64, buf[64..72], 0x4000, .little);

        // LC_UUID at offset 104
        std.mem.writeInt(u32, buf[104..108], LC_UUID, .little);
        std.mem.writeInt(u32, buf[108..112], 24, .little);
        buf[112] = 0xAA;
        buf[127] = 0x55;

        const mach = parseMachO64(&buf)?;
        expect(mach.segment_count == 1);
        expect(mach.uuid != null);
        const mlib = MacSharedLibrary.new("/usr/lib/libSystem.B.dylib", 0x2000, mach.segmentSlice(), mach.uuid);
        expect(mlib.actualLoadAddr().toUsize() == 0x100002000);
        expect(mlib.len() == 0x4000);
        expect(mlib.id() != null);
    }

    // 6. Windows PE32+ & CodeView PDB 7.0 parsing
    {
        let cv: [36]u8 = @splat(0);
        std.mem.writeInt(u32, cv[0..4], CV_SIGNATURE_RSDS, .little);
        std.mem.writeInt(u32, cv[4..8], 0x01234567, .little);
        std.mem.writeInt(u16, cv[8..10], 0x89ab, .little);
        std.mem.writeInt(u16, cv[10..12], 0xcdef, .little);
        std.mem.writeInt(u32, cv[20..24], 2, .little);
        @memcpy(cv[24..32], "app.pdb\x00");

        const pdb = parseCodeViewPdb70(&cv)?;
        expect(pdb.guid[0] == 0x01 and pdb.guid[3] == 0x67 and pdb.age == 2);
        expect(std.mem.eql(u8, pdb.pdb_path, "app.pdb"));

        let pe: [256]u8 = @splat(0);
        std.mem.writeInt(u16, pe[0..2], IMAGE_DOS_SIGNATURE, .little);
        std.mem.writeInt(u32, pe[60..64], 64, .little); // e_lfanew = 64
        std.mem.writeInt(u32, pe[64..68], IMAGE_NT_SIGNATURE, .little);
        std.mem.writeInt(u16, pe[70..72], 1, .little); // num_sections = 1
        std.mem.writeInt(u32, pe[72..76], 0x60000000, .little); // timestamp
        std.mem.writeInt(u16, pe[84..86], 64, .little); // opt_size = 64
        std.mem.writeInt(u16, pe[88..90], 0x20b, .little); // PE32+
        std.mem.writeInt(u64, pe[112..120], 0x140000000, .little); // image_base
        std.mem.writeInt(u32, pe[144..148], 0x10000, .little); // size_of_image
        // Section 0 at offset 88 + 64 = 152
        @memcpy(pe[152..157], ".text");
        std.mem.writeInt(u32, pe[160..164], 0x2000, .little); // virtual_size
        std.mem.writeInt(u32, pe[164..168], 0x1000, .little); // virtual_address
        std.mem.writeInt(u32, pe[188..192], IMAGE_SCN_CNT_CODE, .little);

        const parsed_pe = parsePeHeaders(&pe)?;
        expect(parsed_pe.section_count == 1 and parsed_pe.size_of_image == 0x10000);
        const wlib = WinSharedLibrary.new("app.exe", 0x140000000, parsed_pe.timestamp, parsed_pe.size_of_image, parsed_pe.sectionSlice(), pdb);
        expect(wlib.len() == 0x10000);
        expect(std.mem.eql(u8, wlib.debugName().?, "app.pdb"));
        expect(wlib.debugId() != null);
    }
}
