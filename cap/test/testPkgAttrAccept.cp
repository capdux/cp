// Tests for attr-accept (npm/attr-accept@4.0.1)
import { test, expect } from "cap:test";
import { FileWithType, accept, acceptList } from "attr-accept";

test("attr-accept: null file or empty acceptedFiles accepts everything", () => {
    expect(accept(null, "image/*")).toBe(true);
    expect(accept(FileWithType{ name: "a.png", type: "image/png" }, null)).toBe(true);
    expect(accept(FileWithType{ name: "a.png", type: "image/png" }, "")).toBe(true);
    expect(accept(FileWithType{ name: "a.png", type: "image/png" }, " , , ")).toBe(true);
    const empty: [0]string = [];
    expect(acceptList(FileWithType{ name: "a.png", type: "image/png" }, &empty)).toBe(true);
});

test("attr-accept: extension matching is case-insensitive", () => {
    const f = FileWithType{ name: "Photo.PNG", type: "image/png" };
    expect(accept(f, ".png")).toBe(true);
    expect(accept(f, ".PNG")).toBe(true);
    expect(accept(f, ".jpg, .png")).toBe(true);
    expect(accept(f, ".jpg, .gif")).toBe(false);
});

test("attr-accept: MIME type and wildcard matching", () => {
    const f = FileWithType{ name: "video.mp4", type: "video/mp4" };
    expect(accept(f, "video/*")).toBe(true);
    expect(accept(f, "VIDEO/*")).toBe(true);
    expect(accept(f, "video/mp4")).toBe(true);
    expect(accept(f, "image/*")).toBe(false);
    expect(accept(f, "video/webm")).toBe(false);
});

test("attr-accept: acceptList with mixed extensions and MIME types", () => {
    const list: [3]string = ["image/*", ".pdf", "text/plain"];
    expect(acceptList(FileWithType{ name: "doc.PDF", type: "application/pdf" }, &list)).toBe(true);
    expect(acceptList(FileWithType{ name: "pic.webp", type: "image/webp" }, &list)).toBe(true);
    expect(acceptList(FileWithType{ name: "note.txt", type: "text/plain" }, &list)).toBe(true);
    expect(acceptList(FileWithType{ name: "app.zip", type: "application/zip" }, &list)).toBe(false);
});
