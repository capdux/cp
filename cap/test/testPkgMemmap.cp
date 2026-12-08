// cap/test/testPkgMemmap.cp — Comprehensive tests for `memmap`
const std = @import("std");
import { expect } from "cap:test";
import {
    Protection,
    MapMode,
    pageSize,
    alignDownToPage,
    alignUpToPage,
    WINDOWS_ALLOCATION_GRANULARITY,
    WindowsViewOffset,
    toWindowsPageProtect,
    toWindowsFileMapAccess,
    PAGE_READWRITE,
    FILE_MAP_COPY,
    Mmap,
    MmapMut,
    MmapOptions,
} from "memmap";

fn main(): !void {
    // 1. Page alignment and protection helpers
    {
        const ps = pageSize();
        expect(ps >= 4096);
        expect(alignDownToPage(ps + 123) == ps);
        expect(alignUpToPage(ps + 1) == ps * 2);
        expect(alignUpToPage(ps) == ps);
        expect(Protection.READ_WRITE.toPosixBits() != 0);
        expect(toWindowsPageProtect(Protection.READ_WRITE, .Shared) == PAGE_READWRITE);
        expect(toWindowsFileMapAccess(Protection.READ_WRITE, .Private) == FILE_MAP_COPY);

        const wv = WindowsViewOffset.compute(70000, 1024, WINDOWS_ALLOCATION_GRANULARITY)?;
        expect(wv.offset_high == 0 and wv.offset_low == 65536);
        expect(wv.alignment == 70000 - 65536);
        expect(wv.aligned_len == 1024 + wv.alignment);
    }

    // 2. Anonymous memory map: write, read, makeReadOnly, makeMut
    {
        let mm = MmapMut.mapAnon(128)?;
        expect(mm.len() == 128 and !mm.isEmpty());
        mm.copyFromSlice("Hello, memmap!")?;
        expect(std.mem.eql(u8, mm.asSlice()[0..14], "Hello, memmap!"));

        let ro = mm.makeReadOnly()?;
        expect(mm.len() == 0); // moved
        expect(std.mem.eql(u8, ro.asSlice()[0..14], "Hello, memmap!"));

        let rw = ro.makeMut()?;
        defer rw.deinit();
        expect(ro.len() == 0);
        rw.asMutSlice()[0] = 'h';
        expect(std.mem.eql(u8, rw.asSlice()[0..14], "hello, memmap!"));
    }

    // 3. Anonymous stack map via MmapOptions
    {
        let opts = MmapOptions.new();
        * = opts.stack().len(4096);
        let st = opts.mapAnon()?;
        defer st.deinit();
        expect(st.len() == 4096);
        st.asMutSlice()[4095] = 0xAB;
        expect(st.asSlice()[4095] == 0xAB);
    }

    // 4. Zero-length mapping returns error.ZeroLength
    {
        const zero_ok = blk: {
            * = MmapMut.mapAnon(0) catch (e) {
                break :blk e == error.ZeroLength;
            };
            break :blk false;
        };
        expect(zero_ok);
    }

    // 5. Real file-backed read-only & copy-on-write mapping with offset + len
    {
        let ro = Mmap.mapPath("/data/dev/cp/packages/memmap/cap.json")?;
        defer ro.deinit();
        expect(ro.len() > 20);
        expect(ro.asSlice()[0] == '{');

        // Map with non-zero unaligned offset
        let opts = MmapOptions.new();
        * = opts.offset(3).len(10);
        let sub = opts.mapPath("/data/dev/cp/packages/memmap/cap.json")?;
        defer sub.deinit();
        expect(sub.len() == 10);
        expect(std.mem.eql(u8, sub.asSlice(), ro.asSlice()[3..13]));

        // Copy-on-write mapping allows mutation without modifying the file
        let cow_opts = MmapOptions.new();
        * = cow_opts.len(16);
        let cow = cow_opts.mapPathCopy("/data/dev/cp/packages/memmap/cap.json")?;
        defer cow.deinit();
        cow.asMutSlice()[0] = 'X';
        expect(cow.asSlice()[0] == 'X');
        expect(ro.asSlice()[0] == '{');
    }
}
