// Type definitions for CP

import { testUncPath } from "../../unc-path-regex/src/index.cp";
export error UncPathError { ExpectedString }

export fn isUncPath(filepath: &[]u8): bool;
export fn isUncPathOpt(filepath: (&[]u8)?): !bool;
