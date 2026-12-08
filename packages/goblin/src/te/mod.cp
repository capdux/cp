// goblin/src/te/mod.cp — High-level UEFI Terse Executable (TE) parser

import { GoblinError } from "../error.cp";
import { TeHeader, SIZEOF_TE_HEADER } from "./header.cp";
import { SectionTable } from "../pe/section_table.cp";
import { DebugData } from "../pe/debug.cp";
import { BaseRelocations } from "../pe/relocation.cp";
import { PeOptions } from "../pe/options.cp";

/// High-level parsed UEFI Terse Executable (TE) binary.
pub struct TE {
    pub header: TeHeader;
    pub sections: std.ArrayListUnmanaged(SectionTable);
    pub debug_data: DebugData?;
    pub base_relocations: BaseRelocations?;
    pub entry: usize;
    pub image_base: u64;
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !TE {
        const header = try TeHeader.parse(bytes);
        const sections = try SectionTable.parseAll(
            allocator,
            bytes,
            SIZEOF_TE_HEADER,
            @as(usize, header.number_of_sections),
            null,
        );
        errdefer {
            let s = sections;
            s.deinit(allocator);
        }

        const opts = PeOptions.defaultOptions();
        let debug_data: DebugData? = null;
        if (!header.debug_directory.isEmpty()) {
            debug_data = DebugData.parse(bytes, header.debug_directory, sections.items, 512, opts) catch null;
        }
        let base_relocations: BaseRelocations? = null;
        if (!header.relocation_directory.isEmpty()) {
            base_relocations = BaseRelocations.parse(allocator, bytes, header.relocation_directory, sections.items, 512, opts) catch null;
        }

        return TE{
            header: header,
            sections: sections,
            debug_data: debug_data,
            base_relocations: base_relocations,
            entry: @as(usize, header.address_of_entry_point),
            image_base: header.image_base,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.sections.deinit(_.allocator);
        if (_.base_relocations != null) {
            _.base_relocations.?.deinit();
        }
    }
}
