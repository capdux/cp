// Tests for ambient-authority (crates.io/ambient-authority@0.0.2)
import { test, expect } from "cap:test";
import {
    AmbientAuthority,
    ambient_authority,
    ambientAuthority,
    ambient_authority_known_at_compile_time,
    ambientAuthorityKnownAtCompileTime,
} from "ambient-authority";

fn requiresAmbient(auth: AmbientAuthority): u32 {
    * = auth;
    return 42;
}

test("ambient-authority: token creation, copy, equality, and capability passing", () => {
    const a = ambient_authority();
    const b = ambientAuthority();
    const c = ambient_authority_known_at_compile_time();
    const d = ambientAuthorityKnownAtCompileTime();

    expect(a.eql(b)).toBe(true);
    expect(a.eql(c)).toBe(true);
    expect(b.eql(d)).toBe(true);
    expect(a.clone().eql(c)).toBe(true);
    expect(requiresAmbient(a)).toBe(42);
    expect(requiresAmbient(c)).toBe(42);
});
