// Type definitions for CP

import { Version } from "cap:semver";
export fn atLeastVersion(current: &[]u8, required: &[]u8): bool;
export fn atLeastNode(required: &[]u8): bool;
