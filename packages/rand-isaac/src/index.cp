// Source: crates.io/rand_isaac@0.5.1 (https://github.com/rust-random/rngs, MIT OR Apache-2.0) | Upstream LOC: 1067 -> CP LOC: 1240 (116.2%)
//
// The ISAAC and ISAAC-64 random number generators.
//
// Ported 1:1 from `crates.io/rand_isaac@0.5.1` into pure CP:
// - `isaac.cp`:   `IsaacRng`, `IsaacCore`, `BlockRng32`, `IsaacState`, `IsaacError`
// - `isaac64.cp`: `Isaac64Rng`, `Isaac64Core`, `BlockRng64`, `Isaac64State`

export {
    RAND_SIZE_LEN,
    RAND_SIZE,
    SEED_SIZE,
    CORE_BYTES_LEN,
    IsaacError,
    IsaacCore,
    IsaacState,
    BlockRng32,
    IsaacRng,
} from "./isaac.cp";

export {
    CORE64_BYTES_LEN,
    Isaac64Core,
    Isaac64State,
    BlockRng64,
    Isaac64Rng,
} from "./isaac64.cp";
