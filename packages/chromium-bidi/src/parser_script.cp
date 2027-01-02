// packages/chromium-bidi/src/parser_script.cp
// Pure-CP port of `src/protocol-parser/` & `bidiTab/BidiParser.js` for all 6 `script.*` commands.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BidiException } from "./protocol_errors.cp";
import { RealmType } from "./script_realm.cp";
import { ResultOwnership, SerializationOptions } from "./serialization_engine.cp";

/// `script.Target` (`ContextTarget` vs `RealmTarget`).
pub struct ScriptTarget {
    pub isRealm: bool = false;
    pub realmId: string = "";
    pub contextId: string = "";
    pub sandbox: string = "";

    pub fn validate(): BidiException? {
        if (_.isRealm) {
            if (_.realmId.len == 0) return BidiException.invalidArgument("Realm target requires realm ID");
        } else {
            if (_.contextId.len == 0) return BidiException.invalidArgument("Context target requires context ID");
        }
        return null;
    }
}

/// Validated `script.evaluate` parameters.
pub struct EvaluateParams {
    pub expression: string = "";
    pub target: ScriptTarget = ScriptTarget{},
    pub awaitPromise: bool = false;
    pub resultOwnership: ResultOwnership = ResultOwnership.None;
    pub serializationOptions: SerializationOptions = SerializationOptions{},
    pub userActivation: bool = false;

    pub fn validate(): BidiException? {
        if (_.expression.len == 0) return BidiException.invalidArgument("expression is required");
        return _.target.validate();
    }
}

/// Validated `script.callFunction` parameters.
pub struct CallFunctionParams {
    pub functionDeclaration: string = "";
    pub target: ScriptTarget = ScriptTarget{},
    pub awaitPromise: bool = false;
    pub resultOwnership: ResultOwnership = ResultOwnership.None;
    pub serializationOptions: SerializationOptions = SerializationOptions{},
    pub userActivation: bool = false;
    pub argCount: usize = 0;

    pub fn validate(): BidiException? {
        if (_.functionDeclaration.len == 0) {
            return BidiException.invalidArgument("functionDeclaration is required");
        }
        return _.target.validate();
    }
}

/// Validated `script.addPreloadScript` parameters.
pub struct AddPreloadScriptParams {
    pub functionDeclaration: string = "";
    pub sandbox: string = "";
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.functionDeclaration.len == 0) {
            return BidiException.invalidArgument("functionDeclaration is required");
        }
        if (_.contexts.items.len > 0 && _.userContexts.items.len > 0) {
            return BidiException.invalidArgument("addPreloadScript cannot specify both contexts and userContexts");
        }
        return null;
    }
}

/// Validated `script.removePreloadScript` parameters.
pub struct RemovePreloadScriptParams {
    pub scriptId: string = "";

    pub fn validate(): BidiException? {
        if (_.scriptId.len == 0) return BidiException.invalidArgument("script ID is required");
        return null;
    }
}

/// Validated `script.disown` parameters.
pub struct DisownParams {
    pub target: ScriptTarget = ScriptTarget{},
    pub handles: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.handles.deinit();
    }

    pub fn validate(): BidiException? {
        if (err := _.target.validate()) return err;
        if (_.handles.items.len == 0) return BidiException.invalidArgument("disown requires at least one handle");
        return null;
    }
}

/// Validated `script.getRealms` parameters.
pub struct GetRealmsParams {
    pub context: string = "";
    pub realmType: RealmType? = null;
}

/// Classify a JavaScript `script.EvaluateResult` (`success` vs `exception`).
pub enum EvaluateResultKind {
    Success = 0,
    Exception = 1,
}

pub struct EvaluateResultSummary {
    pub kind: EvaluateResultKind = EvaluateResultKind.Success;
    pub realmId: string = "";
    pub resultJson: string = "{\"type\":\"undefined\"}";
    pub exceptionText: string = "";

    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        if (_.kind == EvaluateResultKind.Success) {
            return std.fmt.allocPrint(
                alloc,
                "{{\"type\":\"success\",\"realm\":\"{s}\",\"result\":{s}}}",
                .{ _.realmId, _.resultJson },
            );
        }
        return std.fmt.allocPrint(
            alloc,
            "{{\"type\":\"exception\",\"realm\":\"{s}\",\"exceptionDetails\":{{\"text\":\"{s}\"}}}}",
            .{ _.realmId, _.exceptionText },
        );
    }
}
