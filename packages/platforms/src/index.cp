// Source: crates.io/platforms@4.4.1 (https://github.com/rustsec/rustsec, Apache-2.0 OR MIT) | Upstream LOC: 5412 -> CP LOC: 5007 (92.5%)
//
// Rust platform registry: programmatic access to all Rust compiler target triples,
// target architectures, operating systems, environments, endianness, pointer widths,
// support tiers, and glob-based `PlatformReq` matchers.

import { PlatformError } from "./error.cp";
import { Arch } from "./arch.cp";
import { Endian } from "./endian.cp";
import { Env } from "./env.cp";
import { Os } from "./os.cp";
import { PointerWidth } from "./pointer_width.cp";
import { Tier } from "./tier.cp";
import { Platform } from "./platform.cp";
import { ALL, find, countByTier, countByArch, countByOs } from "./all_platforms.cp";
import { PlatformReq, MatchingPlatformsIter } from "./req.cp";

pub {
    PlatformError,
    Arch,
    Endian,
    Env,
    Os,
    PointerWidth,
    Tier,
    Platform,
    ALL,
    find,
    countByTier,
    countByArch,
    countByOs,
    PlatformReq,
    MatchingPlatformsIter,
};

/// Alias mirroring `platforms::Error`.
pub const Error = PlatformError;
