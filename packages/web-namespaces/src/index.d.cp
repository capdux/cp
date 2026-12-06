// Type definitions for CP

export class WebNamespaces {
    html: &[]u8,
    mathml: &[]u8,
    svg: &[]u8,
    xlink: &[]u8,
    xml: &[]u8,
    xmlns: &[]u8,
}

export fn lookup(name: &[]u8): (&[]u8)?;
export fn prefixForUri(uri: &[]u8): (&[]u8)?;
export fn isWebNamespace(uri: &[]u8): bool;
