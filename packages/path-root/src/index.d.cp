// Type definitions for CP

import { execPathRoot, matchPathRoot, PathRootMatch } from "../../path-root-regex/src/index.cp";
export error PathRootError { ExpectedString }

export fn pathRoot(filepath: &[]u8): &[]u8;
export fn pathRootOpt(filepath: (&[]u8)?): !&[]u8;
export fn pathRootParts(filepath: &[]u8): PathRootMatch;
export fn hasPathRoot(filepath: &[]u8): bool;
