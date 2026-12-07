// Type definitions for CP

export class AmbientAuthority {
    _private: u8,
    fn create(): AmbientAuthority;
    fn clone(): AmbientAuthority;
    fn eql(other: AmbientAuthority): bool;
}

export fn ambient_authority(): AmbientAuthority;
export fn ambientAuthority(): AmbientAuthority;
export fn ambient_authority_known_at_compile_time(): AmbientAuthority;
export fn ambientAuthorityKnownAtCompileTime(): AmbientAuthority;
