// Compression levels, special strategies, and LZ77 tuning options.
// Ported 1:1 from crates.io/deflate@1.0.0 src/compression_options.rs.

/// Maximum number of hash chain probes for high compression.
pub const HIGH_MAX_HASH_CHECKS: u16 = 1768;
/// Lazy matching threshold for high compression.
pub const HIGH_LAZY_IF_LESS_THAN: u16 = 128;
/// Absolute upper bound on hash chain probes (full 32KB window).
pub const MAX_HASH_CHECKS: u16 = 32 * 1024;
/// Default number of hash chain probes.
pub const DEFAULT_MAX_HASH_CHECKS: u16 = 128;
/// Default lazy matching threshold.
pub const DEFAULT_LAZY_IF_LESS_THAN: u16 = 32;
/// Fast mode hash chain probes.
pub const FAST_MAX_HASH_CHECKS: u16 = 8;
/// Fast mode lazy matching threshold (0 disables lazy matching).
pub const FAST_LAZY_IF_LESS_THAN: u16 = 0;

/// High-level compression preset (`deflate::Compression`).
pub enum Compression {
    Fast,
    Default,
    Best,

    pub fn toOptions(): CompressionOptions {
        switch (_) {
            Compression.Fast => return CompressionOptions.fast(),
            Compression.Default => return CompressionOptions.default(),
            Compression.Best => return CompressionOptions.high(),
        }
    }
}

/// Matching algorithm variant (`deflate::lz77::MatchingType`).
pub enum MatchingType {
    Greedy,
    Lazy,
}

/// Special compression modes (`deflate::SpecialOptions`).
pub enum SpecialOptions {
    Normal,
    Rle,
    HuffmanOnly,
}

/// Fine-grained compression parameters (`deflate::CompressionOptions`).
pub struct CompressionOptions {
    pub max_hash_checks: u16,
    pub lazy_if_less_than: u16,
    pub matching_type: MatchingType,
    pub special: SpecialOptions,

    pub static fn default(): CompressionOptions {
        return CompressionOptions {
            max_hash_checks: DEFAULT_MAX_HASH_CHECKS,
            lazy_if_less_than: DEFAULT_LAZY_IF_LESS_THAN,
            matching_type: MatchingType.Lazy,
            special: SpecialOptions.Normal,
        };
    }

    pub static fn fast(): CompressionOptions {
        return CompressionOptions {
            max_hash_checks: FAST_MAX_HASH_CHECKS,
            lazy_if_less_than: FAST_LAZY_IF_LESS_THAN,
            matching_type: MatchingType.Greedy,
            special: SpecialOptions.Normal,
        };
    }

    pub static fn high(): CompressionOptions {
        return CompressionOptions {
            max_hash_checks: HIGH_MAX_HASH_CHECKS,
            lazy_if_less_than: HIGH_LAZY_IF_LESS_THAN,
            matching_type: MatchingType.Lazy,
            special: SpecialOptions.Normal,
        };
    }

    pub static fn rle(): CompressionOptions {
        return CompressionOptions {
            max_hash_checks: 1,
            lazy_if_less_than: 0,
            matching_type: MatchingType.Greedy,
            special: SpecialOptions.Rle,
        };
    }

    pub static fn huffmanOnly(): CompressionOptions {
        return CompressionOptions {
            max_hash_checks: 0,
            lazy_if_less_than: 0,
            matching_type: MatchingType.Greedy,
            special: SpecialOptions.HuffmanOnly,
        };
    }

    pub static fn fromSpecial(mode: SpecialOptions): CompressionOptions {
        switch (mode) {
            SpecialOptions.Normal => return CompressionOptions.default(),
            SpecialOptions.Rle => return CompressionOptions.rle(),
            SpecialOptions.HuffmanOnly => return CompressionOptions.huffmanOnly(),
        }
    }

    pub static fn fromLevel(level: u8): CompressionOptions {
        if (level == 0) return CompressionOptions.huffmanOnly();
        if (level <= 3) return CompressionOptions.fast();
        if (level <= 6) return CompressionOptions.default();
        return CompressionOptions.high();
    }

    pub fn isRle(): bool { return _.special == SpecialOptions.Rle; }
    pub fn isHuffmanOnly(): bool { return _.special == SpecialOptions.HuffmanOnly; }
    pub fn usesLazyMatching(): bool {
        return _.matching_type == MatchingType.Lazy and _.lazy_if_less_than > 0 and _.special == SpecialOptions.Normal;
    }
}

pub const DEFAULT_OPTIONS: CompressionOptions = CompressionOptions {
    max_hash_checks: DEFAULT_MAX_HASH_CHECKS,
    lazy_if_less_than: DEFAULT_LAZY_IF_LESS_THAN,
    matching_type: MatchingType.Lazy,
    special: SpecialOptions.Normal,
};
