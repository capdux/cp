// End-to-end native C++ engine smoke test for @cap/pdfium (Google PDFium)

import { test, expect, expect_eq } from "cap:test";
import {
    PdfDoc,
    PageSize,
    initLibrary,
    destroyLibrary,
} from "@cap/pdfium";

// Minimal spec-valid 1-page PDF 1.4 document (612x792 Letter) with text "Hello PDFium"
const MINIMAL_PDF: string =
    "%PDF-1.4\n" ++
    "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n" ++
    "2 0 obj\n<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n" ++
    "3 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 4 0 R /Resources << /Font << /F1 5 0 R >> >> >>\nendobj\n" ++
    "4 0 obj\n<< /Length 43 >>\nstream\nBT /F1 12 Tf 72 720 Td (Hello PDFium) Tj ET\nendstream\nendobj\n" ++
    "5 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>\nendobj\n" ++
    "xref\n" ++
    "0 6\n" ++
    "0000000000 65535 f \n" ++
    "0000000009 00000 n \n" ++
    "0000000058 00000 n \n" ++
    "0000000115 00000 n \n" ++
    "0000000241 00000 n \n" ++
    "0000000334 00000 n \n" ++
    "trailer\n" ++
    "<< /Size 6 /Root 1 0 R >>\n" ++
    "startxref\n" ++
    "404\n" ++
    "%%EOF\n";

test("1. @cap/pdfium — initLibrary/destroyLibrary + load valid inline PDF, pageCount, pageSize & pageCharCount", () => {
    initLibrary();
    defer { destroyLibrary(); }

    {
        let doc = PdfDoc.loadFromMemory(MINIMAL_PDF)?;
        expect_eq(doc.pageCount(), 1 as i32);

        const sz = doc.pageSize(0)?;
        expect_eq(sz.width, 612.0 as f64);
        expect_eq(sz.height, 792.0 as f64);

        const chars = doc.pageCharCount(0)?;
        expect_eq(chars, 12 as i32);

        // Out-of-range page index must cleanly return PdfError.InvalidPage
        let bad_page_err = false;
        let _bad_sz = doc.pageSize(99) catch |e| {
            if (@errorName(e) == "InvalidPage") {
                bad_page_err = true;
            }
            PageSize{ .width = 0.0, .height = 0.0 }
        };
        expect(bad_page_err).toBe(true);
    }
});

test("2. @cap/pdfium — graceful OpenFailed rejection on invalid & empty PDF payloads", () => {
    initLibrary();
    defer { destroyLibrary(); }

    {
        let rejected_corrupt = false;
        let _r1 = PdfDoc.loadFromMemory("not a valid pdf payload at all") catch |e| {
            if (@errorName(e) == "OpenFailed") {
                rejected_corrupt = true;
            }
            PdfDoc{}
        };
        expect(rejected_corrupt).toBe(true);
    }

    {
        let rejected_empty = false;
        let _r2 = PdfDoc.loadFromMemory("") catch |e| {
            if (@errorName(e) == "OpenFailed") {
                rejected_empty = true;
            }
            PdfDoc{}
        };
        expect(rejected_empty).toBe(true);
    }
});
