// Source: crates.io/idna (https://github.com/servo/rust-url)
// Deprecated UTS #46 API for CP, 1:1 parity with `idna-1.1.0/src/deprecated.rs`.
// Provides transitional preprocessing (`map_transitional`), `Config`, and `Idna`.

import { decodeUtf8Next, encodeUtf8Char } from "./punycode.cp";
import {
    AsciiDenyList,
    Hyphens,
    ErrorPolicy,
    ProcessingSuccess,
    ProcessingError,
    ProcessOutcome,
    SliceSink,
    Uts46,
    verify_dns_length,
} from "./uts46.cp";

/// Trait for constructing default configuration values (`core::default::Default` parity).
pub trait DefaultValue {
    /// Returns the default value for this type.
    pub static fn defaultValue(): Self;
}

/// Performs preprocessing equivalent to UTS #46 transitional processing
/// when `transitional` is `true`:
/// - `U+00DF` (`ß`) and `U+1E9E` (`ẞ`) -> `"ss"`
/// - `U+03C2` (`ς`) -> `U+03C3` (`σ`)
/// - `U+200C` (ZWNJ) and `U+200D` (ZWJ) -> deleted
///
/// If `transitional` is `false` or no transitional characters are present, copies
/// `domain` into `out` unchanged. Returns the written byte length, or `null` if
/// `out` has insufficient capacity.
pub fn map_transitional(domain: []const u8, transitional: bool, out: []u8): usize? {
    if (!transitional) {
        if (domain.len > out.len) {
            return null;
        }
        let i: usize = 0;
        while (i < domain.len) : (i += 1) {
            out[i] = domain[i];
        }
        return domain.len;
    }

    let offset: usize = 0;
    let out_pos: usize = 0;
    while (offset < domain.len) {
        const step = decodeUtf8Next(domain, offset);
        if (step.bytes_consumed == 0) {
            break;
        }
        const cp = step.code_point;
        if (step.valid && (cp == 0x00DF || cp == 0x1E9E)) {
            if (out_pos + 2 > out.len) {
                return null;
            }
            out[out_pos] = 's' as u8;
            out[out_pos + 1] = 's' as u8;
            out_pos += 2;
        } else if (step.valid && cp == 0x03C2) {
            const w = encodeUtf8Char(0x03C3, out, out_pos);
            if (w == 0) {
                return null;
            }
            out_pos += w;
        } else if (step.valid && (cp == 0x200C || cp == 0x200D)) {
            // Deleted in transitional processing
        } else {
            if (out_pos + step.bytes_consumed > out.len) {
                return null;
            }
            let k: usize = 0;
            while (k < step.bytes_consumed) : (k += 1) {
                out[out_pos + k] = domain[offset + k];
            }
            out_pos += step.bytes_consumed;
        }
        offset += step.bytes_consumed;
    }
    return out_pos;
}

/// Deprecated UTS #46 configuration API (`idna::Config` parity).
///
/// The defaults match `_beStrict=false_` in the WHATWG URL Standard.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct Config {
    /// Whether to enforce STD3 ASCII rules.
    pub use_std3_ascii_rules_flag: bool = false,
    /// Whether to enable deprecated transitional processing.
    pub transitional_processing_flag: bool = false,
    /// Whether to perform _VerifyDNSLength_ in `to_ascii`.
    pub verify_dns_length_flag: bool = false,
    /// Whether to check hyphens in first and last positions.
    pub check_hyphens_flag: bool = false,

    /// Whether to enforce STD3 (`true`) or no deny list (`false`).
    pub fn use_std3_ascii_rules(value: bool): Config {
        return Config{
            use_std3_ascii_rules_flag: value,
            transitional_processing_flag: _.transitional_processing_flag,
            verify_dns_length_flag: _.verify_dns_length_flag,
            check_hyphens_flag: _.check_hyphens_flag,
        };
    }

    /// Whether to enable (deprecated) transitional processing.
    pub fn transitional_processing(value: bool): Config {
        return Config{
            use_std3_ascii_rules_flag: _.use_std3_ascii_rules_flag,
            transitional_processing_flag: value,
            verify_dns_length_flag: _.verify_dns_length_flag,
            check_hyphens_flag: _.check_hyphens_flag,
        };
    }

    /// Whether the _VerifyDNSLength_ operation should be performed by `to_ascii`.
    /// For compatibility with previous behavior, a trailing root label dot is allowed.
    pub fn verify_dns_length(value: bool): Config {
        return Config{
            use_std3_ascii_rules_flag: _.use_std3_ascii_rules_flag,
            transitional_processing_flag: _.transitional_processing_flag,
            verify_dns_length_flag: value,
            check_hyphens_flag: _.check_hyphens_flag,
        };
    }

    /// Whether to enforce STD3 rules for hyphen placement (first and last position).
    pub fn check_hyphens(value: bool): Config {
        return Config{
            use_std3_ascii_rules_flag: _.use_std3_ascii_rules_flag,
            transitional_processing_flag: _.transitional_processing_flag,
            verify_dns_length_flag: _.verify_dns_length_flag,
            check_hyphens_flag: value,
        };
    }

    /// Obsolete method retained to ease migration.
    pub fn use_idna_2008_rules(value: bool): Config {
        const _unused = value;
        if (_unused) {
            return Config{
                use_std3_ascii_rules_flag: _.use_std3_ascii_rules_flag,
                transitional_processing_flag: _.transitional_processing_flag,
                verify_dns_length_flag: _.verify_dns_length_flag,
                check_hyphens_flag: _.check_hyphens_flag,
            };
        }
        return Config{
            use_std3_ascii_rules_flag: _.use_std3_ascii_rules_flag,
            transitional_processing_flag: _.transitional_processing_flag,
            verify_dns_length_flag: _.verify_dns_length_flag,
            check_hyphens_flag: _.check_hyphens_flag,
        };
    }

    /// Computes the `AsciiDenyList` corresponding to this `Config`.
    pub fn denyList(): AsciiDenyList {
        if (_.use_std3_ascii_rules_flag) {
            return AsciiDenyList.std3();
        }
        return AsciiDenyList.empty();
    }

    /// Computes the `Hyphens` mode corresponding to this `Config`.
    pub fn hyphensMode(): Hyphens {
        if (_.check_hyphens_flag) {
            return Hyphens.CheckFirstLast;
        }
        return Hyphens.Allow;
    }

    /// Runs UTS #46 ToASCII using this configuration into `out`.
    /// Returns the number of bytes written, or `null` on error.
    pub fn to_ascii(domain: []const u8, out: []u8): usize? {
        let codec = Idna.new(Config{
            use_std3_ascii_rules_flag: _.use_std3_ascii_rules_flag,
            transitional_processing_flag: _.transitional_processing_flag,
            verify_dns_length_flag: _.verify_dns_length_flag,
            check_hyphens_flag: _.check_hyphens_flag,
        });
        return codec.to_ascii(domain, out);
    }

    /// Runs UTS #46 ToUnicode using this configuration into `out`.
    pub fn to_unicode(domain: []const u8, out: []u8, written_len: *usize): ProcessOutcome {
        let codec = Idna.new(Config{
            use_std3_ascii_rules_flag: _.use_std3_ascii_rules_flag,
            transitional_processing_flag: _.transitional_processing_flag,
            verify_dns_length_flag: _.verify_dns_length_flag,
            check_hyphens_flag: _.check_hyphens_flag,
        });
        return codec.to_unicode(domain, out, written_len);
    }
}

