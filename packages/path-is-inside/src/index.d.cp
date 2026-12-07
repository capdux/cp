// Type definitions for CP

import { eqIgnoreCase, strEq } from "cap:ascii";
export fn pathIsInside(the_path: &[]u8, potential_parent: &[]u8): bool;
export fn pathIsInsideWithPlatform(the_path: &[]u8, potential_parent: &[]u8, sep: u8, case_insensitive: bool): bool;
export fn stripTrailingSep(the_path: &[]u8, sep: u8): &[]u8;
