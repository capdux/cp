// goblin/src/error.cp — Custom Goblin error types and diagnostics

pub err GoblinError {
    Malformed,
    BadMagic,
    BadOffset,
    BadInput,
    TooBig,
    BufferTooShort,
    InvalidUtf8,
    InvalidHeader,
    InvalidSection,
    InvalidSegment,
    InvalidSymbol,
    InvalidRelocation,
    InvalidDynamic,
    InvalidLoadCommand,
    InvalidArchive,
    InvalidResource,
    InvalidExport,
    InvalidImport,
    InvalidDebug,
    InvalidException,
    InvalidTls,
    InvalidCertificate,
    InvalidClr,
    UnsupportedArchitecture,
    UnsupportedFormat,
    IntegerOverflow,
    OutOfMemory,
    IoError,
}

pub enum ErrorKind {
    Malformed,
    BadMagic,
    Scroll,
    BufferTooShort,
    Io,
}

pub struct ErrorDetail {
    pub kind: ErrorKind;
    pub code: GoblinError;
    pub magic: u64;
    pub offset: usize;
    pub count: usize;
    pub item: []const u8;
    pub message: []const u8;

    pub static fn malformed(msg: []const u8): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.Malformed,
            code: GoblinError.Malformed,
            magic: 0,
            offset: 0,
            count: 0,
            item: "",
            message: msg,
        };
    }

    pub static fn badMagic(magic: u64): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.BadMagic,
            code: GoblinError.BadMagic,
            magic: magic,
            offset: 0,
            count: 0,
            item: "",
            message: "Invalid magic number",
        };
    }

    pub static fn badOffset(offset: usize): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.Scroll,
            code: GoblinError.BadOffset,
            magic: 0,
            offset: offset,
            count: 0,
            item: "",
            message: "Offset out of bounds",
        };
    }

    pub static fn badInput(size: usize, msg: []const u8): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.Scroll,
            code: GoblinError.BadInput,
            magic: 0,
            offset: 0,
            count: size,
            item: "",
            message: msg,
        };
    }

    pub static fn bufferTooShort(n: usize, item: []const u8): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.BufferTooShort,
            code: GoblinError.BufferTooShort,
            magic: 0,
            offset: 0,
            count: n,
            item: item,
            message: "Buffer is too short",
        };
    }

    pub static fn ioError(msg: []const u8): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.Io,
            code: GoblinError.IoError,
            magic: 0,
            offset: 0,
            count: 0,
            item: "",
            message: msg,
        };
    }

    pub fn isMalformed(): bool {
        return _.kind == ErrorKind.Malformed;
    }

    pub fn isBadMagic(): bool {
        return _.kind == ErrorKind.BadMagic;
    }

    pub fn isBufferTooShort(): bool {
        return _.kind == ErrorKind.BufferTooShort;
    }

    pub fn isScroll(): bool {
        return _.kind == ErrorKind.Scroll;
    }

    pub fn format(buf: []u8): []const u8 {
        switch (_.kind) {
            ErrorKind.Malformed => {
                return std.fmt.bufPrint(buf, "Malformed entity: {s}", .{_.message}) catch _.message;
            },
            ErrorKind.BadMagic => {
                return std.fmt.bufPrint(buf, "Invalid magic number: 0x{x}", .{_.magic}) catch "Invalid magic number";
            },
            ErrorKind.Scroll => {
                if (_.code == GoblinError.BadOffset) {
                    return std.fmt.bufPrint(buf, "Bad offset: {d}", .{_.offset}) catch "Bad offset";
                }
                return std.fmt.bufPrint(buf, "Bad input ({d}): {s}", .{ _.count, _.message }) catch _.message;
            },
            ErrorKind.BufferTooShort => {
                return std.fmt.bufPrint(buf, "Buffer is too short for {d} {s}", .{ _.count, _.item }) catch "Buffer too short";
            },
            ErrorKind.Io => {
                return std.fmt.bufPrint(buf, "IO error: {s}", .{_.message}) catch _.message;
            },
        }
    }
}

pub fn errorName(e: GoblinError): []const u8 {
    switch (e) {
        GoblinError.Malformed => return "Malformed",
        GoblinError.BadMagic => return "BadMagic",
        GoblinError.BadOffset => return "BadOffset",
        GoblinError.BadInput => return "BadInput",
        GoblinError.TooBig => return "TooBig",
        GoblinError.BufferTooShort => return "BufferTooShort",
        GoblinError.InvalidUtf8 => return "InvalidUtf8",
        GoblinError.InvalidHeader => return "InvalidHeader",
        GoblinError.InvalidSection => return "InvalidSection",
        GoblinError.InvalidSegment => return "InvalidSegment",
        GoblinError.InvalidSymbol => return "InvalidSymbol",
        GoblinError.InvalidRelocation => return "InvalidRelocation",
        GoblinError.InvalidDynamic => return "InvalidDynamic",
        GoblinError.InvalidLoadCommand => return "InvalidLoadCommand",
        GoblinError.InvalidArchive => return "InvalidArchive",
        GoblinError.InvalidResource => return "InvalidResource",
        GoblinError.InvalidExport => return "InvalidExport",
        GoblinError.InvalidImport => return "InvalidImport",
        GoblinError.InvalidDebug => return "InvalidDebug",
        GoblinError.InvalidException => return "InvalidException",
        GoblinError.InvalidTls => return "InvalidTls",
        GoblinError.InvalidCertificate => return "InvalidCertificate",
        GoblinError.InvalidClr => return "InvalidClr",
        GoblinError.UnsupportedArchitecture => return "UnsupportedArchitecture",
        GoblinError.UnsupportedFormat => return "UnsupportedFormat",
        GoblinError.IntegerOverflow => return "IntegerOverflow",
        GoblinError.OutOfMemory => return "OutOfMemory",
        GoblinError.IoError => return "IoError",
    }
}
