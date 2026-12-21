// Printers and CUPS / lpstat / PowerShell parsers.
// Ported from systeminformation/lib/printer.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileIntoBuf,
    getValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct PrinterData {
    pub id: SmallStr = SmallStr.empty(),
    pub name: MedStr = MedStr.empty(),
    pub model: MedStr = MedStr.empty(),
    pub uri: MedStr = MedStr.empty(),
    pub uuid: SmallStr = SmallStr.empty(),
    pub status: SmallStr = SmallStr.empty(),
    pub local: bool = true,
    pub is_default: bool = false,
    pub shared: bool = false,
}

// ============================================================================
// CUPS `/etc/cups/printers.conf` Parser
// ============================================================================

/// Parses CUPS `/etc/cups/printers.conf` configuration blocks into `PrinterData`.
pub fn parseCupsPrintersConf(allocator: std.mem.Allocator, text: []const u8): ![]PrinterData {
    let list = std.ArrayListUnmanaged(PrinterData).empty;
    errdefer list.deinit(allocator);

    let current = PrinterData{};
    let in_printer = false;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0 or line[0] == '#') continue;

        if (startsWithIgnoreCase(line, "<Printer ") or startsWithIgnoreCase(line, "<DefaultPrinter ")) {
            current = PrinterData{};
            in_printer = true;
            current.is_default = startsWithIgnoreCase(line, "<DefaultPrinter ");
            const sp = std.mem.indexOfScalar(u8, line, ' ') orelse continue;
            const end = std.mem.indexOfScalar(u8, line, '>') orelse line.len;
            const pname = trimSpaces(line[sp + 1 .. end]);
            current.name.set(pname);
            current.id.set(pname);
            continue;
        }
        if (startsWithIgnoreCase(line, "</Printer>") or startsWithIgnoreCase(line, "</DefaultPrinter>")) {
            if (in_printer) {
                list.append(allocator, current)?;
                in_printer = false;
            }
            continue;
        }
        if (!in_printer) continue;

        if (startsWithIgnoreCase(line, "UUID ")) {
            current.uuid.set(trimSpaces(line[5..]));
        } else if (startsWithIgnoreCase(line, "Info ")) {
            current.model.set(trimSpaces(line[5..]));
        } else if (startsWithIgnoreCase(line, "MakeModel ")) {
            current.model.set(trimSpaces(line[10..]));
        } else if (startsWithIgnoreCase(line, "DeviceURI ")) {
            const uri = trimSpaces(line[10..]);
            current.uri.set(uri);
            current.local = !startsWithIgnoreCase(uri, "ipp://") and
                !startsWithIgnoreCase(uri, "ipps://") and
                !startsWithIgnoreCase(uri, "http://") and
                !startsWithIgnoreCase(uri, "https://") and
                !startsWithIgnoreCase(uri, "socket://");
        } else if (startsWithIgnoreCase(line, "State ")) {
            current.status.set(trimSpaces(line[6..]));
        } else if (startsWithIgnoreCase(line, "Shared ")) {
            current.shared = eqlIgnoreCase(trimSpaces(line[7..]), "Yes");
        }
    }
    return list.toOwnedSlice(allocator);
}

/// Parses `lpstat -p -d` output into `PrinterData`.
pub fn parseLpstatOutput(allocator: std.mem.Allocator, text: []const u8): ![]PrinterData {
    let list = std.ArrayListUnmanaged(PrinterData).empty;
    errdefer list.deinit(allocator);

    let default_name = SmallStr.empty();
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (startsWithIgnoreCase(line, "system default destination:")) {
            default_name.set(trimSpaces(line[27..]));
        }
    }

    let it2 = std.mem.splitScalar(u8, text, '\n');
    while (raw := it2.next()) {
        const line = trimSpaces(raw);
        if (!startsWithIgnoreCase(line, "printer ")) continue;
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 3) continue;

        let item = PrinterData{};
        item.id.set(toks[1]);
        item.name.set(toks[1]);
        item.is_default = !default_name.isEmpty() and eqlIgnoreCase(toks[1], default_name.slice());
        if (containsIgnoreCase(line, "idle")) {
            item.status.set("idle");
        } else if (containsIgnoreCase(line, "printing")) {
            item.status.set("printing");
        } else if (containsIgnoreCase(line, "disabled")) {
            item.status.set("disabled");
        } else {
            item.status.set("unknown");
        }
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses Windows PowerShell `Get-Printer | Format-List` blocks into `PrinterData`.
pub fn parseWindowsPrinters(allocator: std.mem.Allocator, text: []const u8): ![]PrinterData {
    let list = std.ArrayListUnmanaged(PrinterData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (raw := it.next()) {
        const block = trimSpaces(raw);
        if (block.len == 0) continue;
        const name = getValue(block, "Name", ':', true, false);
        if (name.len == 0) continue;

        let item = PrinterData{};
        item.id.set(name);
        item.name.set(name);
        item.model.set(getValue(block, "DriverName", ':', true, false));
        item.uri.set(getValue(block, "PortName", ':', true, false));
        item.status.set(getValue(block, "PrinterStatus", ':', true, false));
        item.shared = eqlIgnoreCase(getValue(block, "Shared", ':', true, false), "True");
        item.local = !eqlIgnoreCase(getValue(block, "Type", ':', true, false), "Connection");
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Reads live configured printers from `/etc/cups/printers.conf` on Linux when accessible.
pub fn printer(allocator: std.mem.Allocator): ![]PrinterData {
    if (comptime builtin.os.tag == .linux) {
        let buf: [32768]u8 = undefined;
        if (text := readFileIntoBuf("/etc/cups/printers.conf", &buf)) {
            return parseCupsPrintersConf(allocator, text);
        }
    }
    return unsafe { allocator.alloc(PrinterData, 0) };
}
