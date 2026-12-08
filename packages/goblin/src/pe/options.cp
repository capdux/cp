// goblin/src/pe/options.cp — PE/COFF parsing configuration options

import { ParseMode } from "../options.cp";

/// Parsing options for PE and COFF binaries.
pub struct PeOptions {
    /// Whether the parser should resolve RVA offsets using section tables (default: true).
    /// Set to false when parsing memory-mapped PE images.
    pub resolve_rva: bool;
    /// Whether to parse attribute certificates (default: true).
    pub parse_attribute_certificates: bool;
    /// Whether to parse TLS directory data (default: true).
    pub parse_tls_data: bool;
    /// Strict vs permissive error recovery mode.
    pub parse_mode: ParseMode;

    pub static fn defaultOptions(): PeOptions {
        return PeOptions{
            resolve_rva: true,
            parse_attribute_certificates: true,
            parse_tls_data: true,
            parse_mode: ParseMode.Strict,
        };
    }

    pub static fn permissive(): PeOptions {
        return PeOptions{
            resolve_rva: true,
            parse_attribute_certificates: true,
            parse_tls_data: true,
            parse_mode: ParseMode.Permissive,
        };
    }

    pub fn withResolveRva(resolve: bool): PeOptions {
        return PeOptions{
            resolve_rva: resolve,
            parse_attribute_certificates: _.parse_attribute_certificates,
            parse_tls_data: _.parse_tls_data,
            parse_mode: _.parse_mode,
        };
    }

    pub fn withParseMode(mode: ParseMode): PeOptions {
        return PeOptions{
            resolve_rva: _.resolve_rva,
            parse_attribute_certificates: _.parse_attribute_certificates,
            parse_tls_data: _.parse_tls_data,
            parse_mode: mode,
        };
    }

    pub fn isPermissive(): bool {
        return _.parse_mode.isPermissive();
    }
}
