// cap/test/testDocStyledOoxmlAndPdfLayout.cp
// End-to-end regression tests for cap:doc Styled OOXML ZIP exporters (styledOoxml.cp)
// and PDF CJK line-breaking, 115mm mobile layout & A4 mm-locked seal/cross-page seal (pdfLayout.cp).

import std from "std";
import { test, expect_eq } from "cap:test";
import {
    OoxmlTheme,
    StyledXlsxOptions,
    StyledDocxOptions,
    StyledPptxOptions,
    exportStyledXlsx,
    exportStyledDocx,
    exportStyledPptx,
    PdfDocument,
    PageSize,
    A4_WIDTH_MM,
    A4_HEIGHT_MM,
    MOBILE_WECHAT_WIDTH_MM,
    mmToPt,
    topMmToPdfY,
    wrapCjkLines,
    FlowLayoutConfig,
    renderMarkdownToPdf,
    SealSpec,
    drawPhysicalSealAtMm,
    computeCrossPageSealSlices,
    applyCrossPageSealToDoc,
} from "cap:doc";

fn main()! {
    test("styledOoxml: Markdown -> Styled .xlsx with SUM formula + .docx with <w:tbl> + 16:9 .pptx", fn()! {
        const alloc = std.heap.c_allocator;
        const md =
            "# 2027 Q1 研发效能报告\n\n" ++
            "这是一段**核心摘要**与 `cpc_cp` 自举提速说明。\n\n" ++
            "| 模块 | 耗时ms | 通过率 |\n" ++
            "| --- | ---: | ---: |\n" ++
            "| parser | 120 | 100 |\n" ++
            "| codegen | 240 | 100 |\n\n" ++
            "---\n\n" ++
            "## 第二页：关键里程碑\n\n" ++
            "- 5-CGU 并行构建落地\n" ++
            "- 10/10 生态门禁全绿\n";

        const xlsx_opts = StyledXlsxOptions{
            theme: OoxmlTheme.indigo(),
            auto_sum_row: true,
        };
        let xlsx_zip = exportStyledXlsx(alloc, "Q1 报告", md, xlsx_opts)?;
        defer xlsx_zip.deinit();
        expect_eq(xlsx_zip.asSlice().len > 500, true);
        expect_eq(xlsx_zip.asSlice()[0] == 0x50 && xlsx_zip.asSlice()[1] == 0x4B, true);
        expect_eq(std.mem.indexOf(u8, xlsx_zip.asSlice(), "xl/worksheets/sheet1.xml") != null, true);
        expect_eq(std.mem.indexOf(u8, xlsx_zip.asSlice(), "<f>SUM(") != null, true);

        const docx_opts = StyledDocxOptions{
            theme: OoxmlTheme.slate(),
            include_cover_page: true,
            include_toc: true,
            author: "cp_agy",
        };
        let docx_zip = exportStyledDocx(alloc, "2027 Q1 研发效能报告", "Pure-CP OOXML", md, docx_opts)?;
        defer docx_zip.deinit();
        expect_eq(docx_zip.asSlice().len > 800, true);
        expect_eq(docx_zip.asSlice()[0] == 0x50 && docx_zip.asSlice()[1] == 0x4B, true);
        expect_eq(std.mem.indexOf(u8, docx_zip.asSlice(), "word/document.xml") != null, true);
        expect_eq(std.mem.indexOf(u8, docx_zip.asSlice(), "<w:tbl>") != null, true);

        const pptx_opts = StyledPptxOptions{
            theme: OoxmlTheme.emerald(),
            include_cover_slide: true,
        };
        let pptx_zip = exportStyledPptx(alloc, "2027 Q1 汇报", "16:9 演示稿", md, pptx_opts)?;
        defer pptx_zip.deinit();
        expect_eq(pptx_zip.asSlice().len > 1500, true);
        expect_eq(pptx_zip.asSlice()[0] == 0x50 && pptx_zip.asSlice()[1] == 0x4B, true);
        expect_eq(std.mem.indexOf(u8, pptx_zip.asSlice(), "ppt/slides/slide2.xml") != null, true);
        expect_eq(std.mem.indexOf(u8, pptx_zip.asSlice(), "12192000") != null, true);
    });

    test("pdfLayout: CJK line-breaking with Kinsoku + 115mm mobile WeChat PDF", fn()! {
        const alloc = std.heap.c_allocator;
        let lines = wrapCjkLines(
            alloc,
            "CP语言支持中英混排TypeScript与Rust无缝协作，并且自动遵守标点避头尾规则。",
            45.0,
            10.5,
            1.0,
        )?;
        defer lines.deinit();
        expect_eq(lines.len >= 2, true);
        let li: usize = 0;
        while (li < lines.len) : (li += 1) {
            const s = lines.items[li].text;
            expect_eq(std.mem.startsWith(u8, s, "，"), false);
            expect_eq(std.mem.startsWith(u8, s, "。"), false);
        }

        const mobile_cfg = FlowLayoutConfig.mobileWechat115mm();
        expect_eq(mobile_cfg.page_preset.width_mm == MOBILE_WECHAT_WIDTH_MM, true);
        let pdf = renderMarkdownToPdf(
            alloc,
            "# 手机微信易读报告\n\n本页宽度锁定为 115mm，自动适配移动端阅读。\n\n- 清晰断行\n- 自动分页\n",
            mobile_cfg,
        )?;
        defer pdf.deinit();
        expect_eq(std.mem.startsWith(u8, pdf.asSlice(), "%PDF-"), true);
        expect_eq(std.mem.indexOf(u8, pdf.asSlice(), "/MediaBox [0 0 325.98") != null, true);
    });

    test("pdfLayout: A4 mm-locked physical seal and 3-page cross-page seal slices", fn()! {
        const alloc = std.heap.c_allocator;
        expect_eq(@abs(mmToPt(25.4) - 72.0) < 0.001, true);
        expect_eq(@abs(topMmToPdfY(A4_HEIGHT_MM, 0.0) - mmToPt(A4_HEIGHT_MM)) < 0.01, true);

        let doc = PdfDocument.init(alloc);
        defer doc.deinit();
        const a4_size = PageSize{ width: mmToPt(A4_WIDTH_MM), height: mmToPt(A4_HEIGHT_MM) };
        let p0 = doc.addPage(a4_size)?;
        let p1 = doc.addPage(a4_size)?;
        let p2 = doc.addPage(a4_size)?;
        * = p1;
        * = p2;

        const spec = SealSpec{
            diameter_mm: 42.0,
            border_mm: 1.2,
            title: "CAPFLOW SEAL",
            subtitle: "CONTRACT",
            security_code: "202701020001",
        };
        drawPhysicalSealAtMm(p0, A4_HEIGHT_MM, 160.0, 240.0, spec)?;

        let slices = computeCrossPageSealSlices(alloc, 3, A4_WIDTH_MM, A4_HEIGHT_MM, 148.5, spec)?;
        defer slices.deinit();
        expect_eq(slices.len == 3, true);
        expect_eq(@abs(slices.items[0].slice_width_mm - 14.0) < 0.01, true);

        const stamped = applyCrossPageSealToDoc(*doc, A4_WIDTH_MM, A4_HEIGHT_MM, 148.5, spec)?;
        expect_eq(stamped, 3);
        let pdf_bytes = doc.build(alloc)?;
        defer alloc.free(pdf_bytes);
        expect_eq(std.mem.startsWith(u8, pdf_bytes, "%PDF-"), true);
        expect_eq(std.mem.indexOf(u8, pdf_bytes, " re W n") != null, true);
    });
}
