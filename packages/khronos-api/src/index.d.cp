// Type definitions for CP

export class SpecDescriptor {
    id: &[]u8,
    path: &[]u8,
    upstream_url: &[]u8,
}

export fn findSpec(id: &[]u8): SpecDescriptor?;
export fn isWebGlSpec(id: &[]u8): bool;