impl DefaultValue for Config {
    pub static fn defaultValue(): Config {
        return Config{
            use_std3_ascii_rules_flag: false,
            transitional_processing_flag: false,
            verify_dns_length_flag: false,
            check_hyphens_flag: false,
        };
    }
}

/// Deprecated codec wrapper (`idna::Idna` parity).
/// Prefer `Uts46` or the crate-top-level functions (`domain_to_ascii_cow`, `domainToAscii`).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct Idna {
    /// Active UTS #46 configuration.
    pub config: Config = Config{},

    /// Creates a new `Idna` codec with the given `Config`.
    pub static fn new(config: Config): Idna {
        return Idna{ config: config };
    }

    /// Performs UTS #46 _ToASCII_ into `out`, returning the written byte count or `null` on error.
    pub fn to_ascii(*_, domain: []const u8, out: []u8): usize? {
        let mapped_buf: [1024]u8 = undefined;
        const mapped_len_opt = map_transitional(
            domain,
            _.config.transitional_processing_flag,
            mapped_buf[0..1024],
        );
        if (mapped_len_opt == null) {
            return null;
        }
        const mapped = mapped_buf[0..mapped_len_opt.?];
        let sink = SliceSink.init(out);
        const uts = Uts46.new();
        const outcome = uts.process(
            mapped,
            _.config.denyList(),
            _.config.hyphensMode(),
            ErrorPolicy.FailFast,
            false,
            &sink,
            null,
        );
        if (!outcome.ok) {
            return null;
        }
        if (outcome.success == ProcessingSuccess.Passthrough) {
            if (_.config.verify_dns_length_flag && !verify_dns_length(mapped, true)) {
                return null;
            }
            if (mapped.len > out.len) {
                return null;
            }
            let i: usize = 0;
            while (i < mapped.len) : (i += 1) {
                out[i] = mapped[i];
            }
            return mapped.len;
        }
        const written = sink.writtenLen();
        if (_.config.verify_dns_length_flag && !verify_dns_length(out[0..written], true)) {
            return null;
        }
        return written;
    }

    /// Performs UTS #46 _ToUnicode_ into `out`.
    pub fn to_unicode(*_, domain: []const u8, out: []u8, written_len: *usize): ProcessOutcome {
        let mapped_buf: [1024]u8 = undefined;
        const mapped_len_opt = map_transitional(
            domain,
            _.config.transitional_processing_flag,
            mapped_buf[0..1024],
        );
        if (mapped_len_opt == null) {
            written_len.* = 0;
            return ProcessOutcome{
                ok: false,
                success: ProcessingSuccess.WroteToSink,
                err: ProcessingError.SinkError,
                is_bidi: false,
            };
        }
        const mapped = mapped_buf[0..mapped_len_opt.?];
        let sink = SliceSink.init(out);
        const uts = Uts46.new();
        const outcome = uts.process(
            mapped,
            _.config.denyList(),
            _.config.hyphensMode(),
            ErrorPolicy.MarkErrors,
            true,
            &sink,
            null,
        );
        if (outcome.ok && outcome.success == ProcessingSuccess.Passthrough) {
            if (mapped.len > out.len) {
                written_len.* = 0;
                return ProcessOutcome{
                    ok: false,
                    success: ProcessingSuccess.WroteToSink,
                    err: ProcessingError.SinkError,
                    is_bidi: outcome.is_bidi,
                };
            }
            let i: usize = 0;
            while (i < mapped.len) : (i += 1) {
                out[i] = mapped[i];
            }
            written_len.* = mapped.len;
            return outcome;
        }
        written_len.* = sink.writtenLen();
        return outcome;
    }
}

impl DefaultValue for Idna {
    pub static fn defaultValue(): Idna {
        return Idna{
            config: Config.defaultValue(),
        };
    }
}
