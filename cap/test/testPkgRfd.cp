// Unit tests for packages/rfd (crates.io/rfd@0.18.0)
const std = @import("std");
import {
    RfdError,
    RawWindowHandle,
    FileFilter,
    DialogOperation,
    MessageLevel,
    MessageButtons,
    MessageDialogResultKind,
    FileHandle,
    DialogOneshot,
    FileDialog,
    AsyncFileDialog,
    MessageDialog,
    formatWindowIdentifier,
    encodeFileUri,
    decodeFileUri,
    XdgPortalFileRequest,
    marshalPortalFileChooserBody,
    PortalResponsePayload,
    PortalResponseCode,
    validateDbusSignature,
    GtkFileDialogSpec,
    ZenityCommand,
    GtkFuture,
    GFileHandle,
    Gtk4AlertDialogSpec,
    Win32FileDialogSpec,
    FOS_ALLOWMULTISELECT,
    FOS_OVERWRITEPROMPT,
    CLSID_FILE_OPEN_DIALOG,
    Win32ShellItemArray,
    Win32TaskDialogConfig,
    SigdnFormat,
    MacOsPanelSpec,
    extensionToUtType,
    NsUrl,
    NsSaveFormatAccessory,
    NsAlertBuilder,
    SecurityScopedAccess,
    RfdBackendKind,
    RfdDispatcher,
    WasmFileDialogSpec,
    WebFileBlob,
    serializeWebPickerOptionsJson,
    sanitizeFileName,
    ensureSaveExtension,
    RFD_CATALOG_SYMBOL_COUNT,
} from "../../packages/rfd/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. FileFilter, FileHandle, Oneshot
    let f1 = try FileFilter.init(allocator, "Images", &.{ "png", ".jpg", "webp" });
    defer f1.deinit(allocator);
    try std.testing.expect(f1.matchesFileName("photo.PNG"));
    try std.testing.expect(!f1.matchesFileName("notes.txt"));
    const globs = try f1.formatGlobList(allocator, ";");
    defer allocator.free(globs);
    try std.testing.expectEqualStrings("*.png;*.jpg;*.webp", globs);

    let fh = try FileHandle.fromMemory(allocator, "/tmp/demo.txt", "hello rfd");
    defer fh.deinit(allocator);
    try std.testing.expectEqualStrings("demo.txt", fh.getFileName());
    try std.testing.expectEqualStrings("txt", fh.extension().?);
    const content = try fh.readBytes(allocator);
    defer allocator.free(content);
    try std.testing.expectEqualStrings("hello rfd", content);

    let oneshot = DialogOneshot.init();
    defer oneshot.deinit(allocator);
    try oneshot.sendPaths(allocator, &.{ "/tmp/a.txt", "/tmp/b.txt" });
    try std.testing.expectEqual(@as(usize, 2), oneshot.resultCount());

    // 2. FileDialog & XDG Portal D-Bus wire roundtrip
    let dlg = FileDialog.init();
    defer dlg.deinit(allocator);
    try dlg.addFilter(allocator, "Rust/CP", &.{ "rs", "cp" });
    try dlg.addFilter(allocator, "Text", &.{ "txt" });
    try dlg.setDirectory(allocator, "/home/user/docs");
    try dlg.setFileName(allocator, "report.rs");
    try dlg.setTitle(allocator, "Save Source");
    dlg.setParent(RawWindowHandle.x11(0x2A00001, 0x100));

    const win_id = try formatWindowIdentifier(allocator, dlg.config.parent, null);
    defer allocator.free(win_id);
    try std.testing.expectEqualStrings("x11:2a00001", win_id);

    const enc_uri = try encodeFileUri(allocator, "/home/user/my file.txt");
    defer allocator.free(enc_uri);
    try std.testing.expectEqualStrings("file:///home/user/my%20file.txt", enc_uri);
    const dec_path = try decodeFileUri(allocator, enc_uri);
    defer allocator.free(dec_path);
    try std.testing.expectEqualStrings("/home/user/my file.txt", dec_path);

    let portal_req = try XdgPortalFileRequest.fromConfig(allocator, DialogOperation.SaveFile, dlg.config, 7);
    defer portal_req.deinit(allocator);
    const req_body = try marshalPortalFileChooserBody(allocator, portal_req);
    defer allocator.free(req_body);
    try std.testing.expect(req_body.len > 40);
    try std.testing.expect(validateDbusSignature("ssa{sv}"));

    const resp_body = try PortalResponsePayload.marshalResponseBody(allocator, 0, &.{ "file:///tmp/out.rs" });
    defer allocator.free(resp_body);
    let parsed_resp = try PortalResponsePayload.unmarshalResponseBody(allocator, resp_body);
    defer parsed_resp.deinit(allocator);
    try std.testing.expectEqual(PortalResponseCode.Success, parsed_resp.code);
    try std.testing.expectEqual(@as(usize, 1), parsed_resp.uris.items.len);

    // 3. GTK3/GTK4/Zenity/GtkFuture
    let gtk_spec = try GtkFileDialogSpec.build(allocator, DialogOperation.PickFiles, dlg.config, true);
    defer gtk_spec.deinit(allocator);
    try std.testing.expect(gtk_spec.select_multiple);

    let zen = try ZenityCommand.buildFileDialog(allocator, DialogOperation.SaveFile, dlg.config);
    defer zen.deinit(allocator);
    try std.testing.expect(zen.argCount() >= 5);

    let gfut = GtkFuture.init();
    defer gfut.deinit(allocator);
    gfut.scheduleOnMainContext();
    try gfut.beginDialog();
    try gfut.finishWithPaths(allocator, &.{ "/tmp/a.cp" }, -3);
    try std.testing.expect(gfut.isDone());

    let gf = try GFileHandle.fromPath(allocator, "/var/data/file.cp");
    defer gf.deinit(allocator);
    try std.testing.expectEqualStrings("file.cp", gf.basename());
    try std.testing.expectEqualStrings("/var/data", gf.parentPath().?);

    // 4. Windows Common Item Dialog & COM ShellItemArray & TaskDialog
    let win_spec = try Win32FileDialogSpec.build(allocator, DialogOperation.SaveFile, dlg.config);
    defer win_spec.deinit(allocator);
    try std.testing.expect(win_spec.hasOption(FOS_OVERWRITEPROMPT));
    const clsid_str = try CLSID_FILE_OPEN_DIALOG.format(allocator);
    defer allocator.free(clsid_str);
    try std.testing.expectEqualStrings("dc1c5a9c-e88a-4dde-a5a1-60f82a20aef7", clsid_str);

    let arr = Win32ShellItemArray.init();
    defer arr.deinit(allocator);
    try arr.pushPath(allocator, "C:\\Users\\dev\\main.cp");
    try std.testing.expectEqualStrings("main.cp", arr.getItemAt(0).?.getDisplayName(SigdnFormat.NormalDisplay));

    // 5. macOS NSOpenPanel / NSSavePanel / Accessory Format / NSAlert / SecurityScoped
    let mac_spec = try MacOsPanelSpec.build(allocator, DialogOperation.SaveFile, dlg.config);
    defer mac_spec.deinit(allocator);
    try std.testing.expect(mac_spec.uses_format_accessory_popup);
    try std.testing.expectEqualStrings("public.png", extensionToUtType("png"));

    let acc = try NsSaveFormatAccessory.fromConfig(allocator, dlg.config);
    defer acc.deinit(allocator);
    try acc.selectFormat(allocator, 1);
    try std.testing.expectEqualStrings("report.txt", acc.current_file_name);

    let sec = try SecurityScopedAccess.init(allocator, "/Users/dev/doc.pdf");
    defer sec.deinit(allocator);
    try std.testing.expect(sec.startAccessing());

    // 6. Web/WASM picker JSON, Blob, filename sanitizer
    const picker_json = try serializeWebPickerOptionsJson(allocator, DialogOperation.SaveFile, dlg.config);
    defer allocator.free(picker_json);
    try std.testing.expect(std.mem.indexOf(u8, picker_json, "\"suggestedName\":\"report.rs\"") != null);

    let blob = try WebFileBlob.init(allocator, "app.wasm", "0123", 1700000000);
    defer blob.deinit(allocator);
    try std.testing.expectEqualStrings("application/wasm", blob.mime_type);

    const safe_name = try sanitizeFileName(allocator, "CON.txt");
    defer allocator.free(safe_name);
    try std.testing.expectEqualStrings("_CON.txt", safe_name);

    const with_ext = try ensureSaveExtension(allocator, "draft", "json");
    defer allocator.free(with_ext);
    try std.testing.expectEqualStrings("draft.json", with_ext);

    // 7. Unified RfdDispatcher + MessageDialog
    let disp = RfdDispatcher.init(RfdBackendKind.LinuxXdgPortal);
    defer disp.deinit(allocator);
    try disp.setScriptedPaths(allocator, &.{ "/tmp/picked.cp" });
    let picked = try disp.runFileDialog(allocator, DialogOperation.PickFile, dlg);
    defer {
        for (*h of picked.items) h.deinit(allocator);
        picked.deinit(allocator);
    }
    try std.testing.expectEqual(@as(usize, 1), picked.items.len);

    let mdlg = try MessageDialog.init(allocator);
    defer mdlg.deinit(allocator);
    try mdlg.setTitle(allocator, "Confirm");
    try mdlg.setDescription(allocator, "Save changes?");
    mdlg.setLevel(MessageLevel.Warning);
    mdlg.setButtons(allocator, MessageButtons.yesNoCancel());

    let td_cfg = try Win32TaskDialogConfig.fromMessageConfig(allocator, mdlg.config);
    defer td_cfg.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 3), td_cfg.totalButtonCount());

    let ns_alert = try NsAlertBuilder.fromMessageConfig(allocator, mdlg.config);
    defer ns_alert.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 3), ns_alert.buttonCount());

    let gtk4_alert = try Gtk4AlertDialogSpec.fromMessageConfig(allocator, mdlg.config);
    defer gtk4_alert.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 3), gtk4_alert.buttonCount());

    let mres = try disp.runMessageDialog(allocator, mdlg);
    defer mres.deinit(allocator);
    try std.testing.expectEqual(MessageDialogResultKind.Yes, mres.kind);

    try std.testing.expect(RFD_CATALOG_SYMBOL_COUNT >= 290);
    std.debug.print("testPkgRfd PASS\n", .{});
}
