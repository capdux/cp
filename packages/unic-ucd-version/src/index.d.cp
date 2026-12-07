// Type definitions for CP

import { UnicodeVersion, Ordering } from "unic-common";
export fn unicodeVersion(): UnicodeVersion;
export fn isAtLeast(major: u16, minor: u16, micro: u16): bool;
export fn compareVersion(other: UnicodeVersion): Ordering;
export fn isValidUnicodeVersion(ver: UnicodeVersion): bool;
export fn matchesTuple(major: u16, minor: u16, micro: u16): bool;
