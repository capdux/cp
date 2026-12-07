// Type definitions for CP

import { hasUtf8Bom, stripUtf8Bom } from "strip-bom";
export fn stripBomString(str: string): string;
export fn stripBomOptional(str: string?): string?;
export fn hasBomString(str: string): bool;
