// Source: crates.io/cranelift-control@0.138.1 (https://github.com/bytecodealliance/wasmtime, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 239 -> CP LOC: 262 (109.6%)
//
// Control plane for Cranelift chaos mode white-box fuzzing.
// Provides both `ZeroSizedControlPlane` (zero-overhead default shim) and
// `ChaosControlPlane` (pseudo-random decision, arbitrary value, and shuffle
// generator with optional fuel limiting).

import { ZeroSizedControlPlane } from "./zero_sized.cp";
import { ChaosControlPlane, Unstructured } from "./chaos.cp";

pub { ZeroSizedControlPlane, ChaosControlPlane, Unstructured };

/// Compile-time toggle mirroring Cargo's `chaos` feature.
pub const FEATURE_CHAOS: bool = true;

/// Default exported `ControlPlane` type (chaos mode enabled).
pub type ControlPlane = ChaosControlPlane;
