// Origin: Unified barrel entry for @cap/ui v1.1.0 (6-Platform Pure Safe CP GPU UI Engine: Linux/macOS/Windows/Android/iOS/Web WASM, ported from _ref/blood/pkg/ui MIT commit 302a713fa5f2)
// Exposes 25 structured namespaces across desktop, mobile, and Web WASM stacks (zero symbol collisions).

import style_mod from "./style.cp";
import gpu_mod from "./gpu/index.cp";
import slab_mod from "./slab/index.cp";
import motion_mod from "./motion/index.cp";
import text_mod from "./text/index.cp";
import field_mod from "./field/index.cp";
import view_mod from "./view/index.cp";
import host_mod from "./host/index.cp";
import inspect_mod from "./inspect/index.cp";
import kit_mod from "./kit/index.cp";
import a2ui_mod from "./a2uiRenderer.cp";
import window_mod from "./window/index.cp";
import routing_mod from "./routing/index.cp";
import a11y_mod from "./a11y.cp";
import a11y_tree_mod from "./a11yTree.cp";
import canvas_mod from "./canvas.cp";
import tokens_mod from "./tokens/index.cp";
import runtime_mod from "./runtime/index.cp";
import app_mod from "./app/index.cp";
import editor_mod from "./editor/index.cp";
import desktop_mod from "./desktop/index.cp";
import terminal_mod from "./terminal/index.cp";
import android_mod from "./android/index.cp";
import ios_mod from "./ios/index.cp";
import web_mod from "./web/index.cp";

pub const style = style_mod;
pub const gpu = gpu_mod;
pub const slab = slab_mod;
pub const motion = motion_mod;
pub const text = text_mod;
pub const field = field_mod;
pub const view = view_mod;
pub const host = host_mod;
pub const inspect = inspect_mod;
pub const kit = kit_mod;
pub const a2ui = a2ui_mod;
pub const window = window_mod;
pub const routing = routing_mod;
pub const a11y = a11y_mod;
pub const a11yTree = a11y_tree_mod;
pub const canvas = canvas_mod;
pub const tokens = tokens_mod;
pub const runtime = runtime_mod;
pub const app = app_mod;
pub const editor = editor_mod;
pub const desktop = desktop_mod;
pub const terminal = terminal_mod;
pub const android = android_mod;
pub const ios = ios_mod;
pub const web = web_mod;

pub fn version(): []const u8 {
    return "1.1.0";
}
