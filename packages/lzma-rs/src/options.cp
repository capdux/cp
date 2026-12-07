//! Compression and decompression options for `lzma-rs`.

/// Alternatives for defining the unpacked size of decoded LZMA data.
pub const DecompressUnpackedSize = union(enum) {
    /// Assume that the 8 bytes used to specify the unpacked size are present in the header.
    /// If the bytes are `0xFFFF_FFFF_FFFF_FFFF`, assume an end-of-payload marker is present.
    ReadFromHeader: void,
    /// Read the 8-byte unpacked size from the header, ignore it, and use the provided value instead.
    /// If `null`, assume an end-of-payload marker is present.
    ReadHeaderButUseProvided: u64?,
    /// Assume that the 8 bytes for unpacked size are *not* present in the header;
    /// use the provided value (`null` means end-of-payload marker).
    UseProvided: u64?,

    pub static fn defaultValue() -> DecompressUnpackedSize {
        return DecompressUnpackedSize { ReadFromHeader: {} };
    }
};

/// Options to tweak LZMA decompression behavior.
pub struct DecompressOptions {
    /// Defines whether the unpacked size should be read from the header or provided.
    pub unpacked_size: DecompressUnpackedSize,
    /// Optional memory limit for the dictionary buffer during decompression (`null` = unlimited).
    pub memlimit: usize?,
    /// Whether to bypass end-of-stream validation (only applies to streaming `Stream` API).
    pub allow_incomplete: bool,

    pub static fn defaultValue() -> DecompressOptions {
        return DecompressOptions {
            unpacked_size: DecompressUnpackedSize.defaultValue(),
            memlimit: null,
            allow_incomplete: false,
        };
    }
}

/// Alternatives for handling unpacked size during LZMA compression.
pub const CompressUnpackedSize = union(enum) {
    /// If `u64`, write that value to the header.
    /// If `null`, write `0xFFFF_FFFF_FFFF_FFFF` indicating unknown size (and emit EOS marker).
    WriteToHeader: u64?,
    /// Do not write the 8-byte unpacked size field to the header.
    SkipWritingToHeader: void,

    pub static fn defaultValue() -> CompressUnpackedSize {
        return CompressUnpackedSize { WriteToHeader: null };
    }
};

/// Options for `lzmaCompressWithOptions`.
pub struct CompressOptions {
    /// Defines whether the unpacked size should be written to the header.
    pub unpacked_size: CompressUnpackedSize,

    pub static fn defaultValue() -> CompressOptions {
        return CompressOptions {
            unpacked_size: CompressUnpackedSize.defaultValue(),
        };
    }
}
