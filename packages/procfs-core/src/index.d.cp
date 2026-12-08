// Type definitions for CP

import { readFileSync, exists } from "cap:fs";
export fn readProcFile(path: &[]u8): (&[]u8)?;
