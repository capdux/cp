// packages/chromium-bidi/src/browsing_context_events.cp
// UserPrompt handler policy resolver & browsingContext event propagation helper (`BrowsingContextImpl.js`).

const std = @import("std");
import { UserPromptType } from "./browsing_context.cp";
import { PromptHandlerAction, UserPromptHandlerConfig } from "./parser_session_browser.cp";

/// Resolve the configured `PromptHandlerAction` for a specific `UserPromptType`.
pub fn resolvePromptHandler(cfg: UserPromptHandlerConfig, promptType: UserPromptType): PromptHandlerAction {
    return switch (promptType) {
        UserPromptType.Alert => cfg.alert,
        UserPromptType.BeforeUnload => cfg.beforeUnload,
        UserPromptType.Confirm => cfg.confirm,
        UserPromptType.Prompt => cfg.prompt,
    };
}

/// Convert `PromptHandlerAction` to canonical BiDi `userPromptOpened.handler` string.
pub fn promptHandlerStr(a: PromptHandlerAction): string {
    return switch (a) {
        PromptHandlerAction.Accept => "accept",
        PromptHandlerAction.Dismiss => "dismiss",
        PromptHandlerAction.Ignore => "ignore",
    };
}

/// Convert `UserPromptType` to canonical BiDi string (`"alert"`/`"confirm"`/`"prompt"`/`"beforeunload"`).
pub fn userPromptTypeStr(t: UserPromptType): string {
    return switch (t) {
        UserPromptType.Alert => "alert",
        UserPromptType.BeforeUnload => "beforeunload",
        UserPromptType.Confirm => "confirm",
        UserPromptType.Prompt => "prompt",
    };
}

/// Decide whether `chromium-bidi` should automatically dismiss/accept an opening JS dialog.
pub struct AutoPromptDecision {
    pub shouldAutoHandle: bool = false;
    pub accept: bool = false;
}

pub fn decideAutoPromptHandling(cfg: UserPromptHandlerConfig, promptType: UserPromptType): AutoPromptDecision {
    const action = resolvePromptHandler(cfg, promptType);
    return switch (action) {
        PromptHandlerAction.Accept => AutoPromptDecision{ shouldAutoHandle: true, accept: true },
        PromptHandlerAction.Dismiss => AutoPromptDecision{ shouldAutoHandle: true, accept: false },
        PromptHandlerAction.Ignore => AutoPromptDecision{ shouldAutoHandle: false, accept: false },
    };
}
