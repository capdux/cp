// goblin/src/object.cp — Unified `Object` tagged union and `Object.parse` dispatcher

import { GoblinError } from "./error.cp";
import { Hint, takeHintBytes, peekBytes } from "./hint.cp";
import { Elf } from "./elf/mod.cp";
import { PE, Coff } from "./pe/mod.cp";
import { TE } from "./te/mod.cp";
import { Mach } from "./mach/mod.cp";
import { Archive } from "./archive/mod.cp";

/// Unified parseable binary object format supported by Goblin.
pub union(enum) Object {
    Elf: Elf,
    PE: PE,
    TE: TE,
    COFF: Coff,
    Mach: Mach,
    Archive: Archive,
    Unknown: u64,

    /// Detects the format via magic bytes and parses the binary into an `Object`.
    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !Object {
        if (hint_bytes := takeHintBytes(bytes)) {
            const hint = try peekBytes(hint_bytes);
            switch (hint) {
                Hint.Elf => return Object{ Elf: try Elf.parse(allocator, bytes) },
                Hint.Mach, Hint.MachFat => return Object{ Mach: try Mach.parse(allocator, bytes) },
                Hint.Archive => return Object{ Archive: try Archive.parse(allocator, bytes) },
                Hint.PE => return Object{ PE: try PE.parse(allocator, bytes) },
                Hint.TE => return Object{ TE: try TE.parse(allocator, bytes) },
                Hint.COFF => return Object{ COFF: try Coff.parse(allocator, bytes) },
                Hint.Unknown => |magic| return Object{ Unknown: magic },
            }
        }
        return GoblinError.Malformed;
    }

    pub fn deinit(*_) {
        switch (_.*) {
            Object.Elf => |*e| e.deinit(),
            Object.PE => |*p| p.deinit(),
            Object.TE => |*t| t.deinit(),
            Object.COFF => |*c| c.deinit(),
            Object.Mach => |*m| m.deinit(),
            Object.Archive => |*a| a.deinit(),
            Object.Unknown => {},
        }
    }

    pub fn formatName(): []const u8 {
        switch (_) {
            Object.Elf => return "ELF",
            Object.PE => return "PE",
            Object.TE => return "TE",
            Object.COFF => return "COFF",
            Object.Mach => return "Mach-O",
            Object.Archive => return "Archive",
            Object.Unknown => return "Unknown",
        }
    }
}
