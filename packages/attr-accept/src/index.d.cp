// Type definitions for CP

import { trim, endsWith, findByte, eqIgnoreCase } from "cap:ascii";
export class FileWithType {
    name: string,
    type: string,
}

export fn baseMime(mime: string): string;
export fn matchType(file_name: string, mime_type: string, base_mime: string, raw_type: string): bool;
export fn accept(file: FileWithType?, accepted_files: string?): bool;
export fn acceptList(file: FileWithType?, accepted_files: &[]string): bool;
