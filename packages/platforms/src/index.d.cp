// Type definitions for CP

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
