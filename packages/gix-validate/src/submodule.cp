// Git submodule name validation (`gix-validate/src/submodule.rs`).
const std = @import("std");
import { ClassificationMarker } from "./tag.cp";

pub enum SubmoduleNameErrorKind { Empty, NulByte, ParentComponent }

pub struct SubmoduleNameError {
    pub kind: SubmoduleNameErrorKind = SubmoduleNameErrorKind.Empty;
    pub static fn fromKind(k: SubmoduleNameErrorKind): SubmoduleNameError { return SubmoduleNameError { kind: k }; }
    pub fn displayMessage(): string {
        match (_.kind) {
            SubmoduleNameErrorKind.Empty => return "Submodule names cannot be empty",
            SubmoduleNameErrorKind.NulByte => return "Submodule names cannot contain NUL bytes",
            SubmoduleNameErrorKind.ParentComponent => return "Submodules names must not contains '..'",
        }
    }
    pub fn classification(): ClassificationMarker { return ClassificationMarker.Validation; }
    pub fn isValidation(): bool { return true; }
}

pub struct SubmoduleNameResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: SubmoduleNameError = SubmoduleNameError {};
    pub static fn fromOk(val: []const u8): SubmoduleNameResult { return SubmoduleNameResult { ok: true, value: val }; }
    pub static fn fromErr(e: SubmoduleNameError): SubmoduleNameResult { return SubmoduleNameResult { ok: false, err: e }; }
    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

pub fn submoduleName(sub_name: []const u8): SubmoduleNameResult {
    if (sub_name.len == 0) return SubmoduleNameResult.fromErr(SubmoduleNameError.fromKind(SubmoduleNameErrorKind.Empty));
    if (std.mem.indexOfScalar(u8, sub_name, 0) != null) {
        return SubmoduleNameResult.fromErr(SubmoduleNameError.fromKind(SubmoduleNameErrorKind.NulByte));
    }
    let it = std.mem.splitAny(u8, sub_name, "/\\");
    while (comp := it.next()) {
        if (std.mem.eql(u8, comp, "..")) {
            return SubmoduleNameResult.fromErr(SubmoduleNameError.fromKind(SubmoduleNameErrorKind.ParentComponent));
        }
    }
    return SubmoduleNameResult.fromOk(sub_name);
}
