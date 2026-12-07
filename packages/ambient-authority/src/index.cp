// Source: crates.io/ambient-authority@0.0.2 (https://github.com/sunfishcode/ambient-authority, Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT) | Upstream LOC: 63 -> CP LOC: 63 (100.0%)
//
// Ambient Authority
//
// Capability-oriented library APIs should re-export the `ambient_authority`
// function and `AmbientAuthority` type in their own API, and include this
// type as an argument to any function which utilizes ambient authority.
//
// Example:
//   import { ambient_authority, AmbientAuthority } from "ambient-authority";
//   pub fn doAThing(_: AmbientAuthority) { ... }
//   doAThing(ambient_authority());

/// Instances of this `AmbientAuthority` type serve to indicate that the
/// `ambient_authority` function has been called, indicating that the user
/// has explicitly opted into using ambient authority.
pub struct AmbientAuthority {
    _private: u8 = 0,

    /// Internal constructor used by `ambient_authority` and compile-time helpers.
    pub static fn create(): AmbientAuthority {
        return AmbientAuthority { _private: 0 };
    }

    /// Return a copy of this capability token.
    pub fn clone(): AmbientAuthority {
        return AmbientAuthority { _private: _._private };
    }

    /// Two `AmbientAuthority` tokens are always equivalent.
    pub fn eql(other: AmbientAuthority): bool {
        return _._private == other._private;
    }
}

/// Return an `AmbientAuthority` value, which allows use of functions that
/// include an `AmbientAuthority` argument.
pub fn ambient_authority(): AmbientAuthority {
    return AmbientAuthority.create();
}

/// CamelCase alias for `ambient_authority`.
pub fn ambientAuthority(): AmbientAuthority {
    return ambient_authority();
}

/// Internal implementation detail for macros and compile-time verified code.
///
/// For users concerned about resource names such as file names or network
/// addresses being influenced by untrusted code, file names in static string
/// literals and network addresses in integer literals are ok. This function
/// is similar to `ambient_authority` but is meant to be used in macros that
/// verify that the resource identifiers are known at compile time.
pub fn ambient_authority_known_at_compile_time(): AmbientAuthority {
    return AmbientAuthority { _private: 0 };
}

/// CamelCase alias for `ambient_authority_known_at_compile_time`.
pub fn ambientAuthorityKnownAtCompileTime(): AmbientAuthority {
    return ambient_authority_known_at_compile_time();
}

export { AmbientAuthority, ambient_authority, ambientAuthority, ambient_authority_known_at_compile_time, ambientAuthorityKnownAtCompileTime };
